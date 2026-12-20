// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "core.h"
typedef struct {
    uint64_t pid;
    uint32_t backend,owned,base[5],last[5],power;
    bool captured;
    bool blocked;
    uint64_t error_pid;
    uint32_t error_epoch,error;
} DpClockOwner;
bool dp_clock_eligible(const DpCore *);
void dp_clock_targets(const DpCore *,bool,uint32_t [3]);
void dp_clock_tick(DpClockOwner *,const DpCore *,DockPerfClockStatus *,bool);
