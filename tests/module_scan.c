#include "../hook/source/module_scan.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {
    unsigned char rtld[0x2000],main[0x3000];
    unsigned calls,remote_reads;
    bool readable,fail_main,unbounded;
} Memory;
static bool query(void *p,uint64_t a,DpModuleRegion *r) {
    Memory *m=p;m->calls++;
    if(m->unbounded){*r=(DpModuleRegion){a,1,0,false};return true;}
    if(a<0x1000)*r=(DpModuleRegion){0,0x1000,0,false};
    else if(a<0x2000)*r=(DpModuleRegion){0x1000,0x1000,5,true};
    else if(a<0x3000)*r=(DpModuleRegion){0x2000,0x1000,1,true};
    else if(a<0x10000)*r=(DpModuleRegion){0x3000,0xd000,0,false};
    else if(a<0x12000)*r=(DpModuleRegion){0x10000,0x2000,m->readable?5:4,true};
    else if(a<0x13000)*r=(DpModuleRegion){0x12000,0x1000,1,true};
    else *r=(DpModuleRegion){0x13000,UINT64_MAX-0x13000+1,0,false};
    return true;
}
static bool read_bytes(void *p,uint64_t a,void *out,size_t n) {
    Memory *m=p;DpModuleRegion r;assert(query(p,a,&r)&&r.code);
    assert(a>=r.address&&n<=r.size&&a-r.address<=r.size-n);
    if(!(r.permissions&1)){m->remote_reads++;if(m->fail_main)return false;}
    if(a<0x10000)memcpy(out,m->rtld+a-0x1000,n);
    else memcpy(out,m->main+a-0x10000,n);
    return true;
}
int main(void) {
    static Memory memory;
    uint32_t rtld_offset=0x101c,main_offset=0x201c;
    memcpy(memory.rtld+4,&rtld_offset,4);memcpy(memory.main+4,&main_offset,4);
    int32_t header[]={0x30444f4d,0x100,0,0,0,0,0};
    memcpy(memory.rtld+rtld_offset,header,sizeof(header));
    memcpy(memory.main+main_offset,header,sizeof(header));
    DpModuleReader reader={&memory,query,read_bytes};DpModuleScan scan;DpCodeModule modules[4];
    assert(dp_scan_modules(&reader,modules,4,&scan)==2);
    assert(scan.execute_only==1&&!scan.read_failures&&scan.main_base==0x10000&&memory.remote_reads==1);
    assert(modules[1].base==0x10000&&modules[1].mod0==0x1201c&&modules[1].dynamic==0x1211c);
    memory.fail_main=true;
    assert(dp_scan_modules(&reader,modules,4,&scan)==1&&scan.read_failures==1&&scan.main_base==0x10000);
    // Do not substitute another module's Build ID when main's header was unreadable.
    assert(modules[0].base!=scan.main_base);
    memory.readable=true;memory.fail_main=false;memory.remote_reads=0;
    assert(dp_scan_modules(&reader,modules,4,&scan)==2&&!scan.execute_only&&!memory.remote_reads);
    uint64_t out;assert(dp_module_relative(0x2000,-0x1000,&out)&&out==0x1000);
    assert(!dp_module_relative(0x1000,INT32_MIN,&out));
    memory.unbounded=true;memory.calls=0;
    assert(!dp_scan_modules(&reader,modules,4,&scan)&&memory.calls==8192);
    puts("Actual module walker passed: execute-only main, readable fallback, denied reads, main identity and scan bounds");
}
