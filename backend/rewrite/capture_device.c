// SPDX-License-Identifier: GPL-2.0-only
#include "capture.h"
#include <kaihen.h>
#include <switch.h>
typedef struct { Service ro; Handle process; DpCapture *capture; } CaptureSession;
static uint32_t query_region(void *context,uint64_t address,DpCaptureRegion *out) {
    CaptureSession *s=context;
    MemoryInfo r;
    Result rc=kaihenQueryApplicationMemory(&s->ro,s->process,address,&r);
    if (R_FAILED(rc)) dp_capture_note(s->capture,"query-memory",address,rc);
    if (R_SUCCEEDED(rc)) *out=(DpCaptureRegion){r.addr,r.size,r.perm,
        r.type==MemType_CodeStatic || r.type==MemType_CodeMutable ||
        r.type==MemType_ModuleCodeStatic || r.type==MemType_ModuleCodeMutable};
    return rc;
}
static uint32_t read_region(void *context,uint64_t address,void *out,size_t size) {
    CaptureSession *s=context;
    Result rc=kaihenReadApplicationMemory(&s->ro,s->process,address,out,size);
    if (R_FAILED(rc)) dp_capture_note(s->capture,"read-memory",address,rc);
    return rc;
}
static void release_process(uint32_t handle) { svcCloseHandle(handle); }
void dp_capture_device_step(DpCapture *c) {
    CaptureSession s={.capture=c,.process=c->process_handle};
    Result rc=kaihenOpenProcessMemoryService(&s.ro);
    bool lookup=R_SUCCEEDED(rc);
    const char *stage="open-ro-dmnt";
    if (R_SUCCEEDED(rc) && !s.process) {
        stage="get-application-process";
        rc=kaihenGetApplicationProcess(&s.ro,c->status.process_id,&s.process);
        if (R_SUCCEEDED(rc)) {
            c->process_handle=s.process;
            c->release_process=release_process;
            dp_capture_note(c,"process-acquired",0,0);
        }
    }
    if (R_SUCCEEDED(rc)) {
        DpCaptureMemory io={&s,query_region,read_region};
        dp_capture_step(c,&io);
    } else {
        dp_capture_note(c,stage,0,rc);
        // A fresh registration can precede visibility in RO's client lookup.
        // Retry only NotFound during initial lookup, never a different PID,
        // and never restart a partially written capture.
        if (lookup && !c->process_handle && !c->queries &&
            rc==MAKERESULT(Module_Libnx,LibnxError_NotFound) && c->lookup_retries<3)
            c->lookup_retries++;
        else dp_capture_finish(c,DockPerfCapture_Failed,rc);
    }
    // Keep only the copied, PID-pinned handle for this finite capture. RO need
    // not retain a client-registration entry between scan/dump batches. The
    // memory-service session still closes after every batch. finish() releases
    // the handle on completion, failure, cancellation and plugin shutdown.
    if (serviceIsActive(&s.ro)) serviceClose(&s.ro);
}
