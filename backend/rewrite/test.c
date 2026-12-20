#include "core.h"
#include "store.h"
#include <assert.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static DpError call(DpCore *c, uint32_t id, const void *in, size_t n, void *out, size_t *size) {
    unsigned char bytes[80];
    memset(bytes, 0xa5, sizeof(bytes));
    DpError rc = dp_dispatch(c, id, in, n, bytes, size);
    assert(*size <= 64);
    for (size_t i = 64; i < sizeof(bytes); i++)
        assert(bytes[i] == 0xa5);
    if (rc == DpOk && out)
        memcpy(out, bytes, *size);
    return rc;
}
#define CALL(id, in, out) call(&c, id, &in, sizeof(in), &out, &n)
static void settings_tests(void) {
    DpSettings a;
    dp_defaults(&a);
    const char ini[] = "[global]\nenabled=1\nbattery_min_pct=17\n[default]\nmode=handheld_plus\n"
                       "[game.040074A01BF12000]\nmode=docked\nbattery=1\n[build.AB12]\nnotify=0\n"
                       "[test]\nhook=spoof\nmailbox=poll\n";
    FILE *f = tmpfile();
    assert(f);
    fputs(ini, f);
    rewind(f);
    assert(dp_parse(f, &a));
    fclose(f);
    assert(a.global.enabled && a.global.battery_min_pct == 17 && a.count == 2 && a.options.poll);
    uint8_t build[16] = {0xab, 0x12}, source;
    DockPerfProfile p = dp_resolve(&a, UINT64_C(0x040074A01BF12000), build, &source);
    assert(source == 1 && p.mode == 1 && p.battery == 1 && p.notify == 0);
    DpSettings b;
    dp_defaults(&b);
    f = tmpfile();
    assert(f && dp_write(f, &a));
    rewind(f);
    assert(dp_parse(f, &b));
    fclose(f);
    assert(!memcmp(&a, &b, sizeof(a)));
    f = tmpfile();
    assert(f);
    fputs("[global]\nenabled=0\ninterval_ms=1\n[default]\nmode=garbage\n", f);
    rewind(f);
    assert(dp_parse(f, &a));
    fclose(f);
    assert(a.global.enabled && a.defaults.mode == 3);
    f = tmpfile();
    assert(f);
    fputs("[game.0400000000000001]\nmode=docked\ngpu_hz=9\n", f);
    rewind(f);
    assert(dp_parse(f, &a));
    fclose(f);
    assert(a.count == 2);
    p = (DockPerfProfile){.key = {.kind = 2}, .mode = 1, .set_mask = 1};
    for (unsigned i = 0; i < DP_PROFILES; i++) {
        uint64_t id = i + 1;
        memcpy(p.key.key, &id, 8);
        if (a.count < DP_PROFILES)
            assert(dp_set(&a, &p));
    }
    assert(a.count == DP_PROFILES);
    uint64_t id = 9999;
    memcpy(p.key.key, &id, 8);
    assert(!dp_set(&a, &p));
    assert(dp_delete(&a, &a.profiles[0].key));
    assert(a.count == DP_PROFILES - 1);
}
static void engine_tests(void) {
    DpCore c;
    dp_core_init(&c);
    size_t n;
    uint32_t dummy = 0, version[2];
    assert(CALL(DockPerfCommand_GetVersion, dummy, version) == DpOk && n == 8 && version[0] == 1 &&
           version[1] == DP_VERSION);
    DockPerfStatus status;
    assert(CALL(DockPerfCommand_GetStatus, dummy, status) == DpOk && n == 48);
    assert(!(status.flags & DockPerfStatus_Disabled));
    DockPerfGlobal g = c.settings.global;
    g.enabled = 1;
    assert(CALL(DockPerfCommand_SetGlobal, g, dummy) == DpOk);
    DockPerfProfile p = c.settings.defaults;
    p.mode = 1;
    p.battery = 1;
    assert(CALL(DockPerfCommand_SetProfile, p, dummy) == DpOk);
    DpSample s = {.time_ms = 100,
                  .pid = 70,
                  .program = UINT64_C(0x040074A01BF12000),
                  .temperature = 45000,
                  .mode_known = true,
                  .unplugged = true,
                  .power_known = true,
                  .charge = 75,
                  .focus = {.reason = FocusExact}};
    s.build[0] = 0xab;
    dp_sample(&c, &s);
    assert(c.command.report_op == 1 && c.command.report_perf == 1);
    DockPerfModuleRegistration reg = {
        .protocol = 1, .module_version = 2, .process_id = 70, .mailbox_address = 0x40000};
    reg.build_id[0] = 0xab;
    DockPerfModuleReply r;
    assert(CALL(DockPerfCommand_ModuleRegister, reg, r) == DpOk && n == 20 &&
           (r.flags & DockPerfModuleFlag_Live));
    assert(c.status.flags & DockPerfStatus_Module);
    uint64_t pid = 70;
    DockPerfMailboxCommand command;
    assert(CALL(DockPerfCommand_ModulePoll, pid, command) == DpOk && n == 8);
    pid = 71;
    assert(CALL(DockPerfCommand_ModulePoll, pid, command) == DpNotFound);
    uint32_t seq = c.command.seq;
    p.mode = 3;
    assert(CALL(DockPerfCommand_SetProfile, p, dummy) == DpOk);
    assert(c.command.seq != seq && c.command.report_op == 0 && c.command.report_perf == 1);
    s.temperature = 80000;
    dp_sample(&c, &s);
    assert(c.command.report_perf == 0 && (c.status.flags & DockPerfStatus_Hot));
    s.temperature = 70000;
    dp_sample(&c, &s);
    assert(c.status.flags & DockPerfStatus_Hot);
    s.temperature = 64000;
    dp_sample(&c, &s);
    assert(!(c.status.flags & DockPerfStatus_Hot));
    g.enabled = 0;
    assert(CALL(DockPerfCommand_SetGlobal, g, dummy) == DpOk);
    assert(c.command.report_op == 255 && c.command.report_perf == 255 && !c.command.notify);
    assert(CALL(DockPerfCommand_GetStatus, dummy, status) == DpOk &&
           (status.flags & DockPerfStatus_Disabled));
    assert(CALL(DockPerfCommand_GetGlobal, dummy, g) == DpOk && !g.enabled);
    g.enabled = 1;
    assert(CALL(DockPerfCommand_SetGlobal, g, dummy) == DpOk);
    p.mode = 0;
    assert(CALL(DockPerfCommand_SetProfile, p, dummy) == DpOk);
    assert(CALL(DockPerfCommand_ModuleRegister, reg, r) == DpOk && !r.flags);
    reg.mailbox_address = 1;
    assert(CALL(DockPerfCommand_ModuleRegister, reg, r) == DpBadInput);
    reg.mailbox_address = UINT64_MAX;
    assert(CALL(DockPerfCommand_ModuleRegister, reg, r) == DpBadInput);
    reg.mailbox_address = 0x40000;
    reg.protocol = 2;
    assert(CALL(DockPerfCommand_ModuleRegister, reg, r) == DpBadInput);
    DockPerfDefaults defaults = {.profile = p, .battery_min_pct = 19};
    assert(CALL(DockPerfCommand_SaveDefaults, defaults, dummy) == DpOk &&
           c.settings.global.battery_min_pct == 19);
    defaults.battery_min_pct = 0;
    assert(CALL(DockPerfCommand_SaveDefaults, defaults, dummy) == DpBadInput);
    uint8_t out[64], in[64] = {0};
    const uint32_t required[] = {2, 3, 4, 5, 7, 8, 10, 12, 32, 33, 34};
    for (unsigned i = 0; i < sizeof(required) / sizeof(*required); i++)
        assert(call(&c, required[i], in, 0, out, &n) == DpBadInput);
    assert(call(&c, 999, in, 64, out, &n) == DpBadInput);
    // Arbitrary IPC payloads must never produce oversized replies or corrupt the store.
    uint32_t seed = 7;
    for (unsigned iteration = 0; iteration < 20000; iteration++) {
        for (unsigned i = 0; i < 64; i++) {
            seed = seed * 1664525u + 1013904223u;
            in[i] = (uint8_t)(seed >> 24);
        }
        call(&c, seed % 40, in, (seed >> 8) % 65, out, &n);
        assert(c.settings.count <= DP_PROFILES && dp_global_valid(&c.settings.global));
        assert(c.status.flags & DockPerfStatus_ExternalClocks);
    }
}
static void storage_tests(void) {
    char previous[1024], path[] = "/tmp/dockperf-v12-XXXXXX";
    assert(getcwd(previous, sizeof(previous)) && mkdtemp(path) && chdir(path) == 0);
    assert(mkdir("sdmc:", 0700) == 0 && mkdir("sdmc:/kaihen", 0700) == 0);
    assert(mkdir("sdmc:/kaihen/config", 0700) == 0 && mkdir("sdmc:/kaihen/logs", 0700) == 0);
    DpSettings a, b;
    dp_defaults(&a);
    dp_defaults(&b);
    a.global.enabled = 1;
    assert(dp_save(DP_CONFIG, &a) && dp_load(DP_CONFIG, &b));
    assert(!memcmp(&a, &b, sizeof(a)));
    assert(rename(DP_CONFIG, DP_CONFIG ".tmp") == 0);
    dp_defaults(&b);
    assert(dp_load(DP_CONFIG, &b) && b.global.enabled);
    assert(dp_save(DP_CONFIG, &b));
    DpStore store = {0}, loaded = {0};
    DpSample sample = {.pid = 5, .program = 0x04001234};
    sample.build[0] = 0xee;
    dp_history_record(&store, &sample);
    dp_history_record(&store, &sample);
    dp_history_load(&loaded);
    assert(loaded.count == 1 && loaded.entries[0].launches == 1);
    sample.pid = 6;
    dp_history_record(&store, &sample);
    loaded = (DpStore){0};
    dp_history_load(&loaded);
    assert(loaded.count == 1 && loaded.entries[0].launches == 2 &&
           loaded.entries[0].program == sample.program);
    DpCore c;
    dp_core_init(&c);
    dp_log(&store, &c, 0);
    uint64_t size = c.log.sd_size;
    assert(size > 0 && !c.log.lost);
    dp_log(&store, &c, 1);
    assert(c.log.sd_size == size);
    c.status.flags ^= DockPerfStatus_Focus;
    dp_log(&store, &c, 2);
    assert(c.log.sd_size > size);
    FILE *f = fopen(DP_LOG, "r");
    char line[256];
    assert(f && fgets(line, sizeof(line), f));
    fclose(f);
    char version[16];snprintf(version,sizeof(version),"v=%u",DP_VERSION);
    assert(strstr(line, version)&&strstr(line,"pid=")&&strstr(line,"reg_pid="));
    // The diagnostic report must trigger logging without a flag/PID change.
    c.module_report = (DockPerfModuleReport){.kind=DockPerfReport_Hooks, .modules=3,
        .tables=2, .relocations=40, .scan_flags=DockPerfScan_Present};
    const char *reasons[] = {"no-matching-mode-imports", "sdk-original-unresolved", "hook-write-failed"};
    for (unsigned i=0;i<3;i++) {
        if (i==1) { c.module_report.found_mask=1; c.module_report.unresolved_mask=1; }
        if (i==2) {
            c.module_report.failed_mask=1; c.module_report.last_rc=0x1359;
            c.module_report.last_address=0x123456789ULL;
            c.module_report.scan_flags|=DockPerfScan_BadSlot;
        }
        size=c.log.sd_size;
        dp_log(&store,&c,3+i);
        assert(c.log.sd_size>size&&!c.log.lost);
        f=fopen(DP_LOG,"r"); assert(f);
        bool reason=false, address=false, rc=false, symbol=false;
        while(fgets(line,sizeof(line),f)) {
            if(strstr(line,reasons[i])) reason=true;
            if(strstr(line,"last_address=0x0000000123456789")) address=true;
            if(strstr(line,"last_rc=0x00001359")) rc=true;
            if(strstr(line,"hook oe.GetOperationMode found=")) symbol=true;
        }
        fclose(f);
        assert(reason&&symbol);
        if(i==2) assert(address&&rc);
        size=c.log.sd_size; dp_log(&store,&c,6+i); assert(c.log.sd_size==size);
    }
    unlink(DP_CONFIG);
    unlink(DP_HISTORY);
    unlink(DP_LOG);
    assert(rmdir("sdmc:/kaihen/config") == 0 && rmdir("sdmc:/kaihen/logs") == 0);
    assert(rmdir("sdmc:/kaihen") == 0 && rmdir("sdmc:") == 0);
    assert(chdir(previous) == 0 && rmdir(path) == 0);
}
int main(void) {
    settings_tests();
    engine_tests();
    storage_tests();
    puts("Rewritten settings, IPC engine, history and disk IO passed (20,000 payloads)");
}
