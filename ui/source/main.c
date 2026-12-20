// dockperf-ui: DockPerf's frontend, a graphical NRO started from hbmenu. Screens: status, the
// games DockPerf has seen and their exceptions, [default], the in-game module and kaihen.ini's
// whitelist, and the log. NRO and game never run together, so a change applies at the game's next
// launch; a kaihen.ini change at the next reboot and Kaihen run.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <switch.h>

#include "client.h"
#include "games.h"
#include "installed.h"
#include "kaihen_ini.h"
#include "module.h"
#include "rates.h"
#include "catalog.h"
#include "observed.h"


#define SEEN_PATH "sdmc:/kaihen/config/dockperf-seen.ini"
#define KAIHEN_INI_PATH "sdmc:/kaihen/config/kaihen.ini"
#define LOG_PATH "sdmc:/kaihen/logs/dockperf.log"
#define VESPER_ROOT "sdmc:/ns2jb-modloader"
static int indices[GAMES_MAX],order,samples;
static const char *prompt;
// The module this frontend installs: hook/build/subsdk, bundled by source/module_blob.s.
extern const uint8_t dockperf_module_start[], dockperf_module_end[];

typedef enum { ScreenMenu, ScreenStatus, ScreenGames, ScreenEditor, ScreenModule, ScreenLog, ScreenCapture, ScreenClocks } Screen;

// One field of a profile in the editor. For an exception, -1 means "from [default]".
enum { FieldMode, FieldNotify, FieldCpu, FieldGpu, FieldMem, FieldBattery, FieldCount };

typedef struct {
    bool is_default;
    int game; // index into games, -1 for [default]
    DockPerfKey key;
    bool exists;       // the exception is in the file
    int64_t value[FieldCount]; // -1: from [default] (exceptions only)
    int whitelist;     // kaihen.ini: 1 / 0, -1 when the program cannot have the module
    int whitelist_saved;
    unsigned battery_min;
    bool dirty;
    int row;
} Editor;

static struct {
    Screen screen;
    int menu_row;
    int capture_row;
    int clocks_row;
    DockPerfClockControl clock_control,clock_draft;
    DockPerfProfile clock_profile;
    uint32_t clock_rates[3][65];
    unsigned clock_count[3];
    Client client;
    DockPerfProfile defaults;
    Game games[GAMES_MAX];
    InstalledProgram installed[INSTALLED_MAX];
    unsigned installed_count;
    uint64_t observed[64];
    unsigned observed_count;
    unsigned game_count;
    int game_row, game_top;
    Editor editor;
    char *kaihen_ini; // the file's text, "" when missing
    ModuleInfo module;
    int module_row, module_top;
    char log_lines[256][512];
    unsigned log_count;
    int log_top, log_left;
    char message[160];

} app;

//----------------------------------------------------------------------------- helpers

static void say(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(app.message, sizeof(app.message), format, args);
    va_end(args);
}

static void hex(const uint8_t *bytes, unsigned size, char *out)
{
    for (unsigned i = 0; i < size; i++)
        sprintf(out + i * 2, "%02X", bytes[i]);
}

static char *read_text(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return strdup("");
    fseek(file, 0, SEEK_END);
    const long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    char *text = malloc(size > 0 ? (size_t)size + 1 : 1);
    if (!text) {
        fclose(file);
        return strdup("");
    }
    const size_t read = size > 0 ? fread(text, 1, (size_t)size, file) : 0;
    text[read] = '\0';
    fclose(file);
    return text;
}

// Writes path.tmp, then replaces path with it (FS's rename does not replace a file).
static bool write_text(const char *path, const char *text)
{
    char temp[256];
    snprintf(temp, sizeof(temp), "%s.tmp", path);
    FILE *file = fopen(temp, "wb");
    if (!file)
        return false;
    const size_t size = strlen(text);
    bool ok = fwrite(text, 1, size, file) == size;
    ok = fclose(file) == 0 && ok;
    if (!ok || (unlink(path) != 0 && access(path, F_OK) == 0)) {
        unlink(temp);
        return false;
    }
    return rename(temp, path) == 0;
}

static const char *mode_name(int64_t mode)
{
    return mode == DockPerfMode_HandheldPlus ? "handheld+" : mode == DockPerfMode_Docked ? "docked" : mode == DockPerfMode_Handheld ? "handheld" : "system";
}

static void field_text(int field, int64_t value, char *out, unsigned size)
{
    switch (field) {
        case FieldMode: snprintf(out, size, "%s", mode_name(value)); break;
        case FieldBattery:
        case FieldNotify: snprintf(out, size, "%s", value ? "on" : "off"); break;
        default: rates_format((uint32_t)value, out, size); break;
    }
}

static int64_t profile_field(const DockPerfProfile *profile, int field)
{
    switch (field) {
        case FieldMode: return profile->mode;
        case FieldBattery: return profile->battery;
        case FieldNotify: return profile->notify;
        case FieldCpu: return profile->cpu_hz;
        case FieldGpu: return profile->gpu_hz;
        default: return profile->mem_hz;
    }
}

static const uint32_t field_bit[FieldCount] = {
    DockPerfField_Mode, DockPerfField_Notify, DockPerfField_Cpu, DockPerfField_Gpu, DockPerfField_Mem, DockPerfField_Battery,
};

static DockPerfKey build_key(const Game *game)
{
    DockPerfKey key = { .kind = DockPerfKey_Build };
    memcpy(key.key, game->build_id, DOCKPERF_BUILD_ID_SIZE);
    return key;
}

static DockPerfKey program_key(uint64_t program_id)
{
    DockPerfKey key = { .kind = DockPerfKey_Program };
    memcpy(key.key, &program_id, sizeof(program_id));
    return key;
}

// Names the games KaiVesper's folders did not from the system's titles. A KaiVesper host's title
// is the host's, not the game it ran, so a host's program ID keeps its "Program" label.
static void name_from_system(void)
{
    for(unsigned i=0;i<app.installed_count;i++){
        InstalledProgram *p=app.installed+i;
        const char *name=known_title(p->program_id);
        if(!p->vesper_host&&!p->name[0]&&name)snprintf(p->name,sizeof p->name,"%s",name);
    }
    for (unsigned g = 0; g < app.game_count; g++) {
        Game *game = &app.games[g];
        const char *build_name=known_title(catalog_build_title(game->build_id));
        if(build_name&&!game->name[0])snprintf(game->name,sizeof game->name,"%s",build_name);
        bool host=false;
        for (unsigned i = 0; i < app.installed_count && !game->name[0]; i++) {
            const InstalledProgram *p = &app.installed[i];
            if(p->program_id==game->program_id)host=p->vesper_host;
            if (p->program_id == game->program_id && !p->vesper_host && p->name[0])
                snprintf(game->name, sizeof(game->name), "%s", p->name);
        }
        // NS may list the base application while the running ID includes an upgrade.
        uint64_t base=catalog_nx_base(game->program_id);
        for(unsigned i=0;base&&!host&&!game->name[0]&&i<app.installed_count;i++){
            const InstalledProgram *p=app.installed+i;
            if(p->program_id==base&&!p->vesper_host&&p->name[0])
                snprintf(game->name,sizeof game->name,"%s",p->name);
        }
        const char *fallback=known_title(game->program_id);
        if(!host&&!game->name[0]&&fallback)snprintf(game->name,sizeof game->name,"%s",fallback);
    }
}

static void reload(void)
{
    client_clock_control(&app.client,&app.clock_control);
    app.observed_count=0;
    FILE *observed_log=fopen(LOG_PATH,"r");
    if(observed_log){app.observed_count=observed_programs(observed_log,app.observed,64);fclose(observed_log);}
    if (!client_get_profile(&app.client, &(DockPerfKey){ .kind = DockPerfKey_Default }, &app.defaults))
        memset(&app.defaults, 0, sizeof(app.defaults));
    const GamesPaths paths = { .seen = SEEN_PATH, .vesper_root = VESPER_ROOT,
                               .vesper_config = "sdmc:/vesper", .kaihen_contents = "sdmc:/kaihen/contents" };
    app.game_count = games_load(&paths, app.games, GAMES_MAX);
    app.installed_count = installed_load(app.installed, INSTALLED_MAX);
    name_from_system();
    free(app.kaihen_ini);
    app.kaihen_ini = read_text(KAIHEN_INI_PATH);
    module_inspect(MODULE_DIR, dockperf_module_start + 0x40, &app.module);
}

//----------------------------------------------------------------------------- drawing


// What the installed subsdk is. Another build ID with a backup in place is an earlier DockPerf
// build (the first install made the backup); without a backup it is kaiHEN's own module.
static const char *module_state_text(const ModuleInfo *info)
{
    if (info->state == ModuleCurrent)
        return "this DockPerf build";
    if (info->state == ModuleMissing)
        return "missing";
    return info->backup ? "an older DockPerf build: Install updates it" : "kaiHEN's module (DockPerf not installed)";
}

#define CANDIDATES_MAX (KAIHEN_INI_MAX_GAMES + GAMES_MAX + INSTALLED_MAX)

static void add_candidate(uint64_t *out, unsigned *count, unsigned max, uint64_t id)
{
    if (id >> 56 != 0x04 || *count >= max)
        return;
    for (unsigned i = 0; i < *count; i++) {
        if (out[i] == id)
            return;
    }
    out[(*count)++] = id;
}

// The program IDs the whitelist rows offer, each once: those kaihen.ini lists, the Switch 2 games
// seen, then the installed Switch 2 games and KaiVesper hosts not played yet.
static unsigned whitelist_candidates(uint64_t *out, unsigned max)
{
    unsigned count = kaihen_ini_attached_games(app.kaihen_ini, out, max);
    for (unsigned g = 0; g < app.game_count; g++)
        add_candidate(out, &count, max, app.games[g].program_id);
    for (unsigned i=0;i<app.observed_count;i++)
        add_candidate(out,&count,max,app.observed[i]);
    for (unsigned i = 0; i < app.installed_count; i++)
        add_candidate(out, &count, max, app.installed[i].program_id);
    return count;
}

// The games seen under a program ID: the first one's name, and how many more there are.
static void program_label(uint64_t id, char *out, unsigned size)
{
    unsigned found = 0;
    char first[GAME_NAME_SIZE] = "";
    for (unsigned g = 0; g < app.game_count; g++) {
        if (app.games[g].program_id != id)
            continue;
        if (!found++)
            games_label(&app.games[g], first, sizeof(first));
    }
    if (found > 1) {
        snprintf(out, size, "%.40s (+%u more on this host)", first, found - 1);
        return;
    }
    if (found) {
        snprintf(out, size, "%s", first);
        return;
    }
    for (unsigned i = 0; i < app.installed_count; i++) {
        if (app.installed[i].program_id == id) {
            snprintf(out, size, "%s", app.installed[i].name[0] ? app.installed[i].name : "Unknown title");
            return;
        }
    }
    const char *name=known_title(id);
    snprintf(out,size,"%s",name?name:"Unknown title");
}

#define MODULE_ACTIONS 2

static void load_log(void)
{
    app.log_count = 0; app.log_left = app.log_top = 0;
    FILE *file = fopen(LOG_PATH, "rb");
    if (!file)
        return;
    // The tail: the last lines that fit the buffer.
    fseek(file, 0, SEEK_END);
    const long size = ftell(file);
    const long start = size > 64 * 1024 ? size - 64 * 1024 : 0;
    fseek(file, start, SEEK_SET);
    char line[512];
    bool skip_partial = start > 0;
    while (fgets(line, sizeof(line), file)) {
        const bool complete = strchr(line, '\n') != NULL;
        if (skip_partial) {
            skip_partial = !complete;
            continue;
        }
        line[strcspn(line, "\r\n")] = '\0';
        if (app.log_count == 256) {
            memmove(app.log_lines[0], app.log_lines[1], sizeof(app.log_lines[0]) * 255);
            app.log_count--;
        }
        snprintf(app.log_lines[app.log_count++], sizeof(app.log_lines[0]), "%s", line);
        // A line longer than the buffer: drop the rest of it.
        while (!complete && fgets(line, sizeof(line), file) && !strchr(line, '\n'))
            ;
    }
    fclose(file);
    const int visible = 14;
    app.log_top = app.log_count > (unsigned)visible ? (int)app.log_count - visible : 0;
    app.log_left = 0;
}

#include "pages.h"
//----------------------------------------------------------------------------- the editor

static void open_editor(int game)
{
    client_clock_control(&app.client,&app.clock_control);
    for(unsigned i=0;i<3;i++)app.clock_count[i]=client_clock_rates(&app.client,i,app.clock_rates[i]);
    Editor *e = &app.editor;
    memset(e, 0, sizeof(*e));
    e->game = game;
    e->is_default = game < 0;
    e->whitelist = -1;
    DockPerfProfile profile;
    if (e->is_default) {
        e->key = (DockPerfKey){ .kind = DockPerfKey_Default };
        e->battery_min = client_battery_min(&app.client);
        profile = app.defaults;
        for (int f = 0; f < FieldCount; f++)
            e->value[f] = profile_field(&profile, f);
    } else {
        const Game *g = &app.games[game];
        e->key = build_key(g);
        e->exists = client_get_profile(&app.client, &e->key, &profile);
        for (int f = 0; f < FieldCount; f++)
            e->value[f] = e->exists && (profile.set_mask & field_bit[f]) ? profile_field(&profile, f) : -1;
        if (g->program_id >> 56 == 0x04)
            e->whitelist = kaihen_ini_attaches(app.kaihen_ini, g->program_id);
    }
    e->whitelist_saved = e->whitelist;
    app.screen = ScreenEditor;
}

static int editor_rows(const Editor *e)
{
    return FieldCount + 2 + (e->exists ? 1 : 0);
}

// Cycles a field through its values: "from [default]" first for an exception, then the modes,
// off/on, or the offered rates. A value not on the list (set by hand in the file) moves to the
// first or the last.
static void change_field(Editor *e, int field, int step)
{
    int64_t options[RATES_MAX + 4];
    int count = 0;
    if (!e->is_default)
        options[count++] = -1;
    if (field == FieldMode) {
        options[count++] = DockPerfMode_System;
        options[count++] = DockPerfMode_Docked;
        options[count++] = DockPerfMode_Handheld;
        options[count++] = DockPerfMode_HandheldPlus;
    } else if (field == FieldNotify || field == FieldBattery) {
        options[count++] = 0;
        options[count++] = 1;
    } else {
        if(!app.clock_control.owner)return;
        unsigned clock=(unsigned)(field-FieldCpu);
        count=0;
        if(!e->is_default)options[count++]=-1;
        for(unsigned i=0;i<app.clock_count[clock];i++)options[count++]=app.clock_rates[clock][i];
    }
    int index = -1;
    for (int i = 0; i < count; i++) {
        if (options[i] == e->value[field])
            index = i;
    }
    if (index < 0)
        index = step > 0 ? count - 1 : 0;
    e->value[field] = options[(index + step + count) % count];
    e->dirty = true;
}

static bool save_whitelist(const Editor *e)
{
    const Game *game = &app.games[e->game];
    char *next = kaihen_ini_set_game_attach(app.kaihen_ini, game->program_id, e->whitelist == 1);
    if (!next || !write_text(KAIHEN_INI_PATH, next)) {
        free(next);
        return false;
    }
    free(app.kaihen_ini);
    app.kaihen_ini = next;
    return true;
}

static void save_editor(void)
{
    Editor *e = &app.editor;
    if (!client_writable(&app.client)) {
        say("Read only: the backend speaks another protocol.");
        return;
    }
    DockPerfProfile profile = { .key = e->key };
    for (int f = 0; f < FieldCount; f++) {
        if (e->value[f] < 0)
            continue;
        profile.set_mask |= field_bit[f];
        switch (f) {
            case FieldMode: profile.mode = (uint8_t)e->value[f]; break;
            case FieldBattery: profile.battery = (uint8_t)e->value[f]; break;
            case FieldNotify: profile.notify = (uint8_t)e->value[f]; break;
            case FieldCpu: profile.cpu_hz = (uint32_t)e->value[f]; break;
            case FieldGpu: profile.gpu_hz = (uint32_t)e->value[f]; break;
            case FieldMem: profile.mem_hz = (uint32_t)e->value[f]; break;
        }
    }
    Result rc = 0;
    if (!e->is_default && e->whitelist >= 0 &&
        (profile.set_mask & DockPerfField_Mode) && profile.mode != DockPerfMode_System)
        e->whitelist = 1;
    if (!e->is_default && !profile.set_mask)
        rc = e->exists ? client_delete_profile(&app.client, &e->key) : 0;
    else
        rc = e->is_default && e->battery_min ? client_save_defaults(&app.client, &profile, e->battery_min) :
             client_set_profile(&app.client, &profile);
    if (R_FAILED(rc)) {
        say("Saving failed: 0x%08X", (unsigned)rc);
        return;
    }
    const bool whitelist_changed = !e->is_default && e->whitelist >= 0 && e->whitelist != e->whitelist_saved;
    const bool whitelist_ok = !whitelist_changed || save_whitelist(e);
    if (whitelist_changed && whitelist_ok)
        e->whitelist_saved = e->whitelist;
    if (e->is_default)
        client_get_profile(&app.client, &e->key, &app.defaults);
    else
        e->exists = profile.set_mask != 0;
    e->dirty = !whitelist_ok;
    if (!whitelist_ok)
        say("Settings saved, but kaihen.ini could not be written.");
    else if (whitelist_changed)
        say("Saved. Settings apply at the game's next launch; kaihen.ini after a reboot and Kaihen run.");
    else
        say("Saved. Settings apply at the game's next launch.");
    if (e->row >= editor_rows(e))
        e->row = editor_rows(e) - 1;
}

static void remove_exception(void)
{
    Editor *e = &app.editor;
    const Result rc = client_delete_profile(&app.client, &e->key);
    if (R_FAILED(rc)) {
        say("Removing failed: 0x%08X", (unsigned)rc);
        return;
    }
    for (int f = 0; f < FieldCount; f++)
        e->value[f] = -1;
    e->exists = false;
    e->dirty = false;
    e->row = 0;
    say("Removed: the game uses the default settings from its next launch.");
}

static void editor_input(u64 down)
{
    Editor *e = &app.editor;
    const int rows = editor_rows(e);
    const int whitelist_row = e->is_default ? -1 : FieldCount;

    if (down & HidNpadButton_AnyUp)
        e->row = (e->row + rows - 1) % rows;
    if (down & HidNpadButton_AnyDown)
        e->row = (e->row + 1) % rows;
    if (!app.clock_control.owner && e->row >= FieldCpu && e->row <= FieldMem)
        e->row = (down & HidNpadButton_AnyUp) ? FieldNotify : FieldBattery;
    const int step = down & HidNpadButton_AnyRight ? 1 : down & HidNpadButton_AnyLeft ? -1 : 0;
    if (e->is_default && e->row == FieldCount && (step || (down & HidNpadButton_A))) {
        if (!e->battery_min) { say("Reload DockPerf backend v10 to edit the minimum."); return; }
        int pct = (int)e->battery_min + (step ? step : 1);
        if (pct >= 1 && pct <= 100) {
            e->battery_min = (unsigned)pct;
            e->dirty = true;
        }
        return;
    }
    if (step && e->row < FieldCount)
        change_field(e, e->row, step);
    if (step && e->row == whitelist_row && e->whitelist >= 0) {
        e->whitelist = !e->whitelist;
        e->dirty = true;
    }
    if (down & HidNpadButton_A) {
        if (e->row < FieldCount)
            change_field(e, e->row, 1);
        else if (e->row == whitelist_row && e->whitelist >= 0) {
            e->whitelist = !e->whitelist;
            e->dirty = true;
        }
    }
    if (down & HidNpadButton_B)
        app.screen = e->is_default ? ScreenMenu : ScreenGames;
}

//----------------------------------------------------------------------------- input

static void module_input(u64 down)
{
    static uint64_t ids[CANDIDATES_MAX];
    const unsigned count = whitelist_candidates(ids, CANDIDATES_MAX);
    const int rows = MODULE_ACTIONS + (int)count;
    if (app.module_row >= rows)
        app.module_row = rows - 1;
    if (down & HidNpadButton_AnyUp)
        app.module_row = (app.module_row + rows - 1) % rows;
    if (down & HidNpadButton_AnyDown)
        app.module_row = (app.module_row + 1) % rows;
    if ((down & HidNpadButton_A) && app.module_row >= MODULE_ACTIONS) {
        const uint64_t id = ids[app.module_row - MODULE_ACTIONS];
        const bool attach = !kaihen_ini_attaches(app.kaihen_ini, id);
        char *next = kaihen_ini_set_game_attach(app.kaihen_ini, id, attach);
        if (next && write_text(KAIHEN_INI_PATH, next)) {
            free(app.kaihen_ini);
            app.kaihen_ini = next;
            say("%s %016llX. Reboot and run Kaihen to apply.", attach ? "Added" : "Removed",
                (unsigned long long)id);
        } else {
            free(next);
            say("Could not write kaihen.ini.");
        }
        return;
    }
    if (down & HidNpadButton_A) {
        const char *error = "";
        bool ok;
        if (app.module_row == 0)
            ok = module_install(MODULE_DIR, dockperf_module_start,
                                (size_t)(dockperf_module_end - dockperf_module_start), &error);
        else
            ok = module_restore(MODULE_DIR, &error);
        if (ok)
            say(app.module_row == 0 ? "Installed. Start the game again to load it."
                                    : "Restored kaiHEN's module.");
        else
            say("Failed: %s", error);
        module_inspect(MODULE_DIR, dockperf_module_start + 0x40, &app.module);
    }
    if (down & HidNpadButton_B)
        app.screen = ScreenMenu;
}

static void input(u64 down)
{
    if (down)
        app.message[0] = '\0';
    switch (app.screen) {
        case ScreenMenu:
            if (down & HidNpadButton_AnyUp)
                app.menu_row = (app.menu_row + 6) % 7;
            if (down & HidNpadButton_AnyDown)
                app.menu_row = (app.menu_row + 1) % 7;
            if (down & HidNpadButton_A) {
                static const Screen targets[] = { ScreenStatus, ScreenGames, ScreenEditor, ScreenModule, ScreenLog, ScreenCapture, ScreenClocks };
                if (targets[app.menu_row] == ScreenEditor)
                    open_editor(-1);
                else
                    app.screen = targets[app.menu_row];
                if (app.screen == ScreenLog)
                    load_log();
                if (app.screen == ScreenClocks) {
                    client_clock_control(&app.client,&app.clock_control);app.clock_draft=app.clock_control;
                    DockPerfKey key={0};client_get_profile(&app.client,&key,&app.clock_profile);
                    for(unsigned i=0;i<3;i++)app.clock_count[i]=client_clock_rates(&app.client,i,app.clock_rates[i]);
                }
            }
            break;
        case ScreenStatus:
            if (down & HidNpadButton_B)
                app.screen = ScreenMenu;
            break;
        case ScreenCapture:
            if (down & HidNpadButton_AnyUp) app.capture_row=(app.capture_row+2)%3;
            if (down & HidNpadButton_AnyDown) app.capture_row=(app.capture_row+1)%3;
            if (down & HidNpadButton_B) app.screen=ScreenMenu;
            break;
        case ScreenClocks: {
            if(down&HidNpadButton_AnyUp)app.clocks_row=(app.clocks_row+5)%6;
            if(down&HidNpadButton_AnyDown)app.clocks_row=(app.clocks_row+1)%6;
            int step=down&HidNpadButton_AnyLeft?-1:down&(HidNpadButton_AnyRight|HidNpadButton_A)?1:0;
            if(step && app.clocks_row==0)app.clock_draft.owner=!app.clock_draft.owner;
            else if(step && app.clocks_row==1)app.clock_draft.uncapped=!app.clock_draft.uncapped;
            else if(step && app.clocks_row>=2 && app.clocks_row<=4 && app.clock_draft.owner) {
                unsigned i=(unsigned)app.clocks_row-2;
                uint32_t *value=i==0?&app.clock_profile.cpu_hz:i==1?&app.clock_profile.gpu_hz:&app.clock_profile.mem_hz;
                unsigned pos=0;while(pos<app.clock_count[i] && app.clock_rates[i][pos]!=*value)pos++;
                if(pos==app.clock_count[i])pos=0;
                pos=(pos+app.clock_count[i]+step)%app.clock_count[i];*value=app.clock_rates[i][pos];
            } else if((down&HidNpadButton_A) && app.clocks_row==5) {
                Result rc=client_save_clock_profile(&app.client,&app.clock_profile,&app.clock_draft);
                if(R_FAILED(rc))say("Clock settings failed: 0x%08X. Update the backend.",(unsigned)rc);
                else {app.clock_control=app.clock_draft;app.defaults=app.clock_profile;say("Clock selection and default targets saved.");}
            }
            if(down&HidNpadButton_B)app.screen=ScreenMenu;
            break;
        }
        case ScreenGames:
            if (app.game_count && (down & HidNpadButton_AnyUp))
                app.game_row = (app.game_row + (int)app.game_count - 1) % (int)app.game_count;
            if (app.game_count && (down & HidNpadButton_AnyDown))
                app.game_row = (app.game_row + 1) % (int)app.game_count;
            if (app.game_count && (down & HidNpadButton_A))
                open_editor(indices[app.game_row]);
            if (down & HidNpadButton_B)
                app.screen = ScreenMenu;
            break;
        case ScreenEditor: editor_input(down); break;
        case ScreenModule: module_input(down); break;
        case ScreenLog: {
            const int visible = 14;
            const int bottom = app.log_count > (unsigned)visible ? (int)app.log_count - visible : 0;
            if ((down & HidNpadButton_AnyUp) && app.log_top > 0)
                app.log_top = app.log_top > 10 ? app.log_top - 10 : 0;
            if ((down & HidNpadButton_AnyDown) && app.log_top < bottom)
                app.log_top = app.log_top + 10 < bottom ? app.log_top + 10 : bottom;
            if ((down & HidNpadButton_AnyRight) && app.log_left < 480)
                app.log_left += 40;
            if ((down & HidNpadButton_AnyLeft) && app.log_left > 0)
                app.log_left -= 40;
            if (down & HidNpadButton_X)
                load_log();
            if (down & HidNpadButton_B)
                app.screen = ScreenMenu;
            break;
        }
    }
}

#include "actions.h"
