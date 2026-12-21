#include "core.h"
#include <limits.h>
#include <string.h>

static bool nonzero(const uint8_t *p) {
    static const uint8_t z[16];
    return memcmp(p, z, 16) != 0;
}
static bool focused(DockPerfFocus f) { return f.reason == FocusExact || f.reason == FocusBase; }
static void capture_registered(DpCore *c,uint64_t program) {
    if (c->capture.state != DockPerfCapture_Armed || !c->registered || !program ||
        c->registration.process_id == c->capture_ignore_pid ||
        (c->capture.program_id && c->capture.program_id != program)) return;
    c->capture.process_id=c->registration.process_id;
    c->capture.program_id=program;
    memcpy(c->capture.build_id,c->registration.build_id,16);
    c->capture.state=DockPerfCapture_Queued;
}
static void advance(DpCore *c) {
    if (!++c->command.seq) ++c->command.seq; // zero means no acknowledgement
    c->sync_flags = 0;
}
static void command(DpCore *c, uint8_t op, uint8_t perf, uint8_t notify) {
    if (c->command.report_op == op && c->command.report_perf == perf &&
        c->command.notify == notify && c->command.seq)
        return;
    advance(c);
    c->command.report_op = op;
    c->command.report_perf = perf;
    c->command.notify = notify;
}
void dp_withdraw(DpCore *c) {
    command(c, 255, 255, 0);
    c->latched = false;
}
void dp_core_init(DpCore *c) {
    memset(c, 0, sizeof(*c));
    dp_defaults(&c->settings);
    c->sample.temperature = INT32_MIN;
    c->sample.charge = UINT32_MAX;
    dp_withdraw(c);
    dp_decide(c);
    const uint32_t caps[] = {DP_CPU_CAP, DP_GPU_CAP, DP_MEM_CAP};
    for (unsigned i = 0; i < 3; i++)
        c->ranges[i].cap_hz = caps[i];
}
static const uint8_t *build_id(const DpCore *c) {
    if (c->registered && (c->settings.options.module_id || !nonzero(c->sample.build)))
        return c->registration.build_id;
    return c->sample.build;
}
static uint32_t hook_flags(const DpCore *c, const DockPerfProfile *p) {
    const DpOptions *o = &c->settings.options;
    // Matched v3 modules can install pass-through imports at launch and accept
    // a later UI selection. They do not spoof modes until commanded to do so.
    const bool sync = c->registered && c->registration.module_version == 4 && o->hook == 2;
    if (sync || (c->registration.module_version == 3 && c->settings.global.enabled))
        return DockPerfModuleFlag_Hook | DockPerfModuleFlag_Spoof | DockPerfModuleFlag_SpoofOp |
               DockPerfModuleFlag_SpoofPerf | DockPerfModuleFlag_Inject | DockPerfModuleFlag_Live |
               ((sync || o->poll) ? DockPerfModuleFlag_Poll : 0);
    if (!c->settings.global.enabled || (!p->mode && !o->force) || !o->hook)
        return 0;
    uint32_t f = DockPerfModuleFlag_Hook;
    if (o->hook == 2)
        f |= DockPerfModuleFlag_Spoof;
    if (o->op)
        f |= DockPerfModuleFlag_SpoofOp;
    if (o->perf)
        f |= DockPerfModuleFlag_SpoofPerf;
    if (o->inject && p->notify)
        f |= DockPerfModuleFlag_Inject;
    if (o->poll)
        f |= DockPerfModuleFlag_Poll;
    if (o->module_id)
        f |= DockPerfModuleFlag_SendBuildId;
    if (c->registration.module_version == 2 && o->hook == 2)
        f |= DockPerfModuleFlag_Live;
    return f;
}
void dp_decide(DpCore *c) {
    const DpSample *s = &c->sample;
    const DockPerfGlobal *g = &c->settings.global;
    const DpOptions *o = &c->settings.options;
    uint64_t program = s->program ? s->program : c->hen_program;
    const uint8_t *id = build_id(c);
    uint8_t source;
    DockPerfProfile p = dp_resolve(&c->settings, program, id, &source);
    if (s->temperature != INT32_MIN)
        c->hot = s->temperature >= (int32_t)(c->hot ? g->soc_resume_c : g->soc_limit_c) * 1000;
    bool battery = s->unplugged && s->charge <= 100 && s->charge >= g->battery_min_pct &&
                   s->temperature >= 0 && s->temperature < (int32_t)g->soc_limit_c * 1000;
    uint8_t op = 255, perf = 255;
    if (!g->enabled || !p.mode)
        c->latched = false;
    if (g->enabled && o->hook == 2) {
        if (o->force) {
            op = o->force == 1 ? 1 : 0;
            perf = op;
        } else if (p.mode == DockPerfMode_Handheld) {
            op = 0;
            perf = 0;
            c->latched = false;
        } else if (p.mode == DockPerfMode_Docked || p.mode == DockPerfMode_HandheldPlus) {
            if (!s->mode_known || s->docked || c->hot || !(s->plugged || (p.battery && battery)))
                c->latched = false;
            else if (focused(s->focus) ||
                     (c->registered && s->pid == c->registration.process_id))
                c->latched = true;
            if (p.mode == DockPerfMode_HandheldPlus && !s->docked) {
                op = 0;
                perf = c->latched ? 1 : 0;
            } else if (c->latched) {
                op = 1;
                perf = 1;
            }
        }
        if (!o->op)
            op = 255;
        if (!o->perf)
            perf = 255;
    }
    // A running v4 module also needs a notification when returning to system mode.
    bool sync = c->registered && c->registration.module_version == 4;
    command(c, op, perf, (g->enabled || sync) && p.notify && o->inject && hook_flags(c, &p));
    uint32_t flags = c->settings.clock_control.owner ? 0 : DockPerfStatus_ExternalClocks;
    if (!g->enabled)
        flags |= DockPerfStatus_Disabled;
    if (s->pid) {
        flags |= DockPerfStatus_Running;
        if (focused(s->focus))
            flags |= DockPerfStatus_Focus;
    }
    if (s->plugged)
        flags |= DockPerfStatus_Plugged;
    if (s->docked)
        flags |= DockPerfStatus_RealDocked;
    if (!s->mode_known)
        flags |= DockPerfStatus_ApmUnknown;
    if (!s->power_known)
        flags |= DockPerfStatus_PowerUnknown;
    if (s->unplugged)
        flags |= DockPerfStatus_Unplugged;
    if (battery)
        flags |= DockPerfStatus_BatteryReady;
    if (p.battery)
        flags |= DockPerfStatus_BatteryAllowed;
    if (s->unplugged && s->charge == UINT32_MAX)
        flags |= DockPerfStatus_ChargeUnknown;
    if (s->unplugged && s->charge < g->battery_min_pct)
        flags |= DockPerfStatus_LowBattery;
    if (c->hot)
        flags |= DockPerfStatus_Hot;
    if (c->registered) {
        flags |= DockPerfStatus_Module | c->initial_flags | c->sync_flags;
        if (sync) flags |= DockPerfStatus_Sync;
        if (c->command.seq == c->initial_seq)
            flags |= DockPerfStatus_InitialCommand;
        if (c->command.notify)
            flags |= DockPerfStatus_NotifyNow;
        if (c->module_report.kind == DockPerfReport_Hooks && !c->module_report.done_mask) {
            flags |= DockPerfStatus_Failed;
            flags &= ~DockPerfStatus_Live;
        }
    }
    c->status = (DockPerfStatus){.program_id = s->pid ? program : 0,
                                 .cpu_hz = s->hz[0],
                                 .gpu_hz = s->hz[1],
                                 .mem_hz = s->hz[2],
                                 .soc_mc = s->temperature,
                                 .flags = flags,
                                 .report_op = op,
                                 .report_perf = perf,
                                 .mode = p.mode,
                                 .source = source};
    if (s->pid && nonzero(id))
        memcpy(c->status.build_id, id, 16);
}
void dp_sample(DpCore *c, const DpSample *sample) {
    DpSample resolved = *sample;
    if (!sample->identity_valid && !sample->pid) {
        // A failed query is not an exit. Preserve identity and the mailbox
        // registration until PM confirms an exit or a different application.
        resolved.pid = c->sample.pid;
        resolved.program = c->sample.program;
        memcpy(resolved.build, c->sample.build, sizeof(resolved.build));
        if (!resolved.pid && c->registered && c->hen_program) {
            resolved.pid = c->registration.process_id;
            resolved.program = c->hen_program;
            memcpy(resolved.build, c->registration.build_id, sizeof(resolved.build));
        }
    }
    sample = &resolved;
    if (c->registered && (sample->identity_valid || sample->pid) &&
        sample->pid != c->registration.process_id) {
        // A PM snapshot started before ModuleRegister can finish afterwards.
        // Give the new self-registration time to appear in the next PID probe.
        bool pending = sample->time_ms <= c->registered_at ||
                       sample->time_ms - c->registered_at < 5000;
        if (!pending) {
            c->registered = false;
            c->initial_flags = 0;
            c->module_report = (DockPerfModuleReport){0};
        } else {
            resolved.pid = c->registration.process_id;
            resolved.program = c->hen_program;
            memcpy(resolved.build, c->registration.build_id, sizeof(resolved.build));
        }
    }
    if (sample->pid != c->sample.pid)
        c->latched = false;
    c->sample = *sample;
    dp_decide(c);
    if (c->registered && sample->pid==c->registration.process_id)
        capture_registered(c,sample->program);
}
static DpError reply(void *out, size_t *size, const void *data, size_t bytes) {
    if (bytes > 64)
        return DpBadInput;
    memcpy(out, data, bytes);
    *size = bytes;
    return DpOk;
}
#define READ(type, name)                                                                           \
    type name;                                                                                     \
    if (length < sizeof(name))                                                                     \
        return DpBadInput;                                                                         \
    memcpy(&name, input, sizeof(name))
DpError dp_dispatch(DpCore *c, uint32_t cmd, const void *input, size_t length, void *out,
                    size_t *size) {
    *size = 0;
    switch (cmd) {
    case DockPerfCommand_GetVersion: {
        uint32_t v[] = {1, DP_VERSION};
        return reply(out, size, v, sizeof(v));
    }
    case DockPerfCommand_GetStatus:
        return reply(out, size, &c->status, sizeof(c->status));
    case DockPerfCommand_GetClockControl:
        return reply(out,size,&c->settings.clock_control,sizeof(c->settings.clock_control));
    case DockPerfCommand_GetClockStatus:
        return reply(out,size,&c->clock_status,sizeof(c->clock_status));
    case DockPerfCommand_SaveClockProfile: {
        READ(DockPerfClockProfile,r);
        if (r.control.owner>1 || r.control.uncapped>1 || !dp_set(&c->settings,&r.profile)) return DpBadInput;
        c->settings.clock_control=r.control;
        c->clock_epoch++; c->dirty=true; dp_decide(c); return DpOk;
    }
    case DockPerfCommand_GetClockTable: {
        READ(DockPerfClockTableRequest,r);
        if (r.clock>=3 || r.offset>c->clock_tables[r.clock].count) return DpBadInput;
        DockPerfClockTableReply p={.total=c->clock_tables[r.clock].count};
        p.count=p.total-r.offset; if(p.count>14)p.count=14;
        memcpy(p.hz,c->clock_tables[r.clock].hz+r.offset,p.count*sizeof(uint32_t));
        return reply(out,size,&p,sizeof(p));
    }
    case DockPerfCommand_GetCaptureStatus:
        return reply(out, size, &c->capture, sizeof(c->capture));
    case DockPerfCommand_CaptureGame: {
        READ(DockPerfCaptureRequest, r);
        if (r.mode > 1 || r.reserved ||
            (c->capture.state >= DockPerfCapture_Armed && c->capture.state <= DockPerfCapture_Dumping))
            return DpBadInput;
        if (!r.mode && (!c->registered || !c->status.program_id ||
            (r.program_id && r.program_id != c->status.program_id)))
            return DpNotFound;
        uint32_t job = c->capture.job + 1;
        if (!job) job = 1;
        c->capture = (DockPerfCaptureStatus){.job=job, .mode=r.mode,
            .program_id=r.program_id, .state=r.mode?DockPerfCapture_Armed:DockPerfCapture_Queued};
        c->capture_ignore_pid = c->registered ? c->registration.process_id : 0;
        if (!r.mode) {
            c->capture.program_id = c->status.program_id;
            c->capture.process_id = c->registration.process_id;
            memcpy(c->capture.build_id,c->registration.build_id,16);
        }
        return DpOk;
    }
    case DockPerfCommand_CancelCapture:
        if (c->capture.state >= DockPerfCapture_Armed && c->capture.state <= DockPerfCapture_Dumping)
            c->capture.state = DockPerfCapture_Cancelled;
        return DpOk;
    case DockPerfCommand_GetFocusStatus: {
        DockPerfFocusStatus f = {c->status, c->sample.focus};
        return reply(out, size, &f, sizeof(f));
    }
    case DockPerfCommand_GetGlobal:
        return reply(out, size, &c->settings.global, sizeof(c->settings.global));
    case DockPerfCommand_GetProfile: {
        READ(DockPerfKey, k);
        int i = dp_find(&c->settings, &k);
        if (k.kind && i < 0)
            return DpNotFound;
        const DockPerfProfile *p = k.kind ? &c->settings.profiles[i] : &c->settings.defaults;
        return reply(out, size, p, sizeof(*p));
    }
    case DockPerfCommand_GetProfileAt: {
        READ(uint32_t, i);
        if (i >= c->settings.count)
            return DpNotFound;
        return reply(out, size, &c->settings.profiles[i].key, sizeof(DockPerfKey));
    }
    case DockPerfCommand_SetProfile: {
        READ(DockPerfProfile, p);
        if (!dp_set(&c->settings, &p))
            return DpBadInput;
        c->clock_epoch++;
        dp_activate_profile(&c->settings, &p);
        break;
    }
    case DockPerfCommand_DeleteProfile: {
        READ(DockPerfKey, k);
        if (!dp_delete(&c->settings, &k))
            return DpNotFound;
        c->clock_epoch++;
        break;
    }
    case DockPerfCommand_SetGlobal: {
        READ(DockPerfGlobal, g);
        if (!dp_global_valid(&g))
            return DpBadInput;
        c->settings.global = g;
        break;
    }
    case DockPerfCommand_SaveDefaults: {
        READ(DockPerfDefaults, r);
        if (r.profile.key.kind || r.battery_min_pct < 1 || r.battery_min_pct > 100 ||
            !dp_set(&c->settings, &r.profile))
            return DpBadInput;
        c->settings.global.battery_min_pct = (uint8_t)r.battery_min_pct;
        c->clock_epoch++;
        dp_activate_profile(&c->settings, &r.profile);
        break;
    }
    case DockPerfCommand_GetClockRange: {
        READ(uint32_t, i);
        if (i > 2)
            return DpBadInput;
        return reply(out, size, &c->ranges[i], sizeof(c->ranges[i]));
    }
    case DockPerfCommand_GetLogInfo: {
        DockPerfLogInfo l = c->log;
        l.enabled = c->settings.global.log;
        return reply(out, size, &l, sizeof(l));
    }
    case DockPerfCommand_RefreshMode: {
        READ(DockPerfKey, k);
        bool matches = (k.kind == DockPerfKey_Build && nonzero(k.key) &&
                        !memcmp(k.key, c->status.build_id, 16)) ||
                       (k.kind == DockPerfKey_Program && c->status.program_id &&
                        !memcmp(k.key, &c->status.program_id, 8));
        if (!matches || !c->registered || c->sample.pid != c->registration.process_id ||
            !c->command.notify || !(c->status.flags & DockPerfStatus_Live) ||
            !c->settings.global.enabled)
            return DpBadInput;
        advance(c);
        dp_decide(c);
        return DpOk;
    }
    case DockPerfCommand_ModuleRegister: {
        READ(DockPerfModuleRegistration, r);
        if (r.protocol != 1 || !r.process_id || !r.module_version || r.module_version > 4 ||
            r.mailbox_address < 0x1000 || (r.mailbox_address & 7) ||
            r.mailbox_address > UINT64_MAX - sizeof(DockPerfMailbox))
            return DpBadInput;
        c->registration = r;
        c->sync_flags = 0;
        c->module_report = (DockPerfModuleReport){0};
        c->registered = true;
        c->registered_at = c->sample.time_ms;
        capture_registered(c,c->hen_program);
        c->initial_flags = 0;
        dp_decide(c);
        uint8_t source;
        DockPerfProfile p =
            dp_resolve(&c->settings, c->sample.program ? c->sample.program : c->hen_program,
                       build_id(c), &source);
        uint32_t f = hook_flags(c, &p);
        uint8_t mode = c->settings.global.enabled ? p.mode : 0;
        if (!mode && c->settings.global.enabled && c->settings.options.force)
            mode = c->settings.options.force == 1 ? 1 : 2;
        DockPerfModuleReply rpl = {.protocol = 1,
                                   .flags = f,
                                   .hook_method = c->settings.options.method,
                                   .mode = mode,
                                   .report_op = c->command.report_op,
                                   .report_perf = c->command.report_perf,
                                   .notify = c->command.notify,
                                   .seq = c->command.seq};
        c->initial_seq = rpl.seq;
        if (f & DockPerfModuleFlag_Live)
            c->initial_flags |= DockPerfStatus_Live;
        if (!mode)
            c->initial_flags |= DockPerfStatus_StartSystem;
        if (rpl.report_op == 1)
            c->initial_flags |= DockPerfStatus_StartDocked;
        if (rpl.report_op == 0)
            c->initial_flags |= DockPerfStatus_StartHandheld;
        if (rpl.notify)
            c->initial_flags |= DockPerfStatus_StartNotify;
        if (!(f & DockPerfModuleFlag_Spoof))
            c->initial_flags |= DockPerfStatus_NoOverride;
        dp_decide(c);
        return reply(out, size, &rpl, sizeof(rpl));
    }
    case DockPerfCommand_ModuleReport: {
        // Old installed modules send only the original prefix. Never inherit
        // extension bytes from a previous game's report.
        DockPerfModuleReport r = {0};
        if (length < 40)
            return DpBadInput;
        // CMIF may append alignment padding after the legacy payload.
        memcpy(&r, input, length >= sizeof(r) ? sizeof(r) : 40);
        if (!c->registered || r.process_id != c->registration.process_id)
            return DpNotFound;
        c->module_report = r;
        dp_decide(c);
        return DpOk;
    }
    case DockPerfCommand_ModuleSync: {
        READ(DockPerfModuleSync, ack);
        if (!c->registered || c->registration.module_version != 4 ||
            ack.process_id != c->registration.process_id)
            return DpNotFound;
        if (ack.received_seq == c->command.seq) {
            c->sync_flags |= DockPerfStatus_Observed;
            if (ack.read_seq == ack.received_seq) c->sync_flags |= DockPerfStatus_ModeRead;
            if (ack.event_seq == ack.received_seq) c->sync_flags |= DockPerfStatus_EventSent;
            c->status.flags |= c->sync_flags;
        }
        return reply(out, size, &c->command, sizeof(c->command));
    }
    case DockPerfCommand_ModulePoll: {
        READ(uint64_t, pid);
        if (!c->registered || pid != c->registration.process_id)
            return DpNotFound;
        return reply(out, size, &c->command, sizeof(c->command));
    }
    default:
        return DpBadInput;
    }
    c->dirty = true;
    dp_decide(c);
    return DpOk;
}
