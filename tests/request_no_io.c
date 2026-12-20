#include <switch.h>
#include "../backend/rewrite/core.h"
#include <assert.h>
typedef struct {Mutex lock;DpCore core;bool mounted;uint64_t revision;bool persist;} DpApp;
static uint64_t milliseconds(void){return 12345;}
static uint64_t pluginRunningApplication(void){return 0;}
#include "../backend/rewrite/request.h"
// Link-wrap fopen: a single filesystem call from the actual request adapter
// fails this test, even if a future change adds one indirectly.
FILE *__wrap_fopen(const char *path,const char *mode){(void)path;(void)mode;assert(!"IPC performed file IO");return NULL;}
int main(void){
    DpApp app={.mounted=true};dp_core_init(&app.core);
    DockPerfGlobal g=app.core.settings.global;g.enabled=0;
    uint8_t output[64];size_t bytes=0;
    assert(request(DockPerfCommand_SetGlobal,&g,sizeof(g),output,&bytes,&app)==0);
    assert(app.persist&&app.revision==1&&!app.core.settings.global.enabled&&!app.lock.held);
    assert(request(DockPerfCommand_GetGlobal,NULL,0,output,&bytes,&app)==0&&bytes==sizeof(g));
    assert(request(DockPerfCommand_GetStatus,NULL,0,output,&bytes,&app)==0&&bytes==48);
    g.enabled=1;
    assert(request(DockPerfCommand_SetGlobal,&g,sizeof(g),output,&bytes,&app)==0&&app.revision==2);
    DockPerfCaptureRequest capture={.mode=1};
    assert(request(DockPerfCommand_CaptureGame,&capture,sizeof(capture),output,&bytes,&app)==0);
    assert(request(DockPerfCommand_GetCaptureStatus,NULL,0,output,&bytes,&app)==0&&bytes==64);
    assert(request(DockPerfCommand_CancelCapture,NULL,0,output,&bytes,&app)==0);
    DockPerfClockProfile clocks={.profile=app.core.settings.defaults,.control={1,1}};
    assert(request(DockPerfCommand_SaveClockProfile,&clocks,sizeof(clocks),output,&bytes,&app)==0);
    assert(request(DockPerfCommand_GetClockControl,NULL,0,output,&bytes,&app)==0&&bytes==8);
    assert(request(DockPerfCommand_GetClockStatus,NULL,0,output,&bytes,&app)==0&&bytes==40);
    DockPerfClockTableRequest table={0};
    assert(request(DockPerfCommand_GetClockTable,&table,sizeof(table),output,&bytes,&app)==0&&bytes==64);
    puts("Actual Mode control request returns without filesystem IO; reads stay available");
}
