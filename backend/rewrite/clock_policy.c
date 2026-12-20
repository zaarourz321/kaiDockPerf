// SPDX-License-Identifier: GPL-2.0-only
#include "clock_control.h"
#include <dockperf/clock_rates.h>
#include <limits.h>
bool dp_clock_eligible(const DpCore *c) {
    const DpSample *s=&c->sample;
    uint8_t source;
    DockPerfProfile p=dp_resolve(&c->settings,c->status.program_id,c->status.build_id,&source);
    bool battery=p.battery && s->charge<=100 && s->charge>=c->settings.global.battery_min_pct;
    return c->settings.clock_control.owner && c->settings.global.enabled && c->registered &&
        c->status.program_id && p.mode && c->module_report.done_mask &&
        s->temperature>=0 && s->temperature<(int32_t)c->settings.global.soc_limit_c*1000 &&
        !c->hot && s->mode_known && s->power_known && (s->docked || s->plugged || battery);
}
void dp_clock_targets(const DpCore *c,bool uncapped,uint32_t out[3]) {
    uint8_t source;
    DockPerfProfile p=dp_resolve(&c->settings,c->status.program_id,c->status.build_id,&source);
    const uint32_t targets[]={p.cpu_hz,p.gpu_hz,p.mem_hz};
    for(unsigned i=0;i<3;i++) out[i]=dp_clock_nearest(&c->clock_tables[i],targets[i],
        dp_clock_cap(i,uncapped,c->sample.docked,c->sample.plugged,c->sample.unplugged));
}
