#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// Offer actual runtime IDs even when a build ID/module handshake was unavailable.
static inline unsigned observed_programs(FILE *f, uint64_t *ids, unsigned max) {
    unsigned count=0;char line[512];
    if(fseek(f,0,SEEK_END)==0){
        long size=ftell(f);long start=size>65536?size-65536:0;
        fseek(f,start,SEEK_SET);if(start)(void)fgets(line,sizeof(line),f);
    }
    while(fgets(line,sizeof(line),f)){
        const char *p=strstr(line,"program=");if(!p)continue;p+=8;
        char *end;uint64_t id=strtoull(p,&end,16);
        if(end-p!=16||(id>>56)!=4||(*end&&*end!=' '&&*end!='\r'&&*end!='\n'))continue;
        unsigned i=0;for(;i<count;i++)if(ids[i]==id)break;
        if(i==count&&count<max)ids[count++]=id;
    }
    return count;
}
