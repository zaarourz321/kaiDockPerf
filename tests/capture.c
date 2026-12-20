#include "../backend/rewrite/capture.h"
#include <assert.h>
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct { unsigned char *bytes; uint64_t data; uint32_t failure; bool malformed,execute_only; } Mock;
static uint32_t query(void *p,uint64_t a,DpCaptureRegion *r) {
    Mock *m=p;
    if(m->malformed){*r=(DpCaptureRegion){a,0,0,false};return 0;}
    if(a<0x1000)*r=(DpCaptureRegion){0,0x1000,0,false};
    else if(a<0x2000)*r=(DpCaptureRegion){0x1000,0x1000,m->execute_only?4:5,true};
    else if(a<m->data)*r=(DpCaptureRegion){0x2000,m->data-0x2000,1,true};
    else if(a<m->data+0x2000)*r=(DpCaptureRegion){m->data,0x2000,3,true};
    else if(a<m->data+0x3000)*r=(DpCaptureRegion){m->data+0x2000,0x1000,3,false};
    else *r=(DpCaptureRegion){m->data+0x3000,UINT64_MAX-(m->data+0x3000)+1,0,false};
    return 0;
}
static uint32_t read_memory(void *p,uint64_t a,void *out,size_t n) {
    Mock *m=p;
    if(m->failure)return m->failure;
    // A real capture must never request heap or BSS.
    assert(a>=0x1000&&a+n<=m->data+0x800);
    DpCaptureRegion r;assert(!query(p,a,&r));
    assert(a+n<=r.address+r.size);
    memcpy(out,m->bytes+a,n);return 0;
}
static void prepare(Mock *m,uint64_t data) {
    memset(m,0,sizeof(*m));m->data=data;m->bytes=calloc(1,data+0x3000);assert(m->bytes);
    for(uint64_t i=0;i<data+0x3000;i++)m->bytes[i]=(unsigned char)(i*7);
    uint32_t offset=0x100;memcpy(m->bytes+0x1004,&offset,4);
    int32_t mod0[]={0x30444f4d,0x1100,(int32_t)(data+0x800-0x1100),
        (int32_t)(data+0x2000-0x1100),0,0,0};
    memcpy(m->bytes+0x1100,mod0,sizeof(mod0));
}
static void remove_capture(const DpCapture *c) {
    DIR *dir=opendir(c->directory);assert(dir);struct dirent *e;
    while((e=readdir(dir)))if(strcmp(e->d_name,".")&&strcmp(e->d_name,"..")){
        char path[600];snprintf(path,sizeof(path),"%s/%s",c->directory,e->d_name);assert(!unlink(path));
    }
    closedir(dir);assert(!rmdir(c->directory));
}
static void manifest(const DpCapture *c,const char *wanted) {
    char path[320],line[512];snprintf(path,sizeof(path),"%s/manifest.txt",c->directory);
    FILE *f=fopen(path,"r");assert(f);bool found=false;
    while(fgets(line,sizeof(line),f))if(strstr(line,wanted))found=true;
    fclose(f);assert(found);
}
int main(void) {
    char old[1024],tmp[]="/tmp/dockperf-capture-XXXXXX";
    assert(getcwd(old,sizeof(old))&&mkdtemp(tmp)&&!chdir(tmp));
    assert(!mkdir("sdmc:",0700)&&!mkdir("sdmc:/kaihen",0700));
    Mock m;prepare(&m,0x3000);
    DpCaptureMemory io={&m,query,read_memory};
    static DpCapture c;
    DockPerfCaptureStatus s={.program_id=0x0400486024DEC000,.process_id=243,.job=1};
    assert(dp_capture_begin(&c,&s));
    for(unsigned i=0;i<10&&(c.status.state==3||c.status.state==4);i++)dp_capture_step(&c,&io);
    assert(c.status.state==DockPerfCapture_Done&&!c.status.result&&c.status.copied==0x2800);
    assert(c.status.modules==1&&c.status.regions==3&&!c.manifest&&!c.part&&!c.map);
    char path[320];snprintf(path,sizeof(path),"%s/module-00-0000000000003000.bin",c.directory);
    FILE *f=fopen(path,"rb");assert(f);unsigned char bytes[0x800];
    assert(fread(bytes,1,sizeof(bytes),f)==sizeof(bytes)&&fgetc(f)==EOF);fclose(f);
    assert(!memcmp(bytes,m.bytes+0x3000,sizeof(bytes)));
    manifest(&c,"final_state=5 result=0x00000000");
    remove_capture(&c);
    m.execute_only=true;assert(dp_capture_begin(&c,&s));
    for(unsigned i=0;i<10&&(c.status.state==3||c.status.state==4);i++)dp_capture_step(&c,&io);
    assert(c.status.state==DockPerfCapture_Done&&c.status.modules==1&&c.status.copied==0x2800);
    remove_capture(&c);m.execute_only=false;
    // A no-module layout is diagnosed without emitting arbitrary memory.
    memset(m.bytes+0x1004,0,4);assert(dp_capture_begin(&c,&s));dp_capture_step(&c,&io);
    assert(c.status.result==DpCaptureNoModules&&!c.status.copied);remove_capture(&c);
    free(m.bytes);prepare(&m,0x3000);
    m.failure=0x1359;assert(dp_capture_begin(&c,&s));dp_capture_step(&c,&io);
    assert(c.status.state==DockPerfCapture_Failed&&c.status.result==0x1359);
    manifest(&c,"result=0x00001359");remove_capture(&c);
    m.failure=0;m.malformed=true;assert(dp_capture_begin(&c,&s));dp_capture_step(&c,&io);
    assert(c.status.result==DpCaptureLayout);remove_capture(&c);free(m.bytes);
    // A batch leaves an unfinished large region as .part, never a complete .bin.
    prepare(&m,0x502000);assert(dp_capture_begin(&c,&s));dp_capture_step(&c,&io);
    assert(c.status.state==DockPerfCapture_Dumping);
    dp_capture_step(&c,&io);assert(c.part&&c.status.copied<=4*1024*1024);
    assert(access(c.partial,F_OK)==0&&access(c.complete,F_OK)!=0);
    dp_capture_finish(&c,DockPerfCapture_Cancelled,0);
    assert(!c.manifest&&!c.part&&!c.map&&c.status.state==DockPerfCapture_Cancelled);
    assert(access(c.partial,F_OK)==0&&access(c.complete,F_OK)!=0);
    manifest(&c,"final_state=7 result=0x00000000");remove_capture(&c);free(m.bytes);
    // A path occupied by a file reports an IO error without replacing it.
    assert(!rmdir(DP_CAPTURE_ROOT));f=fopen(DP_CAPTURE_ROOT,"w");assert(f);fputs("keep",f);fclose(f);
    assert(!dp_capture_begin(&c,&s)&&c.status.result==DpCaptureIo);
    assert(!unlink(DP_CAPTURE_ROOT)&&!rmdir("sdmc:/kaihen/dumps"));
    assert(!rmdir("sdmc:/kaihen")&&!rmdir("sdmc:")&&!chdir(old)&&!rmdir(tmp));
    puts("Capture tests passed: exact sections, no heap/BSS, read failures, invalid maps, cancellation and IO errors");
}
