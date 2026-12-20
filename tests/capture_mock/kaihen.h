#pragma once
#include <switch.h>
Result kaihenOpenProcessMemoryService(Service *);
Result kaihenGetApplicationProcess(Service *,uint64_t,Handle *);
Result kaihenQueryApplicationMemory(Service *,Handle,uint64_t,MemoryInfo *);
Result kaihenReadApplicationMemory(Service *,Handle,uint64_t,void *,size_t);
