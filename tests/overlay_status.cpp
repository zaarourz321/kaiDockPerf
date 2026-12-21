#include "../overlay/source/profile.hpp"
#include <cassert>
#include <cstring>
int main(){
    dp::Editor editor{};
    editor.draft.key.kind=DockPerfKey_Program;
    assert(editor.display(0)=="Auto / System");
    editor.cycle(0);
    assert(editor.display(0)=="System" && editor.dirty());
    editor.cycle(0);
    assert(editor.display(0)=="Docked");
    DockPerfStatus s{};
    s.program_id=0x0400123400000000;s.mode=DockPerfMode_Docked;
    s.flags=DockPerfStatus_Running|DockPerfStatus_Module|DockPerfStatus_Live|DockPerfStatus_Plugged;
    s.report_op=DOCKPERF_OP_CONSOLE;s.report_perf=DOCKPERF_PERF_BOOST;
    assert(!std::strcmp(dp::holdReason(s),"Docked target"));
    s.flags|=DockPerfStatus_Focus;
    assert(!std::strcmp(dp::holdReason(s),"Docked target"));
    s.flags&=~DockPerfStatus_Focus;s.report_op=DOCKPERF_REPORT_PASSTHROUGH;
    assert(!std::strcmp(dp::holdReason(s),"Pass-through"));
    s.mode=DockPerfMode_HandheldPlus;s.report_op=0;
    assert(!std::strcmp(dp::holdReason(s),"Handheld+"));
    s.flags|=DockPerfStatus_Hot;
    assert(!std::strcmp(dp::holdReason(s),"Thermal pause"));
    s.flags&=~(DockPerfStatus_Hot|DockPerfStatus_Module);
    assert(!std::strcmp(dp::holdReason(s),"No module"));
    assert(!dp::canRefresh(s));
    s.flags=DockPerfStatus_Module|DockPerfStatus_Live|DockPerfStatus_NotifyNow|DockPerfStatus_Sync;
    assert(dp::canRefresh(s));
    assert(!std::strcmp(dp::delivery(s),"Waiting for sync"));
    s.flags|=DockPerfStatus_Observed;
    assert(!std::strcmp(dp::delivery(s),"Module received"));
    s.flags|=DockPerfStatus_EventSent;
    assert(!std::strcmp(dp::delivery(s),"Event received"));
    s.flags|=DockPerfStatus_ModeRead;
    assert(!std::strcmp(dp::delivery(s),"Game queried mode"));
    s.flags|=DockPerfStatus_Disabled;
    assert(!dp::canRefresh(s));
    puts("Overlay status tests passed: focus loss does not mask target or safety states");
}
