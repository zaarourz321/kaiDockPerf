#include "store.h"
#include <ctype.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

void dp_history_load(DpStore *s) {
    FILE *f = fopen(DP_HISTORY, "r");
    if (!f)
        return;
    char line[192];
    DpHistoryEntry *entry = NULL;
    while (fgets(line, sizeof(line), f)) {
        if (!strncmp(line, "[build.", 7)) {
            entry = NULL;
            char *end = strchr(line + 7, ']');
            if (!end || s->count == 256)
                continue;
            size_t n = (size_t)(end - (line + 7));
            if (!n || n > 32 || (n & 1))
                continue;
            DpHistoryEntry e = {0};
            bool valid = true;
            for (size_t i = 0; i < n; i++) {
                int c = tolower((unsigned char)line[7 + i]);
                int d = isdigit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
                if (d < 0) {
                    valid = false;
                    break;
                }
                e.build[i / 2] |= (uint8_t)(d << ((i & 1) ? 0 : 4));
            }
            if (valid) {
                entry = &s->entries[s->count++];
                *entry = e;
            }
        } else if (entry) {
            unsigned long long program;
            unsigned value;
            if (sscanf(line, "program_id = %llx", &program) == 1)
                entry->program = program;
            else if (sscanf(line, "launches = %u", &value) == 1)
                entry->launches = value;
            else if (sscanf(line, "order = %u", &value) == 1) {
                entry->order = value;
                if (value >= s->order)
                    s->order = value + 1;
            }
        }
    }
    fclose(f);
}
void dp_history_record(DpStore *s, const DpSample *sample) {
    static const uint8_t zero[16];
    if (!sample->pid) {
        s->last_pid = 0;
        return;
    }
    if (sample->pid == s->last_pid || !sample->program || !memcmp(sample->build, zero, 16))
        return;
    unsigned index = 256;
    for (unsigned i = 0; i < s->count; i++)
        if (!memcmp(s->entries[i].build, sample->build, 16)) {
            index = i;
            break;
        }
    if (index == 256) {
        if (s->count < 256)
            index = s->count++;
        else {
            index = 0;
            for (unsigned i = 1; i < 256; i++)
                if (s->entries[i].order < s->entries[index].order)
                    index = i;
        }
        s->entries[index] = (DpHistoryEntry){0};
    }
    DpHistoryEntry *e = &s->entries[index];
    memcpy(e->build, sample->build, 16);
    e->program = sample->program;
    if (e->launches < UINT32_MAX)
        e->launches++;
    e->order = s->order++;
    FILE *f = fopen(DP_HISTORY ".tmp", "w");
    if (!f)
        return;
    for (unsigned i = 0; i < s->count; i++) {
        e = &s->entries[i];
        fputs("[build.", f);
        for (unsigned j = 0; j < 16; j++)
            fprintf(f, "%02X", e->build[j]);
        fprintf(f, "]\nprogram_id = %016llX\nlaunches = %u\norder = %u\n\n",
                (unsigned long long)e->program, e->launches, e->order);
    }
    bool ok = !ferror(f);
    if (fclose(f) != 0)
        ok = false;
    if (ok) {
        unlink(DP_HISTORY);
        if (rename(DP_HISTORY ".tmp", DP_HISTORY) == 0)
            s->last_pid = sample->pid;
    }
}
static bool hook_log(FILE *f, const DpCore *c) {
    const DockPerfModuleReport *r = &c->module_report;
    if (r->kind != DockPerfReport_Hooks)
        return true;
    bool extended = (r->scan_flags & DockPerfScan_Present) != 0;
    const char *reason = r->done_mask ? "installed" :
        !extended ? "legacy-report-reinstall-module-for-details" :
        !r->modules ? "no-code-modules" :
        !r->tables ? "no-readable-relocation-tables" :
        !r->found_mask ? "no-matching-mode-imports" :
        r->failed_mask ? "hook-write-failed" :
        r->unresolved_mask ? "sdk-original-unresolved" : "no-hooks-installed";
    bool ok = fprintf(f, "hooks reason=%s module_version=%u build=", reason,
                      c->registration.module_version) >= 0;
    for (unsigned i = 0; i < sizeof(c->registration.build_id); i++)
        if (fprintf(f, "%02x", c->registration.build_id[i]) < 0) ok = false;
    if (fprintf(f, " modules=%u tables=%u relocations=%u slots=%u\n",
                r->modules, r->tables, r->relocations, r->slots) < 0) ok = false;
    if (fprintf(f, "hooks found=%08X installed=%08X write_failed=%08X unresolved=%08X code_write=%08X\n",
                r->found_mask, r->done_mask, r->failed_mask, r->unresolved_mask, r->method_mask) < 0)
        ok = false;
    if (fprintf(f, "hooks scan_flags=%08X last_rc=0x%08X last_address=0x%016llX\n",
                r->scan_flags, r->last_rc, (unsigned long long)r->last_address) < 0) ok = false;
    static const struct { uint32_t flag; const char *name; } scans[] = {
        {DockPerfScan_NoModules, "no-code-modules"},
        {DockPerfScan_ModuleLimit, "module-scan-limit-reached"},
        {DockPerfScan_BadDynamic, "invalid-or-unterminated-dynamic-table"},
        {DockPerfScan_NoSymbols, "module-missing-symbol-table"},
        {DockPerfScan_NoStrings, "module-missing-string-table"},
        {DockPerfScan_BadSymbols, "unreadable-symbol-table"},
        {DockPerfScan_BadStrings, "unreadable-string-table"},
        {DockPerfScan_NoRelocations, "module-has-no-rela-import-tables"},
        {DockPerfScan_BadRelocations, "unreadable-or-malformed-relocation-table"},
        {DockPerfScan_BadSymbolIndex, "invalid-import-symbol-index"},
        {DockPerfScan_BadSlot, "unreadable-or-unaligned-import-slot"},
        {DockPerfScan_ExecuteOnly, "execute-only-module-observed"},
        {DockPerfScan_HeaderReadFailed, "module-header-read-failed"},
    };
    for (unsigned i = 0; i < sizeof(scans) / sizeof(scans[0]); i++)
        if ((r->scan_flags & scans[i].flag) && fprintf(f, "hooks scan=%s\n", scans[i].name) < 0)
            ok = false;
    static const char *names[DockPerfHook_Count] = {
        "oe.GetOperationMode", "oe.GetPerformanceMode", "oe.TryPopNotificationMessage",
        "oe.PopNotificationMessage", "apm.GetPerformanceMode",
        "oe.SetOperationModeChangedNotificationEnabled", "oe.SetPerformanceModeChangedNotificationEnabled"
    };
    for (unsigned i = 0; i < DockPerfHook_Count; i++) {
        uint32_t bit = 1u << i;
        if (fprintf(f, "hook %s found=%u installed=%u write_failed=%u unresolved=%u\n",
                    names[i], !!(r->found_mask & bit), !!(r->done_mask & bit),
                    !!(r->failed_mask & bit), !!(r->unresolved_mask & bit)) < 0) ok = false;
    }
    return ok;
}
void dp_log(DpStore *s, DpCore *c, uint64_t now) {
    if (!c->settings.global.log)
        return;
    uint64_t reg_pid = c->registered ? c->registration.process_id : 0;
    if (s->logged && s->logged_seq == c->command.seq && s->flags == c->status.flags && s->logged_pid == c->sample.pid &&
        s->logged_registration == reg_pid && s->logged_program == c->status.program_id &&
        !memcmp(&s->logged_report, &c->module_report, sizeof(s->logged_report)) &&
        !memcmp(&s->logged_clocks,&c->clock_status,sizeof(s->logged_clocks)) &&
        now - s->last_log < 60000)
        return;
    struct stat info;
    bool rotate = stat(DP_LOG, &info) == 0 && info.st_size > 16 * 1024 * 1024;
    FILE *f = fopen(DP_LOG, rotate ? "w" : "a");
    if (!f) {
        c->log.lost++;
        return;
    }
    int written =
        fprintf(f, "v=%u t=%llu program=%016llX pid=%llu reg_pid=%llu flags=%08X mode=%u op=%u perf=%u focus=%u\n",
                DP_VERSION, (unsigned long long)now, (unsigned long long)c->status.program_id,
                (unsigned long long)c->sample.pid,
                (unsigned long long)(c->registered ? c->registration.process_id : 0), c->status.flags,
                c->status.mode, c->status.report_op, c->status.report_perf, c->sample.focus.reason);
    bool ok = written >= 0;
    if (fprintf(f, "sync seq=%u received=%d queried=%d event=%d\n", c->command.seq,
                !!(c->sync_flags & DockPerfStatus_Observed), !!(c->sync_flags & DockPerfStatus_ModeRead),
                !!(c->sync_flags & DockPerfStatus_EventSent)) < 0) ok = false;
    const DockPerfClockStatus *clocks=&c->clock_status;
    if(fprintf(f,"clocks owner=%u backend=%u result=0x%08X active=%X requested=%u,%u,%u observed=%u,%u,%u\n",
        clocks->owner,clocks->backend,clocks->result,clocks->active_mask,
        clocks->requested[0],clocks->requested[1],clocks->requested[2],
        clocks->applied[0],clocks->applied[1],clocks->applied[2])<0)ok=false;
    // Written by the existing disk worker, never by game hooks or the IPC lock.
    // Reports are logged even when they arrive without a status-flag change.
    if (!hook_log(f, c)) ok = false;
    if (fclose(f) != 0)
        ok = false;
    if (!ok) {
        c->log.lost++;
        return;
    }
    if (stat(DP_LOG, &info) == 0)
        c->log.sd_size = (uint64_t)info.st_size;
    s->last_log = now;
    s->logged_pid = c->sample.pid;
    s->logged_registration = reg_pid;
    s->logged_program = c->status.program_id;
    s->flags = c->status.flags;
    s->logged_seq = c->command.seq;
    s->logged_report = c->module_report;
    s->logged_clocks=c->clock_status;
    s->logged = true;
}
