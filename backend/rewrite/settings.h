#pragma once
#include <dockperf/protocol.h>
#include <stdbool.h>
#include <stdio.h>
#define DP_PROFILES 64
#define DP_CPU_CAP 1702400000u
#define DP_GPU_CAP 1389750000u
#define DP_MEM_CAP 4266000000u
typedef struct {
    unsigned char hook, method, op, perf, inject, poll, module_id, force;
} DpOptions;
typedef struct {
    DockPerfGlobal global;
    DockPerfClockControl clock_control;
    DockPerfProfile defaults, profiles[DP_PROFILES];
    unsigned count;
    DpOptions options;
} DpSettings;
void dp_defaults(DpSettings *);
bool dp_global_valid(const DockPerfGlobal *);
bool dp_profile_valid(const DockPerfProfile *);
int dp_find(const DpSettings *, const DockPerfKey *);
bool dp_set(DpSettings *, const DockPerfProfile *);
bool dp_delete(DpSettings *, const DockPerfKey *);
DockPerfProfile dp_resolve(const DpSettings *, uint64_t, const uint8_t *, uint8_t *);
bool dp_parse(FILE *, DpSettings *);
bool dp_write(FILE *, const DpSettings *);
bool dp_load(const char *, DpSettings *);
bool dp_save(const char *, const DpSettings *);
void dp_activate_profile(DpSettings *, const DockPerfProfile *);
