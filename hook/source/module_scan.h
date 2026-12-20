// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct { uint64_t address,size; uint32_t permissions; bool code; } DpModuleRegion;
typedef struct { uint64_t base,text_end,mod0,dynamic; } DpCodeModule;
typedef struct {
    void *context;
    bool (*query)(void *,uint64_t,DpModuleRegion *);
    bool (*read)(void *,uint64_t,void *,size_t);
} DpModuleReader;
typedef struct { uint64_t main_base; unsigned execute_only,read_failures; } DpModuleScan;
static inline bool dp_module_relative(uint64_t base,int32_t offset,uint64_t *out) {
    uint64_t distance=offset<0?(uint64_t)-(int64_t)offset:(uint32_t)offset;
    if (offset<0) { if (base<distance) return false; *out=base-distance; }
    else { if (base>UINT64_MAX-distance) return false; *out=base+distance; }
    return true;
}
static inline unsigned dp_scan_modules(const DpModuleReader *r,DpCodeModule *out,unsigned max,DpModuleScan *scan) {
    *scan=(DpModuleScan){0};
    unsigned count=0,executables=0;
    uint64_t address=0;
    for (unsigned n=0;n<8192 && count<max;n++) {
        DpModuleRegion m;
        if (!r->query(r->context,address,&m) || !m.size || m.address>address ||
            m.size>UINT64_MAX-m.address || m.address+m.size<=address) break;
        if (m.code && (m.permissions&4) && m.size>=8) {
            if (++executables==2) scan->main_base=m.address;
            if (!(m.permissions&1)) scan->execute_only++;
            uint32_t header[2];
            if (!r->read(r->context,m.address,header,sizeof(header))) scan->read_failures++;
            else if (header[1]>=8 && header[1]<0x20000000 && m.address<=UINT64_MAX-header[1]) {
                uint64_t mod0=m.address+header[1];
                struct { uint32_t magic; int32_t dynamic,bss_start,bss_end,eh_start,eh_end,object; } h;
                if (!r->read(r->context,mod0,&h,sizeof(h))) scan->read_failures++;
                else {
                    uint64_t dynamic;
                    if (h.magic==0x30444f4d && dp_module_relative(mod0,h.dynamic,&dynamic))
                        out[count++]=(DpCodeModule){m.address,m.address+m.size,mod0,dynamic};
                }
            }
        }
        address=m.address+m.size;
    }
    return count;
}
