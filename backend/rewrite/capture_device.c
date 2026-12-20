// SPDX-License-Identifier: GPL-2.0-only
#include "capture.h"
#include <kaihen.h>
#include <switch.h>
typedef struct { Service ro; Handle process; } CaptureSession;
static uint32_t query_region(void *context,uint64_t address,DpCaptureRegion *out) {
    CaptureSession *s=context;
    MemoryInfo r;
    Result rc=kaihenQueryApplicationMemory(&s->ro,s->process,address,&r);
    if (R_SUCCEEDED(rc)) *out=(DpCaptureRegion){r.addr,r.size,r.perm,
        r.type==MemType_CodeStatic || r.type==MemType_CodeMutable ||
        r.type==MemType_ModuleCodeStatic || r.type==MemType_ModuleCodeMutable};
    return rc;
}
static uint32_t read_region(void *context,uint64_t address,void *out,size_t size) {
    CaptureSession *s=context;
    return kaihenReadApplicationMemory(&s->ro,s->process,address,out,size);
}
void dp_capture_device_step(DpCapture *c) {
    CaptureSession s={0};
    Result rc=kaihenOpenProcessMemoryService(&s.ro);
    if (R_SUCCEEDED(rc)) rc=kaihenGetApplicationProcess(&s.ro,c->status.process_id,&s.process);
    if (R_SUCCEEDED(rc)) {
        DpCaptureMemory io={&s,query_region,read_region};
        dp_capture_step(c,&io);
    } else dp_capture_finish(c,DockPerfCapture_Failed,rc);
    if (s.process) svcCloseHandle(s.process);
    if (serviceIsActive(&s.ro)) serviceClose(&s.ro);
}
