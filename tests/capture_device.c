#include "../backend/rewrite/capture.h"
#include <kaihen.h>
#include <assert.h>
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static unsigned stage,closed_services,closed_handles,gets;
Result kaihenOpenProcessMemoryService(Service *s){if(stage==0)return 0x1359;s->session=1;return 0;}
Result kaihenGetApplicationProcess(Service *s,uint64_t pid,Handle *h){
    assert(s->session==1&&pid==255);gets++;if(stage==1||stage==5)return 0x1359;*h=7;return 0;
}
Result kaihenQueryApplicationMemory(Service *s,Handle h,uint64_t a,MemoryInfo *m){
    assert(s->session==1&&h==7);if(stage==2)return 0xbeef;
    if(stage>=4){*m=(MemoryInfo){a,0x1000,0,0};return 0;}
    *m=(MemoryInfo){a<0x1000?0:0x1000,0x1000,a<0x1000?0:5,a<0x1000?0:MemType_CodeStatic};return 0;
}
Result kaihenReadApplicationMemory(Service *s,Handle h,uint64_t a,void *p,size_t n){
    (void)p;(void)n;assert(s->session==1&&h==7&&a==0x1000);return 0xcafe;
}
void serviceClose(Service *s){assert(s->session==1);s->session=0;closed_services++;}
Result svcCloseHandle(Handle h){assert(h==7);closed_handles++;return 0;}
static void check_manifest(DpCapture *c,const char *expected){
    char path[600],line[512];snprintf(path,sizeof(path),"%s/manifest.txt",c->directory);
    FILE *f=fopen(path,"r");assert(f);bool found=false;
    while(fgets(line,sizeof(line),f))if(strstr(line,expected))found=true;
    fclose(f);assert(found);
    DIR *d=opendir(c->directory);assert(d);struct dirent *e;
    while((e=readdir(d)))if(strcmp(e->d_name,".")&&strcmp(e->d_name,"..")){
        snprintf(path,sizeof(path),"%s/%s",c->directory,e->d_name);assert(!unlink(path));
    }
    closedir(d);assert(!rmdir(c->directory));
}
int main(void){
    char old[1024],tmp[]="/tmp/dockperf-adapter-XXXXXX";
    assert(getcwd(old,sizeof(old))&&mkdtemp(tmp)&&!chdir(tmp));
    assert(!mkdir("sdmc:",0700)&&!mkdir("sdmc:/kaihen",0700));
    static DpCapture c;
    DockPerfCaptureStatus target={.process_id=255,.program_id=0x0400486024DEC000,.job=2};
    for(stage=0;stage<4;stage++){
        closed_services=closed_handles=gets=0;
        assert(dp_capture_begin(&c,&target));
        if(stage==1){
            for(unsigned i=1;i<=3;i++){
                dp_capture_device_step(&c);
                assert(c.status.state==DockPerfCapture_Scanning&&c.lookup_retries==i);
                assert(closed_services==i&&!closed_handles&&gets==i);
            }
        }
        dp_capture_device_step(&c);
        assert(c.status.state==DockPerfCapture_Failed&&!c.status.copied);
        assert(closed_services==(stage==0?0:stage==1?4:1));
        assert(closed_handles==(stage>=2?1:0));
        check_manifest(&c,stage==0?"stage=open-ro-dmnt":stage==1?"stage=get-application-process":
            stage==2?"stage=query-memory":"stage=read-memory address=0x0000000000001000");
    }
    stage=4;closed_services=closed_handles=gets=0;
    assert(dp_capture_begin(&c,&target));dp_capture_device_step(&c);
    assert(c.status.state==DockPerfCapture_Scanning&&c.process_handle==7);
    assert(gets==1&&closed_services==1&&!closed_handles);
    // RO's client lookup can disappear between batches. The already copied
    // handle must be reused, not looked up again or closed between batches.
    stage=5;dp_capture_device_step(&c);
    assert(c.status.state==DockPerfCapture_Scanning&&gets==1&&closed_services==2&&!closed_handles);
    dp_capture_finish(&c,DockPerfCapture_Cancelled,0);
    assert(closed_handles==1&&!c.process_handle);
    check_manifest(&c,"final_state=7 result=0x00000000");
    assert(!rmdir(DP_CAPTURE_ROOT)&&!rmdir("sdmc:/kaihen/dumps")&&!rmdir("sdmc:/kaihen"));
    assert(!rmdir("sdmc:")&&!chdir(old)&&!rmdir(tmp));
    puts("Capture adapter tests passed: stages, bounded lookup retries, handle reuse across batches and cleanup");
}
