#include "core.h"
#include "device.h"
#include "store.h"
#include "capture.h"
#include "clock_control.h"
#include <kaihen.h>
#include <kaihen/plugin.h>
#include <stdlib.h>
#include <string.h>
#include <switch.h>
#include <sys/stat.h>

u32 __nx_applet_type = AppletType_None;
size_t __nx_heap_size = 0x200000;
void __appInit(void) {}
void __appExit(void) {}
typedef struct {
    Mutex lock;
    DpCore core;
    bool mounted;
    uint64_t revision;
    bool persist;
} DpApp;
static DpApp app;
static uint64_t milliseconds(void) { return armTicksToNs(armGetSystemTick()) / 1000000; }
static bool exiting(Handle event, s64 delay) {
    s32 index = -1;
    return R_SUCCEEDED(svcWaitSynchronization(&index, &event, 1, delay));
}

#include "request.h"
static void serve(Handle stop) {
    static DpDevice device;
    static DpTransport transport;
    static DpStore store;
    static DpCapture capture;
    static DpClockOwner clocks;
    dp_history_load(&store);
    uint64_t next_config = 0, force_config = 0;
    uint32_t last_sent_seq = 0;
    time_t config_time = 0;
    off_t config_size = -1;
    while (!exiting(stop, 0)) {
        uint64_t now = milliseconds();
        // Disk access must never hold the lock used by IPC replies.
        mutexLock(&app.lock);
        DpSettings settings = app.core.settings;
        uint64_t revision = app.revision;
        bool persist = app.persist;
        mutexUnlock(&app.lock);
        if (app.mounted && persist) {
            bool saved = dp_save(DP_CONFIG, &settings);
            mutexLock(&app.lock);
            if (saved && app.revision == revision) app.persist = false;
            if (!saved) app.core.log.lost++;
            mutexUnlock(&app.lock);
            next_config = now + 1000;
        } else if (app.mounted && now >= next_config) {
            struct stat st;
            bool read = stat(DP_CONFIG, &st) == 0 &&
                (st.st_mtime != config_time || st.st_size != config_size || now >= force_config) &&
                dp_load(DP_CONFIG, &settings);
            if (read) {
                mutexLock(&app.lock);
                if (app.revision == revision && !app.persist) {
                    if(memcmp(&app.core.settings,&settings,sizeof(settings)))app.core.clock_epoch++;
                    app.core.settings = settings;
                    dp_decide(&app.core);
                    config_time = st.st_mtime; config_size = st.st_size;
                    force_config = now + 30000;
                }
                mutexUnlock(&app.lock);
            }
            next_config = now + 1000;
        }
        mutexLock(&app.lock);
        bool enabled = app.core.settings.global.enabled;
        uint32_t interval = app.core.settings.global.interval_ms;
        if (interval < 1000) interval = 1000;
        mutexUnlock(&app.lock);
        // Monitoring remains available while mode overrides are disabled.
        mutexLock(&app.lock);
        uint64_t registered_pid = app.core.registered ? app.core.registration.process_id : 0;
        if (!device.pid && app.core.registered)
            device.pid = app.core.registration.process_id;
        mutexUnlock(&app.lock);
        DpSample sample = dp_device_sample(&device, now, registered_pid);
        uint64_t program = pluginRunningApplication();
        mutexLock(&app.lock);
        app.core.hen_program = program;
        dp_sample(&app.core, &sample);
        // Persist the resolved identity, including transient PM-failure recovery.
        sample = app.core.sample;
        for (unsigned i = 0; i < 3; i++)
            if (device.range_ready[i]) {
                app.core.ranges[i] = device.ranges[i];
                app.core.clock_tables[i]=device.clock_tables[i];
            }
        if (app.core.registered && !memcmp(sample.build, (uint8_t[16]){0}, 16))
            memcpy(sample.build, app.core.registration.build_id, 16);
        mutexUnlock(&app.lock);
        mutexLock(&app.lock);
        DpCore clock_snapshot=app.core;
        mutexUnlock(&app.lock);
        DockPerfClockStatus clock_status;
        dp_clock_tick(&clocks,&clock_snapshot,&clock_status,false);
        mutexLock(&app.lock);
        app.core.clock_status=clock_status;
        mutexUnlock(&app.lock);
        if (app.mounted)
            dp_history_record(&store, &sample);
        mutexLock(&app.lock);
        DockPerfModuleRegistration registration = app.core.registration;
        DockPerfMailboxCommand cmd = app.core.command;
        bool attached = app.core.registered;
        bool live = attached &&
                    ((app.core.initial_flags & DockPerfStatus_Live) ||
                     !(app.core.initial_flags & DockPerfStatus_StartSystem)) &&
                    !(app.core.initial_flags & DockPerfStatus_NoOverride);
        bool poll = app.core.settings.options.poll;
        mutexUnlock(&app.lock);
        if (live && registration.module_version < 4 && (enabled || cmd.seq != last_sent_seq)) {
            DockPerfMailbox box;
            if (dp_transport_send(&transport, &registration, &cmd, &box, now, poll && enabled)) {
                last_sent_seq = cmd.seq;
                mutexLock(&app.lock);
                if (app.core.registered &&
                    app.core.registration.process_id == registration.process_id) {
                    app.core.status.flags |= DockPerfStatus_Observed;
                    if (box.calls[0] || box.calls[1] || box.calls[4])
                        app.core.status.flags |= DockPerfStatus_ModeRead;
                    if (box.delivered_seq == cmd.seq && cmd.seq != app.core.initial_seq)
                        app.core.status.flags |= DockPerfStatus_EventSent;
                }
                mutexUnlock(&app.lock);
            }
        }
        dp_transport_close(&transport);
        if (app.mounted) {
            mutexLock(&app.lock);
            DpCore snapshot = app.core;
            mutexUnlock(&app.lock);
            dp_log(&store, &snapshot, now);
            mutexLock(&app.lock);
            app.core.log = snapshot.log;
            mutexUnlock(&app.lock);
        }
        // Capture only runs on this worker. No disk/memory work in IPC or hooks.
        mutexLock(&app.lock);
        DockPerfCaptureStatus task=app.core.capture;
        bool same_game=app.core.registered && app.core.registration.process_id==task.process_id;
        mutexUnlock(&app.lock);
        if (capture.status.state==DockPerfCapture_Scanning || capture.status.state==DockPerfCapture_Dumping) {
            if (task.job!=capture.status.job || task.state==DockPerfCapture_Cancelled)
                dp_capture_finish(&capture,DockPerfCapture_Cancelled,0);
        }
        if (task.state==DockPerfCapture_Queued) {
            if (app.mounted) dp_capture_begin(&capture,&task);
            else {
                capture.status=task;
                capture.status.state=DockPerfCapture_Failed;
                capture.status.result=DpCaptureIo;
            }
        }
        if (capture.status.job==task.job &&
            (capture.status.state==DockPerfCapture_Scanning || capture.status.state==DockPerfCapture_Dumping)) {
            if (!same_game) dp_capture_finish(&capture,DockPerfCapture_Failed,DpCaptureProcessGone);
            else dp_capture_device_step(&capture);
        }
        mutexLock(&app.lock);
        if (app.core.capture.job==capture.status.job &&
            app.core.capture.state!=DockPerfCapture_Cancelled && app.core.capture.state!=DockPerfCapture_Armed)
            app.core.capture=capture.status;
        mutexUnlock(&app.lock);
        if (exiting(stop, (s64)interval * 1000000))
            break;
    }
    if (capture.manifest || capture.part || capture.map)
        dp_capture_finish(&capture,DockPerfCapture_Cancelled,0);
    mutexLock(&app.lock);
    DpCore clock_final=app.core;
    mutexUnlock(&app.lock);
    DockPerfClockStatus clock_stopped;
    dp_clock_tick(&clocks,&clock_final,&clock_stopped,true);
    mutexLock(&app.lock);
    DpSettings final_settings = app.core.settings;
    bool final_save = app.persist;
    dp_withdraw(&app.core);
    DockPerfModuleRegistration r = app.core.registration;
    DockPerfMailboxCommand cmd = app.core.command;
    bool registered = app.core.registered;
    mutexUnlock(&app.lock);
    if (app.mounted && final_save) (void)dp_save(DP_CONFIG, &final_settings);
    if (registered && r.module_version < 4) {
        DockPerfMailbox box;
        (void)dp_transport_send(&transport, &r, &cmd, &box, milliseconds(), false);
    }
    dp_transport_close(&transport);
    dp_device_close(&device);
}
int main(void) {
    Handle ready = 0, control = 0, stop = 0;
    Result rc = pluginRuntimeInitializeWithService(&ready, &control);
    if (R_FAILED(rc))
        return EXIT_FAILURE;
    mutexInit(&app.lock);
    dp_core_init(&app.core);
    bool fs_open = R_SUCCEEDED(fsInitialize());
    if (fs_open)
        app.mounted = R_SUCCEEDED(fsdevMountSdmc());
    if (app.mounted) {
        mkdir("sdmc:/kaihen/config", 0777);
        mkdir("sdmc:/kaihen/logs", 0777);
        (void)dp_load(DP_CONFIG, &app.core.settings);
        dp_decide(&app.core);
    }
    if (R_SUCCEEDED(setsysInitialize())) {
        SetSysFirmwareVersion v;
        if (R_SUCCEEDED(setsysGetFirmwareVersion(&v)))
            hosversionSet(MAKEHOSVERSION(v.major, v.minor, v.micro));
        setsysExit();
    }
    static PluginService service;
    rc = pluginServiceStart(&service, control, request, &app);
    if (R_SUCCEEDED(rc))
        rc = pluginServiceAcceptExit(&service, &stop);
    if (R_SUCCEEDED(rc)) {
        svcSignalEvent(ready);
        serve(stop);
    }
    if (service.started)
        pluginServiceStop(&service);
    if (app.mounted)
        fsdevUnmountAll();
    if (fs_open)
        fsExit();
    pluginRuntimeExit();
    return R_SUCCEEDED(rc) ? EXIT_SUCCESS : EXIT_FAILURE;
}
