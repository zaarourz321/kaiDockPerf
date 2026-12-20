#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
typedef uint32_t Result,Handle;
typedef struct { Handle session; } Service;
typedef struct { uint64_t addr,size; uint32_t perm,type; } MemoryInfo;
enum { Module_Libnx=345,LibnxError_NotFound=9,MemType_CodeStatic=8,MemType_CodeMutable=9,
    MemType_ModuleCodeStatic=10,MemType_ModuleCodeMutable=11 };
#define MAKERESULT(m,e) ((Result)((m)|((e)<<9)))
#define R_SUCCEEDED(r) (!(r))
#define R_FAILED(r) ((r)!=0)
static inline bool serviceIsActive(const Service *s){return s->session!=0;}
void serviceClose(Service *);
Result svcCloseHandle(Handle);
