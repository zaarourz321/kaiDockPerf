// SPDX-License-Identifier: GPL-2.0-only
// Range fallback frequency lists adapted from Horizon-OC/Sky-OC,
// commit 45266730bc2cc09b4ebbadacbadbee29dd18ebbc,
// Source/sky-clk/sysmodule/src/board/board_freq_table.cpp.
// Copyright (c) Souldbminer, Lightos_ and Sky OC Contributors.
// GPL version 2; distributed without warranty. See LICENSE.
#pragma once
#include "protocol.h"
#include <limits.h>
#include <stdbool.h>
#include <string.h>
static inline void dp_clock_table(unsigned clock,unsigned type,const uint32_t *raw,unsigned count,
                                  DockPerfClockTable *out) {
    *out=(DockPerfClockTable){0};
    if(clock>=3 || !count || count>64) return;
    static const uint32_t cpu[]={409000000,512000000,614000000,704000000,806000000,908000000,
        985600000,998400000,1011000000,1100800000,1113000000,1203000000,1305000000,
        1408000000,1510000000,1523200000,1612000000,1689600000,1702400000};
    static const uint32_t gpu[]={306000000,408000000,510000000,561000000,612000000,714000000,
        816000000,918000000,1007250000,1109000000,1211000000,1313000000,1389750000};
    static const uint32_t mem[]={1600000000,1904000000,2133000000,2750000000,3200000000};
    uint32_t range[20];
    uint32_t lo=0,hi=UINT32_MAX;
    if(type==2) {
        if(count<2 || raw[0]>raw[1]) return;
        lo=raw[0];hi=raw[1];
        const uint32_t *table=clock==0?cpu:clock==1?gpu:mem;
        count=clock==0?sizeof(cpu)/4:clock==1?sizeof(gpu)/4:sizeof(mem)/4;
        memcpy(range,table,count*4);
        if(clock==2 && (hi==3750000000u || hi==4266000000u))range[count++]=hi;
        raw=range;
    } else if(type!=1) return;
    for(unsigned i=0;i<count;i++) {
        uint32_t hz=raw[i];
        if(hz<100000000 || hz<lo || hz>hi) continue;
        unsigned pos=0;while(pos<out->count && out->hz[pos]<hz)pos++;
        if(pos<out->count && out->hz[pos]==hz)continue;
        memmove(out->hz+pos+1,out->hz+pos,(out->count-pos)*4);
        out->hz[pos]=hz;out->count++;
    }
}
static inline uint32_t dp_clock_nearest(const DockPerfClockTable *table,uint32_t target,uint32_t cap) {
    if(!target)return 0;
    uint32_t best=0;uint64_t distance=UINT64_MAX;
    for(unsigned i=0;i<table->count;i++) {
        uint32_t hz=table->hz[i];if(hz>cap)continue;
        uint64_t delta=hz>target?(uint64_t)hz-target:(uint64_t)target-hz;
        if(delta<distance){distance=delta;best=hz;}
    }
    return best;
}
// SkyOC GetMaxAllowedHz policy: full tables on adequate charger/dock;
// USB charging GPU <=816 MHz; battery CPU <=1523.2/GPU <=612 MHz.
static inline uint32_t dp_clock_cap(unsigned clock,bool uncapped,bool docked,bool plugged,bool battery) {
    if(uncapped || docked || plugged || clock==2)return UINT32_MAX;
    if(battery)return clock==0?1523200000u:612000000u;
    return clock==1?816000000u:UINT32_MAX;
}
