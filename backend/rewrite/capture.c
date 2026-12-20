// SPDX-License-Identifier: GPL-2.0-only
#include "capture.h"
#include <errno.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool directory(const char *path) {
    if (!mkdir(path,0777)) return true;
    struct stat st;
    return errno==EEXIST && !stat(path,&st) && S_ISDIR(st.st_mode);
}
void dp_capture_note(DpCapture *c,const char *stage,uint64_t address,uint32_t result) {
    if (c->manifest) {
        fprintf(c->manifest,"stage=%s address=0x%016llX result=0x%08X pid=%llu lookup_attempt=%u\n",
            stage,(unsigned long long)address,result,(unsigned long long)c->status.process_id,
            c->lookup_retries+1);
        fflush(c->manifest);
    }
}
void dp_capture_finish(DpCapture *c,uint32_t state,uint32_t result) {
    if (c->process_handle && c->release_process) c->release_process(c->process_handle);
    c->process_handle=0;
    c->release_process=NULL;
    if (c->part) {
        if (fclose(c->part) && !result) result=DpCaptureIo;
        c->part=NULL;
    }
    if (c->map) {
        if (fclose(c->map) && !result) result=DpCaptureIo;
        c->map=NULL;
    }
    if (c->manifest) {
        if (fprintf(c->manifest,"final_state=%u result=0x%08X copied=%llu\n",state,result,
                    (unsigned long long)c->status.copied)<0 && !result) result=DpCaptureIo;
        if (fclose(c->manifest) && !result) result=DpCaptureIo;
        c->manifest=NULL;
    }
    c->status.state=result?DockPerfCapture_Failed:state;
    c->status.result=result;
}
bool dp_capture_begin(DpCapture *c,const DockPerfCaptureStatus *target) {
    memset(c,0,sizeof(*c));
    c->status=*target;
    c->status.state=DockPerfCapture_Scanning;
    if (!directory("sdmc:/kaihen/dumps") || !directory(DP_CAPTURE_ROOT)) goto fail;
    bool created=false;
    for (unsigned n=0;n<1000;n++) {
        snprintf(c->directory,sizeof(c->directory),DP_CAPTURE_ROOT "/%016llX-%llu-%u-%u",
            (unsigned long long)target->program_id,(unsigned long long)target->process_id,target->job,n);
        if (!mkdir(c->directory,0777)) { created=true; break; }
        if (errno!=EEXIST) break;
    }
    if (!created) goto fail;
    char path[320];
    snprintf(path,sizeof(path),"%s/manifest.txt",c->directory);
    c->manifest=fopen(path,"w");
    snprintf(path,sizeof(path),"%s/memory-map.tsv",c->directory);
    c->map=fopen(path,"w");
    if (!c->manifest || !c->map) goto fail;
    if (fprintf(c->manifest,"DockPerf runtime-code capture v1\nprogram=%016llX pid=%llu job=%u\nbuild=",
        (unsigned long long)target->program_id,(unsigned long long)target->process_id,target->job)<0) goto fail;
    for (unsigned i=0;i<16;i++) if (fprintf(c->manifest,"%02x",target->build_id[i])<0) goto fail;
    if (fprintf(c->manifest,"\nformat=raw memory segments; addresses and MOD0 metadata below\n"
        "scope=initialized executable-module sections only; heap and BSS excluded\n"
        "consistency=live, not atomic; game is not paused or modified\n"
        "partial files are incomplete; final_state=5 and result=0 required for success\n")<0) goto fail;
    if (fprintf(c->map,"address\tsize\tpermissions\tcode_image\n")<0) goto fail;
    return true;
fail:
    dp_capture_finish(c,DockPerfCapture_Failed,DpCaptureIo);
    return false;
}
static uint32_t read_at(const DpCaptureMemory *io,uint64_t address,void *out,size_t size) {
    DpCaptureRegion r;
    uint32_t rc=io->query(io->context,address,&r);
    if (rc) return rc;
    if (!r.code_image || !(r.permissions&5) || address<r.address || size>r.size ||
        address-r.address>r.size-size) return DpCaptureLayout;
    return io->read(io->context,address,out,size);
}
static bool relative(uint64_t base,int32_t offset,uint64_t *out) {
    if (offset<0) {
        uint64_t magnitude=(uint64_t)-(int64_t)offset;
        if (base<magnitude) return false;
        *out=base-magnitude;
    } else {
        if (base>UINT64_MAX-(uint32_t)offset) return false;
        *out=base+(uint32_t)offset;
    }
    return true;
}
static uint32_t module(DpCapture *c,const DpCaptureMemory *io,const DpCaptureRegion *r) {
    if (r->size<8) return DpCaptureLayout;
    uint32_t header[2];
    uint32_t rc=read_at(io,r->address,header,sizeof(header));
    if (rc) return rc;
    if (header[1]<8 || header[1]>DP_CAPTURE_LIMIT || r->address>UINT64_MAX-header[1])
        return 0; // Not every executable mapping is an rtld module.
    uint64_t mod0=r->address+header[1];
    struct { uint32_t magic; int32_t dynamic,bss_start,bss_end,eh_start,eh_end,object; } h;
    rc=read_at(io,mod0,&h,sizeof(h));
    if (rc) return rc;
    if (h.magic!=0x30444f4d) return 0;
    uint64_t end,bss_end,dynamic;
    if (!relative(mod0,h.bss_start,&end) || !relative(mod0,h.bss_end,&bss_end) ||
        !relative(mod0,h.dynamic,&dynamic) || end<r->address+r->size || bss_end<end ||
        end-r->address>DP_CAPTURE_LIMIT || dynamic<r->address || dynamic>=end)
        return DpCaptureLayout;
    if (c->status.modules==32) return DpCaptureLimit;
    unsigned index=c->status.modules++;
    c->modules[index]=(DpCaptureModule){r->address,end,dynamic};
    if (fprintf(c->manifest,"module=%u base=0x%016llX initialized_end=0x%016llX MOD0=0x%016llX dynamic=0x%016llX bss_end=0x%016llX\n",
        index,(unsigned long long)r->address,(unsigned long long)end,(unsigned long long)mod0,
        (unsigned long long)dynamic,(unsigned long long)bss_end)<0) return DpCaptureIo;
    return 0;
}
static void scanned(DpCapture *c) {
    if (!c->status.modules) {
        dp_capture_finish(c,DockPerfCapture_Failed,DpCaptureNoModules); return;
    }
    for (unsigned m=0;m<c->status.modules;m++)
        for (unsigned n=0;n<m;n++)
            if (c->modules[m].base<c->modules[n].end && c->modules[m].end>c->modules[n].base) {
                dp_capture_finish(c,DockPerfCapture_Failed,DpCaptureLayout); return;
            }
    unsigned count=0;
    for (unsigned i=0;i<c->map_count;i++) {
        DpCaptureRegion r=c->maps[i];
        for (unsigned m=0;m<c->status.modules;m++) {
            DpCaptureModule mod=c->modules[m];
            uint64_t start=r.address>mod.base?r.address:mod.base;
            uint64_t end=r.address+r.size<mod.end?r.address+r.size:mod.end;
            if (start>=end) continue;
            // Modules are disjoint. Reject malformed overlapping spans.
            for (unsigned other=0;other<m;other++)
                if (start<c->modules[other].end && end>c->modules[other].base) {
                    dp_capture_finish(c,DockPerfCapture_Failed,DpCaptureLayout); return;
                }
            if (count>i || c->total>DP_CAPTURE_LIMIT-(end-start)) {
                dp_capture_finish(c,DockPerfCapture_Failed,DpCaptureLimit); return;
            }
            c->maps[count]=(DpCaptureRegion){start,end-start,r.permissions,true};
            c->module_index[count++]=m;
            c->total+=end-start;
            break;
        }
    }
    c->map_count=count;
    c->status.regions=count;
    c->status.state=DockPerfCapture_Dumping;
    if (!count) dp_capture_finish(c,DockPerfCapture_Failed,DpCaptureNoModules);
}
void dp_capture_step(DpCapture *c,const DpCaptureMemory *io) {
    uint32_t rc=0;
    if (c->status.state==DockPerfCapture_Scanning) {
        for (unsigned batch=0;batch<64;batch++) {
            if (++c->queries>8192) { rc=DpCaptureLimit; break; }
            DpCaptureRegion r;
            rc=io->query(io->context,c->scan_address,&r);
            if (rc) break;
            if (!r.size || r.address>c->scan_address) { rc=DpCaptureLayout; break; }
            if (fprintf(c->map,"%016llX\t%016llX\t%u\t%u\n",(unsigned long long)r.address,
                (unsigned long long)r.size,r.permissions,r.code_image)<0) { rc=DpCaptureIo; break; }
            if (r.size>UINT64_MAX-r.address) {
                if (r.permissions || r.code_image) rc=DpCaptureLayout;
                else scanned(c);
                break;
            }
            uint64_t next=r.address+r.size;
            if (next<=c->scan_address) { rc=DpCaptureLayout; break; }
            if (r.code_image && (r.permissions&5)) {
                if (c->map_count==128) { rc=DpCaptureLimit; break; }
                c->maps[c->map_count++]=r;
                if (r.permissions&4) { rc=module(c,io,&r); if (rc) break; }
            }
            c->scan_address=next;
        }
        if (rc) dp_capture_finish(c,DockPerfCapture_Failed,rc);
        return;
    }
    if (c->status.state!=DockPerfCapture_Dumping) return;
    for (unsigned batch=0;batch<64;batch++) {
        if (c->part_index==c->map_count) {
            dp_capture_finish(c,DockPerfCapture_Done,0); return;
        }
        DpCaptureRegion r=c->maps[c->part_index];
        if (!c->part) {
            snprintf(c->complete,sizeof(c->complete),"%s/module-%02u-%016llX.bin",c->directory,
                c->module_index[c->part_index],(unsigned long long)r.address);
            snprintf(c->partial,sizeof(c->partial),"%s/module-%02u-%016llX.part",c->directory,
                c->module_index[c->part_index],(unsigned long long)r.address);
            c->part=fopen(c->partial,"wb");
            if (!c->part) { rc=DpCaptureIo; break; }
            c->position=0;
            if (fprintf(c->manifest,"segment=module-%02u-%016llX.bin address=0x%016llX size=0x%llX perm=%u\n",
                c->module_index[c->part_index],(unsigned long long)r.address,(unsigned long long)r.address,
                (unsigned long long)r.size,r.permissions)<0) { rc=DpCaptureIo; break; }
        }
        size_t size=r.size-c->position<sizeof(c->buffer)?(size_t)(r.size-c->position):sizeof(c->buffer);
        rc=read_at(io,r.address+c->position,c->buffer,size);
        if (rc) break;
        if (fwrite(c->buffer,1,size,c->part)!=size) { rc=DpCaptureIo; break; }
        c->position+=size; c->status.copied+=size;
        if (c->position==r.size) {
            int closed=fclose(c->part); c->part=NULL;
            if (closed || rename(c->partial,c->complete)) { rc=DpCaptureIo; break; }
            c->part_index++;
        }
    }
    if (rc) dp_capture_finish(c,DockPerfCapture_Failed,rc);
    else if (c->part_index==c->map_count) dp_capture_finish(c,DockPerfCapture_Done,0);
}
