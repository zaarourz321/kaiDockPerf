#pragma once
#include "settings.h"
#include <stddef.h>
#define DP_VERSION 23
typedef struct {
    uint64_t time_ms, pid, program;
    uint8_t build[16];
    uint32_t hz[3], charge;
    int32_t temperature;
    bool plugged, unplugged, power_known, mode_known, docked;
    bool identity_valid; // PID query succeeded, including a confirmed no-application reply.
    DockPerfFocus focus;
} DpSample;
typedef struct {
    DpSettings settings;
    DpSample sample;
    DockPerfStatus status;
    DockPerfClockRange ranges[3];
    DockPerfClockTable clock_tables[3];
    DockPerfClockStatus clock_status;
    uint32_t clock_epoch;
    DockPerfLogInfo log;
    DockPerfModuleRegistration registration;
    DockPerfModuleReport module_report;
    DockPerfCaptureStatus capture;
    uint64_t capture_ignore_pid;
    DockPerfMailboxCommand command;
    uint64_t registered_at, hen_program;
    uint32_t initial_seq, initial_flags, sync_flags;
    bool hot, latched, registered, dirty;
} DpCore;
typedef enum { DpOk, DpBadInput, DpNotFound, DpIo } DpError;
void dp_core_init(DpCore *);
void dp_sample(DpCore *, const DpSample *);
void dp_decide(DpCore *);
void dp_withdraw(DpCore *);
DpError dp_dispatch(DpCore *, uint32_t, const void *, size_t, void *, size_t *);
