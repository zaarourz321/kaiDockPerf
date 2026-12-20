#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
typedef uint32_t Result,u32;
typedef uint64_t u64;
typedef struct {unsigned session;} Service;
typedef struct {unsigned held;} Mutex;
static inline void mutexLock(Mutex *m){m->held++;}
static inline void mutexUnlock(Mutex *m){m->held--;}
enum {Module_Libnx=345,LibnxError_IoError=1,LibnxError_NotInitialized=2,
      LibnxError_NotFound=3,LibnxError_IncompatSysVer=4,LibnxError_BadInput=5};
#define MAKERESULT(m,e) ((Result)((m)|((e)<<9)))
#define R_FAILED(r) ((r)!=0)
#define R_SUCCEEDED(r) ((r)==0)
static inline bool serviceIsActive(const Service *s){return s->session!=0;}
static inline void serviceClose(Service *s){s->session=0;}
Result mockDispatch(Service *,u32,const void *,size_t,void *,size_t);
#define serviceDispatchOut(s,c,out) mockDispatch(s,c,NULL,0,&(out),sizeof(out))
#define serviceDispatchIn(s,c,in) mockDispatch(s,c,&(in),sizeof(in),NULL,0)
#define serviceDispatchInOut(s,c,in,out) mockDispatch(s,c,&(in),sizeof(in),&(out),sizeof(out))
