#pragma once
#include <stdint.h>
// Switchbrew Switch 2 Title list/Games. Only for looking up a label.
// A native update changes the platform byte. An upgrade adds a DLC index.
// Never substitute this key for the running program ID in an edit.
static inline uint64_t catalog_nx_base(uint64_t program){
    if((program>>56)!=4)return 0;
    return (program & UINT64_C(0x00fffffffffff000)) | UINT64_C(0x0100000000000000);
}
static inline uint64_t catalog_build_title(const uint8_t *id){
    static const struct {uint64_t build,title;} mapping[]={
#include "builds.inc"
    };
    uint64_t key=0;
    for(int i=0;i<8;i++)key=(key<<8)|id[i];
    unsigned count=sizeof(mapping)/sizeof(mapping[0]),lo=0,hi=count;
    while(lo<hi){
        unsigned mid=(lo+hi)/2;
        if(mapping[mid].build<key)lo=mid+1;else hi=mid;
    }
    return lo<count&&mapping[lo].build==key?mapping[lo].title:0;
}
