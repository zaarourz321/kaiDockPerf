// SPDX-License-Identifier: GPL-2.0-only
// SkyOC IPC layouts and CPU repeat-write behaviour adapted from Horizon-OC/Sky-OC
// 45266730bc2cc09b4ebbadacbadbee29dd18ebbc. Copyright (c) Souldbminer, Lightos_
// and Sky OC Contributors. GPL-2.0, without warranty; see LICENSE.
#include "clock_control.h"
#include <dockperf/clock_rates.h>
#include <kaihen.h>
#include <switch.h>
#include <string.h>
enum { ClockUnavailable=0xD101,ClockRestore=0xD102 };
static Result sky_open(Service *out,bool *present) {
    Service ro={0},hen={0};*present=false;
    Result rc=kaihenGetRoSession(&ro);
    bool own_ro=false;
    // Native plugins receive SM/FS handles, not hbloader's ldr:ro override.
    // Bind a temporary session instead of treating that missing override as
    // failure to find SkyOC. Never close hbloader's borrowed session.
    if(rc==MAKERESULT(Module_Libnx,LibnxError_NotFound)) {
        rc=smGetService(&ro,"ldr:ro");
        own_ro=R_SUCCEEDED(rc);
        if(R_SUCCEEDED(rc))rc=kaihenAttachProcess(&ro);
    }
    if(R_SUCCEEDED(rc))rc=kaihenOpenHomebrewSession(&ro,&hen);
    if(own_ro)serviceClose(&ro);
    if(R_FAILED(rc))return rc;
    HenPluginName name={0};memcpy(name.name,"sky-clk",8);
    rc=henOpenPlugin(&hen,&name,out);serviceClose(&hen);
    if(rc==MAKERESULT(Module_Libnx,LibnxError_NotFound))return 0;
    if(R_FAILED(rc))return rc;
    *present=true;uint32_t api=0;
    rc=serviceDispatchOut(out,0,api);
    if(R_SUCCEEDED(rc)&&api!=5)rc=MAKERESULT(Module_Libnx,LibnxError_IncompatSysVer);
    return rc;
}
static Result sky_context(Service *s,uint32_t overrides[5]) {
    struct { uint32_t command,size; uint8_t input[56]; } request={.command=2};
    struct { uint32_t slot,total; } reply;
    Result rc=serviceDispatchInOut(s,0x100,request,reply);
    if(R_FAILED(rc))return rc;
    if(reply.total<60 || reply.total>0x500)return ClockUnavailable;
    uint8_t context[0x500];
    for(uint32_t offset=0;offset<reply.total;) {
        uint32_t length=reply.total-offset;if(length>64)length=64;
        struct { uint32_t slot,offset,length; } chunk={reply.slot,offset,length};
        uint8_t bytes[64];
        rc=serviceDispatchInOut(s,0x101,chunk,bytes);if(R_FAILED(rc))return rc;
        memcpy(context+offset,bytes,length);offset+=length;
    }
    // Stable context: freqs[5], realFreqs[5], overrideFreqs[5].
    memcpy(overrides,context+40,20);return 0;
}
static Result sky_set(Service *s,unsigned clock,uint32_t hz) {
    struct { uint32_t clock,hz; } request={clock,hz};
    return serviceDispatchIn(s,8,request);
}
static Result sky_uncapped(Service *s,bool *uncapped) {
    struct { uint32_t start,count; } request={5,1};uint64_t reply[8]={0};
    Result rc=serviceDispatchInOut(s,10,request,reply);
    if(R_SUCCEEDED(rc))*uncapped=reply[0]!=0;
    return rc;
}
typedef struct { ClkrstSession session[3];bool open[3],initialized; } Native;
static Result native_open(Native *n) {
    memset(n,0,sizeof(*n));Result rc=clkrstInitialize();if(R_FAILED(rc))return rc;
    n->initialized=true;
    const PcvModuleId modules[]={PcvModuleId_CpuBus,PcvModuleId_GPU,PcvModuleId_EMC};
    for(unsigned i=0;i<3;i++) {
        rc=clkrstOpenSession(&n->session[i],modules[i],3);
        if(R_FAILED(rc))return rc;
        n->open[i]=true;
    }
    return 0;
}
static void native_close(Native *n) {
    for(unsigned i=0;i<3;i++)if(n->open[i])clkrstCloseSession(&n->session[i]);
    if(n->initialized)clkrstExit();
}
static Result native_set(Native *n,unsigned clock,uint32_t hz) {
    Result rc=clkrstSetClockRate(&n->session[clock],hz);
    if(!clock && R_SUCCEEDED(rc)){svcSleepThread(300000);rc=clkrstSetClockRate(&n->session[clock],hz);}
    return rc;
}
static uint32_t power_key(const DpCore *c) {
    return c->sample.docked?3:c->sample.plugged?2:c->sample.unplugged?0:1;
}
static Result reset_apm(const DpCore *c) {
    if(!c->sample.mode_known)return ClockRestore;
    Service apm={0};Result rc=smGetService(&apm,"apm:sys");
    if(R_SUCCEEDED(rc)){
        uint32_t mode=c->sample.docked?1:0;
        rc=serviceDispatchIn(&apm,0,mode);serviceClose(&apm);
    }
    return rc;
}
static Result native_boost(bool *boost) {
    Service apm={0};Result rc=smGetService(&apm,"apm:sys");
    if(R_SUCCEEDED(rc)){
        uint32_t configuration=0;rc=serviceDispatchOut(&apm,7,configuration);
        serviceClose(&apm);
        if(R_SUCCEEDED(rc))*boost=configuration>=0x00030002 && configuration<=0x00030005;
    }
    return rc;
}
static Result release_owner(DpClockOwner *o,const DpCore *c,Service *sky,bool present) {
    if(!o->owned){*o=(DpClockOwner){0};return 0;}
    Result rc=0;
    if(o->backend==2) {
        if(!present){*o=(DpClockOwner){0};return 0;}
        uint32_t current[5];rc=sky_context(sky,current);if(R_FAILED(rc))return rc;
        const unsigned order[]={2,1,0,3};
        for(unsigned n=0;n<4;n++) {
            unsigned i=order[n];if(!(o->owned&(1u<<i)))continue;
            if(current[i]!=o->last[i]){o->owned&=~(1u<<i);continue;}
            rc=sky_set(sky,i,o->base[i]);if(R_FAILED(rc))return rc;
            o->owned&=~(1u<<i);
        }
    } else {
        bool changed=power_key(c)!=o->power;
        if(changed) {
            rc=reset_apm(c);if(R_FAILED(rc))return rc;
        }
        {
            Native n;rc=native_open(&n);
            if(R_SUCCEEDED(rc))for(int i=2;i>=0;i--)if(o->owned&(1u<<i)) {
                uint32_t current=0;rc=clkrstGetClockRate(&n.session[i],&current);if(R_FAILED(rc))break;
                if(current==o->last[i]) {
                    uint32_t restore=o->base[i];
                    if(changed)restore=dp_clock_nearest(&c->clock_tables[i],restore,
                        dp_clock_cap((unsigned)i,false,c->sample.docked,c->sample.plugged,c->sample.unplugged));
                    rc=restore?native_set(&n,(unsigned)i,restore):ClockRestore;
                }
                if(R_FAILED(rc))break;
                o->owned&=~(1u<<i);
            }
            native_close(&n);if(R_FAILED(rc))return rc;
        }
    }
    *o=(DpClockOwner){0};return 0;
}
void dp_clock_tick(DpClockOwner *o,const DpCore *c,DockPerfClockStatus *status,bool stop) {
    *status=(DockPerfClockStatus){.owner=c->settings.clock_control.owner};
    bool eligible=!stop&&dp_clock_eligible(c);
    bool blocked=o->blocked && o->error_epoch==c->clock_epoch && o->error_pid==c->registration.process_id;
    uint32_t prior_error=blocked?o->error:0;
    if(blocked)eligible=false;
    if(!eligible&&!o->owned){
        *o=(DpClockOwner){0};
        if(blocked){o->blocked=true;o->error=prior_error;o->error_epoch=c->clock_epoch;o->error_pid=c->registration.process_id;}
        status->result=prior_error;return;
    }
    Service sky={0};bool present=false;Result rc=sky_open(&sky,&present);
    bool boost=false;
    bool touched=false;
    if(R_FAILED(rc))goto done;
    unsigned backend=present?2:1;
    if(o->owned && (!eligible || o->pid!=c->registration.process_id || o->backend!=backend ||
                    (backend==1 && o->power!=power_key(c)))) {
        rc=release_owner(o,c,&sky,present);if(R_FAILED(rc)||!eligible)goto done;
    }
    if(!eligible)goto done;
    bool uncapped=c->settings.clock_control.uncapped;
    if(present){bool allowed=false;rc=sky_uncapped(&sky,&allowed);if(R_FAILED(rc))goto done;uncapped=uncapped&&allowed;}
    uint32_t target[3];dp_clock_targets(c,uncapped,target);
    memcpy(status->requested,target,sizeof(target));
    // Unknown tables/rates must not silently become a write to an arbitrary rate.
    uint8_t source;DockPerfProfile p=dp_resolve(&c->settings,c->status.program_id,c->status.build_id,&source);
    const uint32_t raw[]={p.cpu_hz,p.gpu_hz,p.mem_hz};
    for(unsigned i=0;i<3;i++)if(raw[i]&&!target[i]){rc=ClockUnavailable;goto done;}
    if(!target[0]&&!target[1]&&!target[2]){rc=release_owner(o,c,&sky,present);goto done;}
    if(present) {
        uint32_t current[5];rc=sky_context(&sky,current);if(R_FAILED(rc))goto done;
        if(!o->captured){memcpy(o->base,current,sizeof(current));o->captured=true;}
        o->pid=c->registration.process_id;o->backend=2;
        uint32_t governor=o->base[3];
        if(target[0])governor=(governor&~0xffu)|1;
        if(target[1])governor=(governor&~0xff00u)|0x100;
        const unsigned order[]={3,2,0,1};
        for(unsigned n=0;n<4;n++) {
            unsigned i=order[n];uint32_t hz=i==3?governor:target[i]?target[i]:o->base[i];
            if(current[i]==hz)continue;
            touched=true;rc=sky_set(&sky,i,hz);if(R_FAILED(rc))goto done;
            o->last[i]=hz;
            if(hz==o->base[i])o->owned&=~(1u<<i);else o->owned|=1u<<i;
        }
    } else {
        rc=native_boost(&boost);if(R_FAILED(rc)||boost)goto done;
        Native n;rc=native_open(&n);
        if(R_SUCCEEDED(rc)) {
            o->pid=c->registration.process_id;o->backend=1;o->power=power_key(c);
            const unsigned order[]={2,0,1};
            for(unsigned j=0;j<3;j++) {
                unsigned i=order[j];uint32_t current=0;
                rc=clkrstGetClockRate(&n.session[i],&current);if(R_FAILED(rc))break;
                uint32_t hz=target[i];
                if(!hz){if(!(o->owned&(1u<<i)))continue;hz=o->base[i];}
                if(current==hz)continue;
                if(!(o->owned&(1u<<i)))o->base[i]=current;
                // Track the first accepted CPU write even if its repeat fails.
                touched=true;Result write=clkrstSetClockRate(&n.session[i],hz);
                if(R_FAILED(write)){rc=write;break;}
                o->last[i]=hz;o->owned|=1u<<i;
                if(!i){svcSleepThread(300000);write=clkrstSetClockRate(&n.session[i],hz);}
                uint32_t observed=0;rc=clkrstGetClockRate(&n.session[i],&observed);
                if(R_SUCCEEDED(rc))o->last[i]=observed;
                if(R_FAILED(write)){rc=write;break;}
                if(R_FAILED(rc))break;
                if(observed!=hz){rc=ClockUnavailable;break;}
                if(hz==o->base[i])o->owned&=~(1u<<i);
            }
        }
        native_close(&n);
    }
done:
    if(R_FAILED(rc)) {
        uint32_t error=rc;
        bool block=touched||o->owned;
        if(o->owned){Result restore=release_owner(o,c,&sky,present);if(R_FAILED(restore))error=restore;}
        if(block){o->blocked=true;o->error=error;o->error_epoch=c->clock_epoch;o->error_pid=c->registration.process_id;}
        else *o=(DpClockOwner){0}; // Boot-time service/table discovery can recover without a write retry.
        rc=error;
    } else if(blocked) {
        o->blocked=true;o->error=prior_error;o->error_epoch=c->clock_epoch;o->error_pid=c->registration.process_id;
        rc=prior_error;
    }
    status->backend=boost?3:o->backend;status->active_mask=o->owned&7;status->result=rc;
    memcpy(status->applied,c->sample.hz,sizeof(status->applied));
    if(serviceIsActive(&sky))serviceClose(&sky);
}
