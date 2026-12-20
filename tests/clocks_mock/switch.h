#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
typedef uint32_t Result,u32;
typedef uint64_t u64;
typedef struct { uint32_t session; } Service;
typedef struct { unsigned index; } ClkrstSession;
typedef enum {PcvModuleId_CpuBus,PcvModuleId_GPU,PcvModuleId_EMC} PcvModuleId;
enum {Module_Libnx=345,LibnxError_NotFound=9,LibnxError_IncompatSysVer=10};
#define MAKERESULT(m,e) ((Result)((m)|((e)<<9)))
#define R_SUCCEEDED(r) (!(r))
#define R_FAILED(r) ((r)!=0)
static inline bool serviceIsActive(const Service *s){return s->session!=0;}
void serviceClose(Service *);
Result smGetService(Service *,const char *);
Result clkrstInitialize(void);
void clkrstExit(void);
Result clkrstOpenSession(ClkrstSession *,PcvModuleId,unsigned);
void clkrstCloseSession(ClkrstSession *);
Result clkrstGetClockRate(ClkrstSession *,uint32_t *);
Result clkrstSetClockRate(ClkrstSession *,uint32_t);
void svcSleepThread(int64_t);
Result clockDispatch(Service *,uint32_t,const void *,size_t,void *,size_t);
#define serviceDispatchOut(s,c,o) clockDispatch(s,c,NULL,0,&(o),sizeof(o))
#define serviceDispatchIn(s,c,i) clockDispatch(s,c,&(i),sizeof(i),NULL,0)
#define serviceDispatchInOut(s,c,i,o) clockDispatch(s,c,&(i),sizeof(i),&(o),sizeof(o))
