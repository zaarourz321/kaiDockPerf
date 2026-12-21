#pragma once
#include <dockperf/protocol.h>
#include <cstring>
#include <cstdio>
#include <string>
extern "C" {
#include "rates.h"
}

namespace dp {
inline const char *sessionHint(const DockPerfStatus& s){
    const auto f=s.flags;
    if(!(f&DockPerfStatus_Module))return "Module absent";
    if(s.mode==DockPerfMode_System)return "System profile";
    if((f&DockPerfStatus_StartSystem)&&!(f&DockPerfStatus_Live))return "Relaunch game";
    if(f&DockPerfStatus_NoOverride)return "Override off";
    if(!(f&DockPerfStatus_Live)&&!(f&DockPerfStatus_InitialCommand)&&!(f&DockPerfStatus_StartNotify))return "Notify off at start";
    if(!(f&DockPerfStatus_Observed))return "No telemetry";
    if(!(f&DockPerfStatus_ModeRead))return "No mode query";
    return "Query seen";
}
inline const char *clockCheck(unsigned f){
    if(f&DockPerfStatus_ExternalClocks)return "External";
    if(f&DockPerfStatus_NoTargets)return "System rates";
    if(f&DockPerfStatus_RatesUnknown)return "Unknown";
    return f&DockPerfStatus_RatesBelow?"Below target":"At or above";
}
inline const char *focusLabel(unsigned reason){
    switch(reason){
        case FocusExact:return "In focus";
        case FocusBase:return "Base ID match";
        case FocusOtherApp:return "Other game";
        case FocusApplet:return "HOME / applet";
        case FocusLost:return "Focus lost";
        case FocusLaunch:return "Launch only";
        case FocusExit:return "Game exited";
        case FocusPower:return "Sleep / wake";
        case FocusServiceError:return "PDM error";
        case FocusNoEvents:return "No play events";
        case FocusNoApp:return "No focus event";
        case FocusShortRead:return "Partial log";
        default:return "Unknown";
    }
}
inline const char *holdReason(const DockPerfStatus& s){
    const unsigned f=s.flags;
    if(f&DockPerfStatus_Hot)return "Thermal pause";
    if(f&DockPerfStatus_Failed)return "Game hooks unavailable";
    if(f&DockPerfStatus_Disabled)return "Backend disabled";
    if(f&DockPerfStatus_RealDocked)return "In physical dock";
    if(s.mode==DockPerfMode_System)return "System mode";
    if(s.mode==DockPerfMode_Handheld)return "Handheld";
    if(f&DockPerfStatus_PowerUnknown)return "Power unreadable";
    if(f&DockPerfStatus_Unplugged){
        if(!(f&DockPerfStatus_BatteryAllowed))return "Battery dock off";
        if(f&DockPerfStatus_LowBattery)return "Below 25%";
        if(f&DockPerfStatus_ChargeUnknown)return "Charge unknown";
        if(!(f&DockPerfStatus_BatteryReady))return "Check SoC temp";
    }else if(!(f&DockPerfStatus_Plugged))return "Weak charger";
    if(f&DockPerfStatus_ApmUnknown)return "APM unknown";
    // Focus belongs to the overlay while it is open. The registered game can
    // still receive local mode commands; show its reported target instead.
    if(!(f&DockPerfStatus_Module))return "No module";
    if((f&DockPerfStatus_StartSystem)&&!(f&DockPerfStatus_Live))return "Relaunch game";
    if(f&DockPerfStatus_NoOverride)return "Override off";
    if(s.mode==DockPerfMode_HandheldPlus)
        return s.report_op==DOCKPERF_OP_HANDHELD && s.report_perf==DOCKPERF_PERF_BOOST?"Handheld+":"Boost inactive";
    return s.report_op==DOCKPERF_OP_CONSOLE?"Docked target":"Pass-through";
}
inline bool canRefresh(const DockPerfStatus& s) {
    const uint32_t need=DockPerfStatus_Module|DockPerfStatus_Live|DockPerfStatus_NotifyNow;
    return s.program_id && (s.flags & need)==need &&
        !(s.flags & (DockPerfStatus_Disabled|DockPerfStatus_Failed|DockPerfStatus_NoOverride));
}
inline const char *delivery(const DockPerfStatus& s) {
    if (!(s.flags & DockPerfStatus_Module)) return "Waiting for module";
    if (!(s.flags & DockPerfStatus_Sync)) return "Update module";
    if (!(s.flags & DockPerfStatus_Live)) return "Unavailable";
    if (!(s.flags & DockPerfStatus_Observed)) return "Waiting for sync";
    if (s.flags & DockPerfStatus_ModeRead) return "Game queried mode";
    if (s.flags & DockPerfStatus_EventSent) return "Event received";
    return "Module received";
}
inline bool identified(const DockPerfStatus& s) {
    const uint8_t empty[DOCKPERF_BUILD_ID_SIZE]{};
    return (s.flags & DockPerfStatus_Running) && s.program_id &&
        std::memcmp(s.build_id,empty,sizeof empty)!=0;
}
inline bool sameTarget(const DockPerfStatus& a,const DockPerfStatus& b) {
    return identified(a) && identified(b) && a.program_id==b.program_id &&
           !std::memcmp(a.build_id,b.build_id,sizeof a.build_id);
}
inline DockPerfKey key(const DockPerfStatus& s,bool build){
    DockPerfKey k{};
    k.kind=build?DockPerfKey_Build:DockPerfKey_Program;
    if(build)std::memcpy(k.key,s.build_id,sizeof k.key);
    else std::memcpy(k.key,&s.program_id,sizeof s.program_id);
    return k;
}
inline uint32_t get(const DockPerfProfile& p,int i){
    switch(i){
        case 0:return p.mode;
        case 1:return p.notify;
        case 2:return p.cpu_hz;
        case 3:return p.gpu_hz;
        case 5:return p.battery;
        default:return p.mem_hz;
    }
}
inline void put(DockPerfProfile& p,int i,uint32_t n){
    switch(i){
        case 0:p.mode=n;break;
        case 1:p.notify=n;break;
        case 2:p.cpu_hz=n;break;
        case 3:p.gpu_hz=n;break;
        case 4:p.mem_hz=n;break;
        case 5:p.battery=n;break;
    }
}
inline bool equal(const DockPerfProfile& a,const DockPerfProfile& b){
    if(a.set_mask!=b.set_mask || std::memcmp(&a.key,&b.key,sizeof a.key))return false;
    for(int i=0;i<6;i++)if((a.set_mask&(1u<<i))&&get(a,i)!=get(b,i))return false;
    return true;
}
inline const char *mode(uint32_t m){
    return m==DockPerfMode_HandheldPlus?"Handheld+":m==DockPerfMode_Docked?"Docked":m==DockPerfMode_Handheld?"Handheld":"System";
}
struct Editor {
    DockPerfProfile base{},program{},saved{},draft{};
    DockPerfClockRange range[3]{};
    bool dirty()const{return !equal(saved,draft);}
    uint32_t value(int i)const{
        unsigned bit=1u<<i;
        return get((draft.set_mask&bit)?draft:(program.set_mask&bit)?program:base,i);
    }
    std::string display(int i)const{
        const char* label=i==0?mode(value(i)):(value(i)?"On":"Off");
        return draft.key.kind && !(draft.set_mask&(1u<<i)) ? std::string("Auto / ")+label : label;
    }
    // A cycles from inherited to explicit values and back to inherited.
    void cycle(int i){
        uint32_t values[RATES_MAX]={0,1,2,3};
        unsigned n=i==0?4:(i==1||i==5)?2:rates_offered(i-2,&range[i-2],values);
        unsigned pos=0,bit=1u<<i;
        if(draft.set_mask&bit){
            while(pos<n && values[pos]!=get(draft,i))++pos;
            if(++pos>=n){draft.set_mask&=~bit;put(draft,i,0);return;}
        }
        draft.set_mask|=bit;
        put(draft,i,values[pos]);
    }
};
}
