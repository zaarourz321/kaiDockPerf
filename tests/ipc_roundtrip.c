#include "../ui/source/client.h"
#include "../backend/rewrite/core.h"
#include "../backend/rewrite/identity.h"
#include "../hook/source/live.h"
#include <kaihen.h>
#include <dockperf/ipc.h>
#include <assert.h>
#include <string.h>
static DpCore core;
static bool available=true,old_version=false;
Result kaihenGetRoSession(Service *s){s->session=1;return 0;}
Result kaihenOpenHomebrewSession(Service *ro,Service *hen){assert(ro->session==1);hen->session=2;return 0;}
Result henOpenPlugin(Service *hen,const HenPluginName *name,Service *s){
    assert(hen->session==2&&!strcmp(name->name,"dockperf"));
    if(!available)return MAKERESULT(Module_Libnx,LibnxError_NotFound);
    s->session=3;return 0;
}
Result mockDispatch(Service *s,u32 cmd,const void *in,size_t ins,void *out,size_t outs){
    if(!available||s->session!=3)return MAKERESULT(Module_Libnx,LibnxError_NotFound);
    uint8_t reply[64]={0};size_t bytes=0;
    DpError e=dp_dispatch(&core,cmd,in,ins,reply,&bytes);
    if(e==DpNotFound)return MAKERESULT(Module_Libnx,LibnxError_NotFound);
    if(e!=DpOk)return MAKERESULT(Module_Libnx,LibnxError_BadInput);
    // Check the actual client-requested reply size, not just structure sizes.
    assert(bytes==outs);if(bytes)memcpy(out,reply,bytes);
    if(old_version&&cmd==DockPerfCommand_GetVersion){uint32_t *v=out;v[1]=12;}
    return 0;
}
int main(void){
    dp_core_init(&core);core.settings.global.enabled=0;
    Client c;client_open(&c);assert(c.state==ClientOnline&&c.backend_version==DP_VERSION);
    DpSample sample={.time_ms=123,.pid=90,.program=0x0400123400000000,.temperature=43000,
        .mode_known=true,.plugged=true,.power_known=true,.focus={.reason=FocusExact}};
    sample.build[0]=0xab;sample.hz[0]=1234000000;dp_sample(&core,&sample);
    DockPerfStatus status;assert(client_status(&c,&status)&&status.cpu_hz==sample.hz[0]);
    DockPerfGlobal global;assert(client_global(&c,&global)&&!global.enabled);
    global.enabled=1;assert(R_SUCCEEDED(client_set_global(&c,&global)));
    core.settings.options=(DpOptions){0};
    DockPerfModuleRegistration reg={.protocol=1,.module_version=3,.process_id=90,.mailbox_address=0x40000};
    reg.build_id[0]=0xab;DockPerfModuleReply r;size_t bytes;
    assert(dp_dispatch(&core,32,&reg,sizeof(reg),&r,&bytes)==DpOk&&(r.flags&DockPerfModuleFlag_Live));
    assert(dockperf_session_enabled(&r));
    assert(r.report_op==255); // passive System mode, ready for a later edit
    core.hen_program=sample.program;
    DpSample racing=sample;racing.pid=888;racing.time_ms=sample.time_ms+10;racing.identity_valid=true;
    dp_sample(&core,&racing);
    assert(core.registered&&core.sample.pid==90); // stale PM reply cannot erase a fresh registration
    uint64_t registration_time=core.registered_at;
    core.registered_at=racing.time_ms+100;
    dp_sample(&core,&racing);
    assert(core.registered&&core.sample.pid==90); // snapshot timestamp predates registration
    core.registered_at=registration_time;
    DpSample foreground=sample;
    foreground.pid=999;foreground.program=0x0100C3601518C000;foreground.identity_valid=true;
    dp_prefer_registered(&foreground,90,sample.program,true);
    dp_sample(&core,&foreground);
    assert(core.registered&&core.sample.pid==90&&core.sample.program==sample.program);
    foreground.pid=999;foreground.program=0x0100C3601518C000;
    dp_prefer_registered(&foreground,90,sample.program,false);
    assert(foreground.pid==999); // no stale pin after the process ceases to be verifiable
    sample.time_ms=10000;sample.identity_valid=false;sample.pid=0;sample.program=0;
    memset(sample.build,0,sizeof(sample.build));sample.focus.reason=FocusLost;
    dp_sample(&core,&sample);
    assert(client_status(&c,&status)&&status.program_id==0x0400123400000000&&core.registered);
    assert(status.build_id[0]==0xab);
    DockPerfProfile profile={.key={.kind=1},.set_mask=DockPerfField_Mode,.mode=DockPerfMode_Docked};
    profile.key.key[0]=0xab;
    assert(R_SUCCEEDED(client_set_profile(&c,&profile)));
    DockPerfProfile verified;assert(client_get_profile(&c,&profile.key,&verified));
    assert(verified.mode==1&&core.settings.options.hook==2&&core.settings.options.op);
    assert(client_status(&c,&status)&&status.report_op==1);
    // Repeated overlay open/close or PM failures must not drop a registered game.
    for(unsigned retry=0;retry<10;retry++){
        sample.time_ms+=1000;dp_sample(&core,&sample);
        assert(client_status(&c,&status)&&status.program_id&&status.report_op==1&&core.registered);
    }
    // The overlay uses the same handshake and sends the same profile/global packets.
    Service overlay={0};uint32_t version;assert(R_SUCCEEDED(dockperfConnect(&overlay,&version))&&version==DP_VERSION);
    DockPerfFocusStatus focus;assert(R_SUCCEEDED(serviceDispatchOut(&overlay,11,focus))&&focus.status.report_op==1);
    profile.mode=DockPerfMode_HandheldPlus;assert(R_SUCCEEDED(serviceDispatchIn(&overlay,3,profile)));
    assert(client_status(&c,&status)&&status.report_op==0&&status.report_perf==1);
    DockPerfModuleReport hooks={.process_id=90,.kind=DockPerfReport_Hooks,.done_mask=1};
    hooks.scan_flags=DockPerfScan_Present;
    hooks.unresolved_mask=2;
    hooks.last_address=0x123456789ULL;
    assert(dp_dispatch(&core,33,&hooks,sizeof(hooks),&r,&bytes)==DpOk);
    assert(core.module_report.unresolved_mask==2&&core.module_report.last_address==0x123456789ULL);
    // Already installed v3 modules may still send the old 40-byte prefix.
    assert(dp_dispatch(&core,33,&hooks,40,&r,&bytes)==DpOk);
    assert(!core.module_report.scan_flags&&!core.module_report.last_address);
    assert(dp_dispatch(&core,33,&hooks,41,&r,&bytes)==DpOk);
    assert(!core.module_report.scan_flags&&!core.module_report.last_address);
    assert(dp_dispatch(&core,33,&hooks,39,&r,&bytes)==DpBadInput);
    assert(dp_dispatch(&core,33,&hooks,sizeof(hooks),&r,&bytes)==DpOk);
    assert(client_status(&c,&status)&&(status.flags&DockPerfStatus_Live));
    hooks.done_mask=0;
    assert(dp_dispatch(&core,33,&hooks,sizeof(hooks),&r,&bytes)==DpOk);
    assert(client_status(&c,&status)&&(status.flags&DockPerfStatus_Failed)&&!(status.flags&DockPerfStatus_Live));
    DockPerfMailboxCommand command;uint64_t pid=90;
    assert(dp_dispatch(&core,34,&pid,sizeof(pid),&command,&bytes)==DpOk&&command.report_perf==1);
    DockPerfDefaults defaults={.profile=core.settings.defaults,.battery_min_pct=18};
    assert(R_SUCCEEDED(client_save_defaults(&c,&defaults.profile,18))&&client_battery_min(&c)==18);
    DockPerfLogInfo log;assert(client_log_info(&c,&log));
    DockPerfClockRange range;client_clock_range(&c,1,&range);assert(range.cap_hz==DP_GPU_CAP);
    for(unsigned i=0;i<64;i++)core.clock_tables[1].hz[i]=100000000+i*20000000;
    core.clock_tables[1].count=64;
    uint32_t list[65];assert(client_clock_rates(&c,1,list)==65&&list[0]==0&&list[64]==1360000000);
    DockPerfClockControl control;assert(client_clock_control(&c,&control)&&!control.owner);
    DockPerfProfile original=core.settings.defaults,clock_profile=original;
    clock_profile.gpu_hz=1389750000;clock_profile.mem_hz=4266000000u;
    control=(DockPerfClockControl){1,1};
    assert(R_SUCCEEDED(client_save_clock_profile(&c,&clock_profile,&control)));
    assert(core.settings.clock_control.owner&&core.settings.defaults.mem_hz==4266000000u);
    assert(!(core.status.flags&DockPerfStatus_ExternalClocks));
    control.owner=2;assert(R_FAILED(client_save_clock_profile(&c,&original,&control)));
    assert(core.settings.clock_control.owner==1&&core.settings.defaults.mem_hz==4266000000u);
    control=(DockPerfClockControl){0};assert(R_SUCCEEDED(client_save_clock_profile(&c,&original,&control)));
    assert(R_SUCCEEDED(client_delete_profile(&c,&profile.key)));
    global.enabled=0;assert(R_SUCCEEDED(client_set_global(&c,&global)));
    assert(client_status(&c,&status)&&status.cpu_hz&&status.report_op==255);
    // The UI only queues work; existing status/IPC remains usable while armed.
    DockPerfCaptureStatus capture;
    assert(client_capture_status(&c,&capture)&&capture.state==DockPerfCapture_Idle);
    assert(R_SUCCEEDED(client_capture(&c,0)));
    assert(client_capture_status(&c,&capture)&&capture.state==DockPerfCapture_Queued&&capture.process_id==90);
    assert(R_FAILED(client_capture(&c,1))); // don't overwrite a live job
    assert(R_SUCCEEDED(client_capture_cancel(&c)));
    assert(client_capture_status(&c,&capture)&&capture.state==DockPerfCapture_Cancelled);
    assert(R_SUCCEEDED(client_capture(&c,1)));
    assert(client_capture_status(&c,&capture)&&capture.state==DockPerfCapture_Armed);
    assert(dp_dispatch(&core,32,&reg,sizeof(reg),&r,&bytes)==DpOk);
    assert(core.capture.state==DockPerfCapture_Armed); // same PID is not a fresh launch
    reg.process_id=91;
    assert(dp_dispatch(&core,32,&reg,sizeof(reg),&r,&bytes)==DpOk);
    assert(client_capture_status(&c,&capture)&&capture.state==DockPerfCapture_Queued&&capture.process_id==91);
    assert(capture.program_id==core.hen_program&&capture.build_id[0]==0xab);
    assert(R_SUCCEEDED(client_capture_cancel(&c)));
    // Filtered next-launch capture waits through a different game's registration.
    DockPerfCaptureRequest filtered={.mode=1,.program_id=0x0400486024DEC000};
    assert(dp_dispatch(&core,13,&filtered,sizeof(filtered),&r,&bytes)==DpOk);
    reg.process_id=92;
    assert(dp_dispatch(&core,32,&reg,sizeof(reg),&r,&bytes)==DpOk);
    assert(core.capture.state==DockPerfCapture_Armed);
    core.hen_program=filtered.program_id;reg.process_id=93;
    assert(dp_dispatch(&core,32,&reg,sizeof(reg),&r,&bytes)==DpOk);
    assert(core.capture.state==DockPerfCapture_Queued&&core.capture.process_id==93);
    assert(R_SUCCEEDED(client_capture_cancel(&c)));
    available=false;assert(!client_status(&c,&status)&&c.state==ClientOffline);
    available=true;assert(client_status(&c,&status)&&c.state==ClientOnline);
    sample.identity_valid=true;sample.time_ms+=10000;dp_sample(&core,&sample);
    assert(client_status(&c,&status)&&!status.program_id&&!core.registered);
    assert(R_FAILED(client_capture(&c,0))); // no stale/unregistered process capture
    client_close(&c);old_version=true;client_open(&c);
    assert(c.state==ClientMismatch&&!client_writable(&c));client_close(&c);
    puts("NRO client / shared overlay transport / backend / v3 module roundtrips passed");
}
