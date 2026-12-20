#include "device.h"
#include "identity.h"
#include <limits.h>
#include <string.h>

static DockPerfFocus focus_read(DpDevice *d, uint64_t program) {
    if (!program) {
        d->focus_valid = false;
        return (DockPerfFocus){.reason = FocusNoApp};
    }
    if (!d->pdm)
        return (DockPerfFocus){.reason = FocusServiceError};
    s32 count = 0, first = 0, last = 0;
    Result rc = pdmqryGetAvailablePlayEventRange(&count, &first, &last);
    if (R_FAILED(rc)) {
        d->focus_valid = false;
        return (DockPerfFocus){.reason = FocusServiceError, .result = rc};
    }
    if (d->focus_valid && d->focus_program == program && d->focus_first == first &&
        d->focus_last == last && d->focus_count == count)
        return d->focus;
    d->focus_valid = false;
    DockPerfFocus result = {.reason = count > 0 ? FocusNoApp : FocusNoEvents};
    if (count < 0 || first < 0 || last < first)
        return result;
    const s32 reported_last = last;
    for (unsigned page = 0; page < 16 && count > 0 && last >= first; page++) {
        PdmPlayEvent events[16];
        s32 from = last - first >= 15 ? last - 15 : first;
        s32 wanted = last - from + 1, got = 0;
        rc = pdmqryQueryPlayEvent(from, events, wanted, &got);
        if (R_FAILED(rc) || got < 0 || got > wanted)
            return (DockPerfFocus){.reason = FocusServiceError, .result = rc};
        if (page == 0 && reported_last - first == count && got == wanted - 1 && got > 0)
            last--;
        else if (got != wanted)
            return (DockPerfFocus){.reason = FocusShortRead};
        for (s32 i = got - 1; i >= 0; i--) {
            const PdmPlayEvent *e = &events[i];
            if (e->play_event_type == PdmPlayEventType_PowerStateChange) {
                u8 state = e->event_data.power_state_change.value;
                if (state == 2 || state == 3) {
                    result.reason = FocusPower;
                    goto done;
                }
            }
            if (e->play_event_type != PdmPlayEventType_Applet)
                continue;
            if (e->event_data.applet.applet_id == AppletId_OverlayApplet)
                continue;
            u64 id = ((u64)e->event_data.applet.program_id[0] << 32) |
                     e->event_data.applet.program_id[1];
            bool app = e->event_data.applet.applet_id == AppletId_application;
            u64 base = program & ~UINT64_C(0xfff);
            bool related =
                id == program || id == base ||
                id == ((base & UINT64_C(0x00ffffffffffffff)) | UINT64_C(0x0100000000000000));
            u8 type = e->event_data.applet.event_type;
            if (type == PdmAppletEventType_InFocus) {
                result.reason =
                    app ? (related ? (id == program ? FocusExact : FocusBase) : FocusOtherApp)
                        : FocusApplet;
            } else if (app && related) {
                switch (type) {
                case PdmAppletEventType_Launch:
                    result.reason = FocusLaunch;
                    break;
                case PdmAppletEventType_OutOfFocus:
                case PdmAppletEventType_OutOfFocus4:
                    result.reason = FocusLost;
                    break;
                case PdmAppletEventType_Exit:
                case PdmAppletEventType_Exit5:
                case PdmAppletEventType_Exit6:
                    result.reason = FocusExit;
                    break;
                default:
                    continue;
                }
            } else if (app && type == PdmAppletEventType_Launch)
                result.reason = FocusOtherApp;
            else
                continue;
            result.event_program = id;
            goto done;
        }
        last = from - 1;
    }
done:
    d->focus = result;
    d->focus_program = program;
    d->focus_first = first;
    d->focus_last = reported_last;
    d->focus_count = count;
    d->focus_valid = true;
    return result;
}
void dp_device_close(DpDevice *d) {
    for (unsigned i = 0; i < 3; i++)
        if (d->clock[i])
            clkrstCloseSession(&d->clock_session[i]);
    if (d->clocks)
        clkrstExit();
    if (d->sensor)
        tsSessionClose(&d->ts);
    if (d->thermal)
        tsExit();
    if (d->power)
        psmExit();
    if (d->apm)
        apmExit();
    if (d->pdm)
        pdmqryExit();
    if (d->loader)
        ldrDmntExit();
    if (d->pm)
        pmdmntExit();
    memset(d, 0, sizeof(*d));
}
static void connect(DpDevice *d, uint64_t now) {
    if (now < d->retry)
        return;
    d->retry = now + 10000;
    if (!d->pm)
        d->pm = R_SUCCEEDED(pmdmntInitialize());
    if (!d->loader)
        d->loader = R_SUCCEEDED(ldrDmntInitialize());
    if (!d->power)
        d->power = R_SUCCEEDED(psmInitialize());
    if (!d->apm)
        d->apm = R_SUCCEEDED(apmInitialize());
    if (!d->pdm)
        d->pdm = R_SUCCEEDED(pdmqryInitialize());
    if (!d->thermal)
        d->thermal = R_SUCCEEDED(tsInitialize());
    if (d->thermal && !d->sensor)
        d->sensor = R_SUCCEEDED(tsOpenSession(&d->ts, TsDeviceCode_LocationExternal));
    if (!d->clocks)
        d->clocks = R_SUCCEEDED(clkrstInitialize());
    const PcvModuleId modules[] = {PcvModuleId_CpuBus, PcvModuleId_GPU, PcvModuleId_EMC};
    const uint32_t caps[] = {DP_CPU_CAP, DP_GPU_CAP, DP_MEM_CAP};
    for (unsigned i = 0; i < 3; i++) {
        d->ranges[i].cap_hz = caps[i];
        if (d->clocks && !d->clock[i])
            d->clock[i] = R_SUCCEEDED(clkrstOpenSession(&d->clock_session[i], modules[i], 3));
        if (d->clock[i] && !d->range_ready[i]) {
            u32 rates[64];
            s32 n = 0;
            PcvClockRatesListType type;
            Result rc = clkrstGetPossibleClockRates(&d->clock_session[i], rates, 64, &type, &n);
            if (R_SUCCEEDED(rc) && n > 0 && n <= 64) {
                u32 lo = rates[0], hi = rates[0];
                for (s32 j = 1; j < n; j++) {
                    if (rates[j] < lo)
                        lo = rates[j];
                    if (rates[j] > hi)
                        hi = rates[j];
                }
                d->ranges[i] = (DockPerfClockRange){
                    .list_type = type, .min_hz = lo, .max_hz = hi, .cap_hz = caps[i]};
                d->range_ready[i] = true;
            }
        }
    }
}
DpSample dp_device_sample(DpDevice *d, uint64_t now, uint64_t registered_pid) {
    connect(d, now);
    DpSample s = {.time_ms = now, .temperature = INT32_MIN, .charge = UINT32_MAX};
    Result identity_rc = d->pm ? pmdmntGetApplicationProcessId(&s.pid) :
        MAKERESULT(Module_Libnx, LibnxError_NotInitialized);
    s.identity_valid = R_SUCCEEDED(identity_rc) || identity_rc == 0x20f;
    if (R_FAILED(identity_rc)) s.pid = 0;
    if (s.pid && R_FAILED(pmdmntGetProgramId(&s.program, s.pid))) {
        s.pid = 0;
        s.identity_valid = false;
    }
    // PM's foreground application slot can be empty while an overlay/applet
    // is active. Query the known process directly before treating that as exit.
    if (!s.pid && d->pm && d->pid) {
        u64 program = 0;
        if (R_SUCCEEDED(pmdmntGetProgramId(&program, d->pid)) && program) {
            s.pid = d->pid;
            s.program = program;
            s.identity_valid = true;
        }
    }
    if (d->pm && registered_pid) {
        u64 program = 0;
        bool verified = R_SUCCEEDED(pmdmntGetProgramId(&program, registered_pid));
        dp_prefer_registered(&s, registered_pid, program, verified);
    }
    if (s.identity_valid && s.pid != d->pid) {
        d->pid = s.pid;
        memset(d->build, 0, 16);
        d->identify_retry = 0;
        d->focus_valid = false;
    }
    static const uint8_t zero[16];
    if (s.pid && d->loader && !memcmp(d->build, zero, 16) && now >= d->identify_retry) {
        LoaderModuleInfo modules[32];
        s32 count = 0;
        d->identify_retry = now + 5000;
        if (R_SUCCEEDED(ldrDmntGetProcessModuleInfo(s.pid, modules, 32, &count)) && count > 0 &&
            count <= 32)
            memcpy(d->build, modules[count > 1 ? 1 : 0].build_id, 16);
    }
    if (s.pid == d->pid) memcpy(s.build, d->build, 16);
    s.focus = focus_read(d, s.program);
    if (d->power) {
        PsmChargerType charger;
        if (R_SUCCEEDED(psmGetChargerType(&charger))) {
            s.unplugged = charger == PsmChargerType_Unconnected;
            if (s.unplugged) {
                s.power_known = true;
                u32 pct;
                if (R_SUCCEEDED(psmGetBatteryChargePercentage(&pct)) && pct <= 100)
                    s.charge = pct;
            } else {
                bool enough = false;
                if (R_SUCCEEDED(psmIsEnoughPowerSupplied(&enough))) {
                    s.power_known = true;
                    s.plugged = charger == PsmChargerType_EnoughPower && enough;
                }
            }
        }
    }
    if (d->apm) {
        ApmPerformanceMode mode;
        if (R_SUCCEEDED(apmGetPerformanceMode(&mode))) {
            s.mode_known = mode == ApmPerformanceMode_Normal || mode == ApmPerformanceMode_Boost;
            s.docked = mode == ApmPerformanceMode_Boost;
        }
    }
    if (d->sensor) {
        float degrees;
        if (R_SUCCEEDED(tsSessionGetTemperature(&d->ts, &degrees)) && degrees >= 0 && degrees < 150)
            s.temperature = (int32_t)(degrees * 1000);
    }
    for (unsigned i = 0; i < 3; i++)
        if (d->clock[i] && R_FAILED(clkrstGetClockRate(&d->clock_session[i], &s.hz[i])))
            s.hz[i] = 0;
    // PM/display/input users in other plugins need these limited sessions too.
    // Preserve cached metadata, but release every telemetry session before sleep.
    if (d->sensor) tsSessionClose(&d->ts);
    if (d->thermal) tsExit();
    for (unsigned i = 0; i < 3; i++) {
        if (d->clock[i]) clkrstCloseSession(&d->clock_session[i]);
        d->clock[i] = false;
    }
    if (d->clocks) clkrstExit();
    if (d->power) psmExit();
    if (d->apm) apmExit();
    if (d->pdm) pdmqryExit();
    if (d->loader) ldrDmntExit();
    if (d->pm) pmdmntExit();
    d->pm = d->loader = d->power = d->apm = d->thermal = d->sensor = d->clocks = d->pdm = false;
    d->retry = 0;
    return s;
}
void dp_transport_close(DpTransport *t) {
    if (t->process)
        svcCloseHandle(t->process);
    if (t->open)
        serviceClose(&t->ro);
    memset(t, 0, sizeof(*t));
}
bool dp_transport_send(DpTransport *t, const DockPerfModuleRegistration *r,
                       const DockPerfMailboxCommand *cmd, DockPerfMailbox *box, uint64_t now,
                       bool poll) {
    if (t->pid != r->process_id || t->address != r->mailbox_address) {
        dp_transport_close(t);
        t->pid = r->process_id;
        t->address = r->mailbox_address;
    }
    if (now < t->retry)
        return false;
    if (!t->open) {
        if (R_FAILED(kaihenOpenProcessMemoryService(&t->ro))) {
            t->retry = now + 10000;
            return false;
        }
        t->open = true;
    }
    if (!t->process && R_FAILED(kaihenGetApplicationProcess(&t->ro, t->pid, &t->process))) {
        t->process = 0;
        t->retry = now + 1000;
        return false;
    }
    Result rc = kaihenReadApplicationMemory(&t->ro, t->process, t->address, box, sizeof(*box));
    if (R_FAILED(rc)) {
        t->retry = now + 1000;
        return false;
    }
    if (box->magic != DOCKPERF_MAILBOX_MAGIC || box->version != 1 || box->size != sizeof(*box))
        return false;
    if (!poll && (!t->written || t->written_seq != cmd->seq)) {
        rc = kaihenWriteApplicationMemory(
            &t->ro, t->process, t->address + DOCKPERF_MAILBOX_COMMAND_OFFSET, cmd, sizeof(*cmd));
        if (R_FAILED(rc)) {
            t->retry = now + 1000;
            return false;
        }
        t->written = true;
        t->written_seq = cmd->seq;
    }
    return true;
}
