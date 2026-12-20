#include "../backend/rewrite/clock_control.h"
#include <dockperf/clock_rates.h>
#include <kaihen.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static bool present,uncapped,boost,fail_once,sky_fail,apm_noop,missing_override;
static unsigned active_services,active_clocks,initialized,native_writes,sky_writes,probes,resets;
static uint32_t hz[3],overrides[5];
Result kaihenGetRoSession(Service *s){probes++;if(missing_override)return MAKERESULT(Module_Libnx,LibnxError_NotFound);s->session=1;return 0;}
Result kaihenAttachProcess(Service *s){assert(s->session==5);return 0;}
Result kaihenOpenHomebrewSession(Service *r,Service *s){assert(r->session==1||r->session==5);s->session=2;active_services++;return 0;}
Result henOpenPlugin(Service *h,const HenPluginName *n,Service *s){
    assert(h->session==2&&!strcmp(n->name,"sky-clk"));
    if(!present)return MAKERESULT(Module_Libnx,LibnxError_NotFound);
    s->session=3;active_services++;return 0;
}
void serviceClose(Service *s){assert(s->session>=2&&s->session<=5&&active_services);active_services--;s->session=0;}
Result smGetService(Service *s,const char *name){assert(!strcmp(name,"apm:sys")||!strcmp(name,"ldr:ro"));s->session=!strcmp(name,"ldr:ro")?5:4;active_services++;return 0;}
Result clkrstInitialize(void){initialized++;return 0;}
void clkrstExit(void){assert(initialized);initialized--;}
Result clkrstOpenSession(ClkrstSession *s,PcvModuleId i,unsigned mode){assert(mode==3&&i<=2);s->index=i;active_clocks++;return 0;}
void clkrstCloseSession(ClkrstSession *s){(void)s;assert(active_clocks);active_clocks--;}
Result clkrstGetClockRate(ClkrstSession *s,uint32_t *value){*value=hz[s->index];return 0;}
Result clkrstSetClockRate(ClkrstSession *s,uint32_t value){
    native_writes++;if(fail_once&&s->index==1){fail_once=false;return 0xbeef;}
    hz[s->index]=value;return 0;
}
void svcSleepThread(int64_t ns){assert(ns==300000);}
Result clockDispatch(Service *s,uint32_t command,const void *in,size_t size,void *out,size_t out_size){
    const uint32_t *words=in;
    if(s->session==4){
        if(command==7){assert(out_size==4);*(uint32_t *)out=boost?0x00030002:0x10000;return 0;}
        assert(command==0&&size==4);resets++;
        if(!apm_noop){hz[0]=998400000;hz[1]=561000000;hz[2]=1600000000;}
        return 0;
    }
    assert(s->session==3&&present);
    if(command==0){assert(out_size==4);*(uint32_t *)out=5;return 0;}
    if(command==0x100){assert(size==64&&words[0]==2&&out_size==8);((uint32_t *)out)[0]=1;((uint32_t *)out)[1]=0x4f0;return 0;}
    if(command==0x101){
        assert(size==12&&words[0]==1&&out_size==64&&words[2]<=64);
        uint8_t context[0x4f0]={0};memcpy(context+40,overrides,20);memset(out,0,64);
        memcpy(out,context+words[1],words[2]);return 0;
    }
    if(command==10){assert(size==8&&words[0]==5&&words[1]==1&&out_size==64);memset(out,0,64);((uint64_t *)out)[0]=uncapped;return 0;}
    assert(command==8&&size==8&&words[0]<4);
    if(sky_fail&&words[0]==1){sky_fail=false;return 0xcafe;}
    overrides[words[0]]=words[1];sky_writes++;
    if(words[0]<3&&words[1])hz[words[0]]=words[1];
    return 0;
}
static DpCore setup(void){
    DpCore c;dp_core_init(&c);
    c.registered=true;c.registration.process_id=90;c.module_report.done_mask=1;
    c.settings.clock_control=(DockPerfClockControl){1,1};
    c.settings.defaults.mode=1;c.settings.defaults.cpu_hz=1702400000;
    c.settings.defaults.gpu_hz=1389750000;c.settings.defaults.mem_hz=4266000000u;
    c.sample=(DpSample){.pid=90,.program=0x0400486024DEC000,.temperature=43000,.charge=80,
        .mode_known=true,.power_known=true,.plugged=true};dp_decide(&c);
    const uint32_t raw[3][2]={{409000000,2500000000u},{306000000,1500000000},{1600000000,4266000000u}};
    for(unsigned i=0;i<3;i++)dp_clock_table(i,2,raw[i],2,&c.clock_tables[i]);
    hz[0]=998400000;hz[1]=561000000;hz[2]=1600000000;return c;
}
static void clean(void){assert(!active_services&&!active_clocks&&!initialized);}
int main(void){
    DpCore c=setup();DpClockOwner owner={0};DockPerfClockStatus status;
    c.settings.clock_control.owner=0;dp_clock_tick(&owner,&c,&status,false);
    assert(!native_writes&&!sky_writes&&!probes);clean();
    missing_override=true;
    c.settings.clock_control.owner=1;boost=true;dp_clock_tick(&owner,&c,&status,false);
    assert(!native_writes&&status.backend==3&&!status.result);clean();boost=false;
    DockPerfClockTable gpu=c.clock_tables[1];c.clock_tables[1].count=0;
    dp_clock_tick(&owner,&c,&status,false);assert(status.result&&!native_writes&&!owner.blocked);clean();
    c.clock_tables[1]=gpu;
    dp_clock_tick(&owner,&c,&status,false);
    assert(status.backend==1&&!status.result&&status.active_mask==7);
    assert(hz[0]==1702400000&&hz[1]==1389750000&&hz[2]==4266000000u);clean();
    c.settings.clock_control.owner=0;dp_clock_tick(&owner,&c,&status,false);
    assert(!owner.owned&&!status.result&&hz[0]==998400000&&hz[1]==561000000&&hz[2]==1600000000);clean();
    // Partial apply errors restore already-written domains, then block until a new request.
    c.settings.clock_control.owner=1;fail_once=true;dp_clock_tick(&owner,&c,&status,false);
    assert(status.result==0xbeef&&!owner.owned&&hz[0]==998400000&&hz[2]==1600000000);clean();
    unsigned writes=native_writes;dp_clock_tick(&owner,&c,&status,false);assert(native_writes==writes&&status.result==0xbeef);
    c.clock_epoch++;dp_clock_tick(&owner,&c,&status,false);assert(!status.result&&owner.owned);clean();
    dp_clock_tick(&owner,&c,&status,true);assert(!owner.owned);clean();
    c=setup();owner=(DpClockOwner){0};dp_clock_tick(&owner,&c,&status,false);clean();
    c.sample.plugged=false;c.sample.unplugged=true;c.settings.defaults.battery=1;c.settings.clock_control.uncapped=0;
    dp_decide(&c);dp_clock_tick(&owner,&c,&status,false);
    assert(resets==1&&!status.result&&hz[0]==1523200000&&hz[1]==612000000);clean();
    c.settings.clock_control.owner=0;hz[1]=306000000; // An OS-owned change must survive release.
    dp_clock_tick(&owner,&c,&status,false);
    assert(!owner.owned&&hz[1]==306000000&&hz[0]==998400000&&hz[2]==1600000000);clean();
    c=setup();owner=(DpClockOwner){0};dp_clock_tick(&owner,&c,&status,false);
    apm_noop=true;c.sample.plugged=false;c.sample.unplugged=true;dp_decide(&c);
    dp_clock_tick(&owner,&c,&status,false);apm_noop=false;
    assert(!owner.owned&&!status.result&&hz[0]==998400000&&hz[1]==561000000&&hz[2]==1600000000);clean();
    // A present SkyOC backend is the only hardware writer. Preserve its overrides/governor/VRR.
    c=setup();owner=(DpClockOwner){0};present=true;uncapped=true;
    const uint32_t original[]={700000000,408000000,0,0x020202,60};memcpy(overrides,original,sizeof(original));
    writes=native_writes;dp_clock_tick(&owner,&c,&status,false);
    assert(status.backend==2&&!status.result&&native_writes==writes&&overrides[3]==0x020101);
    assert(overrides[1]==1389750000&&overrides[2]==4266000000u&&overrides[4]==60);clean();
    // User changes to a SkyOC override are retained when giving control back.
    overrides[1]=561000000;c.settings.clock_control.owner=0;dp_clock_tick(&owner,&c,&status,false);
    assert(!owner.owned&&overrides[0]==original[0]&&overrides[1]==561000000&&overrides[3]==original[3]);clean();
    c=setup();owner=(DpClockOwner){0};uncapped=false;c.sample.plugged=false;c.sample.unplugged=true;
    c.settings.defaults.battery=1;dp_decide(&c);dp_clock_tick(&owner,&c,&status,false);
    assert(!status.result&&status.requested[0]==1523200000&&status.requested[1]==612000000);clean();
    c.sample.charge=5;dp_decide(&c);dp_clock_tick(&owner,&c,&status,false);assert(!owner.owned);clean();
    c=setup();owner=(DpClockOwner){0};uncapped=true;sky_fail=true;memcpy(overrides,original,sizeof(original));
    dp_clock_tick(&owner,&c,&status,false);
    assert(status.result==0xcafe&&!owner.owned&&!memcmp(overrides,original,sizeof(original)));clean();
    puts("Actual clock controller passed: external no-writes, OS boost, direct/bridge writes, restoration, rollback, limits and session cleanup");
}
