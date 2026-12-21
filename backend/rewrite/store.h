#pragma once
#include "core.h"
#define DP_CONFIG "sdmc:/kaihen/config/dockperf.ini"
#define DP_LOG "sdmc:/kaihen/logs/dockperf.log"
#define DP_HISTORY "sdmc:/kaihen/config/dockperf-seen.ini"
typedef struct {
    uint8_t build[16];
    uint64_t program;
    unsigned launches, order;
} DpHistoryEntry;
typedef struct {
    DpHistoryEntry entries[256];
    unsigned count, order;
    uint64_t last_pid, last_log;
    uint64_t logged_pid, logged_registration, logged_program;
    uint32_t flags, logged_seq;
    DockPerfModuleReport logged_report;
    DockPerfClockStatus logged_clocks;
    bool logged;
} DpStore;
void dp_history_load(DpStore *);
void dp_history_record(DpStore *, const DpSample *);
void dp_log(DpStore *, DpCore *, uint64_t);
