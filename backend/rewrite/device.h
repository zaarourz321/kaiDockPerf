#pragma once
#include "core.h"
#include <kaihen.h>
#include <switch.h>
typedef struct {
    bool pm, loader, power, apm, thermal, sensor, clocks, clock[3];
    TsSession ts;
    ClkrstSession clock_session[3];
    uint64_t retry, pid, identify_retry;
    uint8_t build[16];
    DockPerfClockRange ranges[3];
    DockPerfClockTable clock_tables[3];
    bool range_ready[3], pdm, focus_valid;
    uint64_t focus_program;
    int32_t focus_first, focus_last, focus_count;
    DockPerfFocus focus;
} DpDevice;
void dp_device_close(DpDevice *);
DpSample dp_device_sample(DpDevice *, uint64_t, uint64_t);
typedef struct {
    Service ro;
    Handle process;
    uint64_t pid, address, retry;
    uint32_t written_seq;
    bool written, open;
} DpTransport;
void dp_transport_close(DpTransport *);
bool dp_transport_send(DpTransport *, const DockPerfModuleRegistration *,
                       const DockPerfMailboxCommand *, DockPerfMailbox *, uint64_t, bool);
