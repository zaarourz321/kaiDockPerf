#include "../backend/rewrite/core.h"
#include "../hook/source/live.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static DpCore c;
static DockPerfMailboxCommand cmd;
static size_t bytes;
static DockPerfModuleSync feedback = {.process_id=70};
static void exchange(void) {
    assert(dp_dispatch(&c, DockPerfCommand_ModuleSync, &feedback, sizeof feedback,
                       &cmd, &bytes)==DpOk && bytes==sizeof cmd);
    feedback.received_seq=cmd.seq;
}
#define SEND(id, value) dp_dispatch(&c, DockPerfCommand_##id, &(value), sizeof(value), NULL, &bytes)

int main(void) {
    dp_core_init(&c);
    c.settings.global.enabled=0;
    DpSample s={.pid=70,.program=0x040074A01BF12000,.mode_known=true,.plugged=true,
        .temperature=45000,.identity_valid=true,.power_known=true,.focus={.reason=FocusLost}};
    dp_sample(&c,&s);
    DockPerfModuleRegistration reg={.protocol=1,.module_version=4,.process_id=70,.mailbox_address=0x40000};
    DockPerfModuleReply reply;
    assert(dp_dispatch(&c,32,&reg,sizeof reg,&reply,&bytes)==DpOk && dockperf_session_enabled(&reply));
    assert(reply.report_op==255 && (reply.flags & DockPerfModuleFlag_Poll));
    uint64_t cursor=((uint64_t)reply.seq<<2)|3;
    DockPerfProfile profile={.key={.kind=DockPerfKey_Program},.set_mask=DockPerfField_Mode};
    memcpy(profile.key.key,&s.program,8);
    const uint8_t modes[]={DockPerfMode_Docked,DockPerfMode_Handheld,DockPerfMode_Docked,
                           DockPerfMode_System,DockPerfMode_Docked};
    const uint8_t expected[]={1,0,1,255,1};
    exchange();
    for (unsigned i=0;i<sizeof modes;i++) {
        profile.mode=modes[i];
        assert(SEND(SetProfile,profile)==DpOk);
        uint32_t prior=cmd.seq;
        exchange(); // acknowledgement of previous revision must be ignored
        assert(!c.sync_flags && cmd.seq!=prior && cmd.report_op==expected[i] && cmd.notify);
        exchange();
        assert(c.sync_flags==DockPerfStatus_Observed);
        assert(dockperf_next_event(&cursor,cmd,true,true)==DOCKPERF_MESSAGE_OPERATION_MODE_CHANGED);
        assert(dockperf_next_event(&cursor,cmd,true,true)==DOCKPERF_MESSAGE_PERFORMANCE_MODE_CHANGED);
        assert(!dockperf_next_event(&cursor,cmd,true,true));
        feedback.read_seq=feedback.event_seq=cmd.seq;
        exchange();
        dp_sample(&c,&s);
        assert((c.status.flags&DockPerfStatus_ModeRead) && (c.status.flags&DockPerfStatus_EventSent));
    }
    DockPerfKey wrong=profile.key;
    wrong.key[1]^=1;
    assert(SEND(RefreshMode,wrong)==DpBadInput);
    assert(SEND(RefreshMode,profile.key)==DpOk);
    exchange();
    assert(!c.sync_flags && cmd.report_op==1 && dockperf_next_event(&cursor,cmd,true,true));
    DockPerfGlobal g=c.settings.global;
    g.enabled=0;
    assert(SEND(SetGlobal,g)==DpOk);
    exchange();
    assert(cmd.notify && cmd.report_op==255 && dockperf_next_event(&cursor,cmd,true,true));
    g.enabled=1;
    assert(SEND(SetGlobal,g)==DpOk);
    exchange();
    assert(cmd.report_op==1);
    s.temperature=80000;
    dp_sample(&c,&s);
    exchange();
    assert(cmd.report_op==255 && (c.status.flags&DockPerfStatus_Hot));
    profile.set_mask|=DockPerfField_Notify;
    profile.notify=0;
    assert(SEND(SetProfile,profile)==DpOk);
    exchange();
    assert(!cmd.notify && SEND(RefreshMode,profile.key)==DpBadInput);
    feedback.process_id++;
    assert(SEND(ModuleSync,feedback)==DpNotFound);
    puts("Live mode sync tests passed for one launch, stale replies, reapply, disable and thermal pause");
}
