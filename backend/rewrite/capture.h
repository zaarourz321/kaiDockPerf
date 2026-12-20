// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <dockperf/protocol.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#define DP_CAPTURE_ROOT "sdmc:/kaihen/dumps/dockperf"
#define DP_CAPTURE_CHUNK 65536u
#define DP_CAPTURE_LIMIT (512ull * 1024 * 1024)
enum { DpCaptureIo=0xD001, DpCaptureLayout=0xD002, DpCaptureLimit=0xD003,
       DpCaptureNoModules=0xD004, DpCaptureProcessGone=0xD005 };
typedef struct {
    uint64_t address,size;
    uint32_t permissions;
    bool code_image; // Static/mutable executable-module mappings, never heap.
} DpCaptureRegion;
typedef struct {
    void *context;
    uint32_t (*query)(void *,uint64_t,DpCaptureRegion *);
    uint32_t (*read)(void *,uint64_t,void *,size_t);
} DpCaptureMemory;
typedef struct { uint64_t base,end,dynamic; } DpCaptureModule;
typedef struct {
    DockPerfCaptureStatus status;
    FILE *manifest,*map,*part;
    char directory[256],partial[320],complete[320];
    uint64_t scan_address,position,total;
    unsigned queries,map_count,part_index;
    unsigned lookup_retries;
    uint32_t process_handle;
    void (*release_process)(uint32_t);
    DpCaptureRegion maps[128];
    DpCaptureModule modules[32];
    unsigned module_index[128];
    unsigned char buffer[DP_CAPTURE_CHUNK];
} DpCapture;
bool dp_capture_begin(DpCapture *,const DockPerfCaptureStatus *);
void dp_capture_step(DpCapture *,const DpCaptureMemory *);
void dp_capture_finish(DpCapture *,uint32_t,uint32_t);
void dp_capture_note(DpCapture *,const char *,uint64_t,uint32_t);
void dp_capture_device_step(DpCapture *);
