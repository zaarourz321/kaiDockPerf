#include "../overlay/source/profile.hpp"
#include <cassert>
#include <cstring>
int main(){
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
    puts("Overlay status tests passed: focus loss does not mask target or safety states");
}
