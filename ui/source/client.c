#include "client.h"
#include <dockperf/ipc.h>
#include <dockperf/clock_client.h>
#include <string.h>

#define ResultFailed MAKERESULT(Module_Libnx, LibnxError_IoError)
#define ResultReadOnly MAKERESULT(Module_Libnx, LibnxError_NotInitialized)
#define ResultNoProfile MAKERESULT(Module_Libnx, LibnxError_NotFound)

void client_open(Client *c) {
    memset(c, 0, sizeof(*c));
    dp_defaults(&c->file);
    c->open_rc = dockperfConnect(&c->backend, &c->backend_version);
    c->protocol = DOCKPERF_PROTOCOL_VERSION;
    c->state = R_SUCCEEDED(c->open_rc)                                             ? ClientOnline
               : c->open_rc == MAKERESULT(Module_Libnx, LibnxError_IncompatSysVer) ? ClientMismatch
                                                                                   : ClientOffline;
    if (c->state == ClientOffline)
        (void)dp_load(DOCKPERF_CONFIG_PATH, &c->file);
}
void client_close(Client *c) {
    if (serviceIsActive(&c->backend))
        serviceClose(&c->backend);
}
bool client_writable(const Client *c) { return c->state != ClientMismatch; }
bool client_status(Client *c, DockPerfStatus *out) {
    memset(out, 0, sizeof(*out));
    if (c->state == ClientOffline)
        client_open(c);
    if (c->state != ClientOnline)
        return false;
    Result rc = serviceDispatchOut(&c->backend, DockPerfCommand_GetStatus, *out);
    if (R_SUCCEEDED(rc))
        return true;
    client_close(c);
    client_open(c);
    c->open_rc = rc;
    return false;
}
bool client_log_info(Client *c, DockPerfLogInfo *out) {
    memset(out, 0, sizeof(*out));
    return c->state == ClientOnline &&
           R_SUCCEEDED(serviceDispatchOut(&c->backend, DockPerfCommand_GetLogInfo, *out));
}
bool client_capture_status(Client *c,DockPerfCaptureStatus *out) {
    memset(out,0,sizeof(*out));
    return c->state==ClientOnline && c->backend_version>=18 &&
        R_SUCCEEDED(serviceDispatchOut(&c->backend,DockPerfCommand_GetCaptureStatus,*out));
}
Result client_capture(Client *c,uint32_t mode) {
    if (c->state!=ClientOnline || c->backend_version<18) return ResultReadOnly;
    DockPerfCaptureRequest r={.mode=mode};
    return serviceDispatchIn(&c->backend,DockPerfCommand_CaptureGame,r);
}
Result client_capture_cancel(Client *c) {
    if (c->state!=ClientOnline || c->backend_version<18) return ResultReadOnly;
    return serviceDispatchIn(&c->backend,DockPerfCommand_CancelCapture,(uint32_t){0});
}
void client_clock_range(Client *c, int clock, DockPerfClockRange *out) {
    static const u32 caps[] = {DP_CPU_CAP, DP_GPU_CAP, DP_MEM_CAP};
    memset(out, 0, sizeof(*out));
    if (clock < 0 || clock >= 3)
        return;
    u32 index = (u32)clock;
    if (c->state == ClientOnline &&
        R_SUCCEEDED(serviceDispatchInOut(&c->backend, DockPerfCommand_GetClockRange, index, *out)))
        return;
    out->cap_hz = caps[clock];
}
bool client_get_profile(Client *c, const DockPerfKey *key, DockPerfProfile *out) {
    memset(out, 0, sizeof(*out));
    if (c->state == ClientOnline)
        return R_SUCCEEDED(
            serviceDispatchInOut(&c->backend, DockPerfCommand_GetProfile, *key, *out));
    if (c->state != ClientOffline)
        return false;
    if (!key->kind) {
        *out = c->file.defaults;
        return true;
    }
    int i = dp_find(&c->file, key);
    if (i < 0)
        return false;
    *out = c->file.profiles[i];
    return true;
}
static Result save_offline(Client *c, const DpSettings *next) {
    if (!dp_save(DOCKPERF_CONFIG_PATH, next))
        return ResultFailed;
    c->file = *next;
    return 0;
}
bool client_clock_control(Client *c,DockPerfClockControl *out) {
    *out=(DockPerfClockControl){0};
    if(c->state==ClientOffline){*out=c->file.clock_control;return true;}
    return c->state==ClientOnline && c->backend_version>=21 &&
        R_SUCCEEDED(serviceDispatchOut(&c->backend,DockPerfCommand_GetClockControl,*out));
}
unsigned client_clock_rates(Client *c,unsigned clock,uint32_t out[65]) {
    out[0]=0;
    return c->state==ClientOnline && c->backend_version>=21?dockperfClockRates(&c->backend,clock,out):1;
}
Result client_save_clock_profile(Client *c,const DockPerfProfile *p,const DockPerfClockControl *control) {
    if(control->owner>1 || control->uncapped>1)return ResultReadOnly;
    if(c->state==ClientOnline && c->backend_version>=21){
        DockPerfClockProfile r={*p,*control};return serviceDispatchIn(&c->backend,DockPerfCommand_SaveClockProfile,r);
    }
    if(c->state!=ClientOffline)return ResultReadOnly;
    DpSettings next=c->file;if(!dp_set(&next,p))return ResultFailed;
    next.clock_control=*control;return save_offline(c,&next);
}
bool client_global(Client *c, DockPerfGlobal *g) {
    if (c->state == ClientOffline) {
        *g = c->file.global;
        return true;
    }
    return c->state == ClientOnline &&
           R_SUCCEEDED(serviceDispatchOut(&c->backend, DockPerfCommand_GetGlobal, *g));
}
Result client_set_global(Client *c, const DockPerfGlobal *g) {
    if (!dp_global_valid(g))
        return ResultFailed;
    if (c->state == ClientOnline)
        return serviceDispatchIn(&c->backend, DockPerfCommand_SetGlobal, *g);
    if (c->state != ClientOffline)
        return ResultReadOnly;
    DpSettings next = c->file;
    next.global = *g;
    return save_offline(c, &next);
}
unsigned client_battery_min(Client *c) {
    DockPerfGlobal g;
    return client_global(c, &g) ? g.battery_min_pct : 0;
}
Result client_save_defaults(Client *c, const DockPerfProfile *p, unsigned pct) {
    if (pct < 1 || pct > 100 || p->key.kind)
        return ResultFailed;
    if (c->state == ClientOnline) {
        DockPerfDefaults req = {.profile = *p, .battery_min_pct = pct};
        return serviceDispatchIn(&c->backend, DockPerfCommand_SaveDefaults, req);
    }
    if (c->state != ClientOffline)
        return ResultReadOnly;
    DpSettings next = c->file;
    if (!dp_set(&next, p))
        return ResultFailed;
    next.global.battery_min_pct = (uint8_t)pct;
    dp_activate_profile(&next, p);
    return save_offline(c, &next);
}
Result client_set_profile(Client *c, const DockPerfProfile *p) {
    if (c->state == ClientOnline)
        return serviceDispatchIn(&c->backend, DockPerfCommand_SetProfile, *p);
    if (c->state != ClientOffline)
        return ResultReadOnly;
    DpSettings next = c->file;
    if (!dp_set(&next, p))
        return ResultFailed;
    dp_activate_profile(&next, p);
    return save_offline(c, &next);
}
Result client_delete_profile(Client *c, const DockPerfKey *k) {
    if (c->state == ClientOnline)
        return serviceDispatchIn(&c->backend, DockPerfCommand_DeleteProfile, *k);
    if (c->state != ClientOffline)
        return ResultReadOnly;
    DpSettings next = c->file;
    if (!dp_delete(&next, k))
        return ResultNoProfile;
    return save_offline(c, &next);
}
