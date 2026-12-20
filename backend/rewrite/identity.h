#pragma once
#include "core.h"
// A module's self-reported PID is stronger evidence than PM's foreground slot,
// but only while a fresh direct PM query still finds that exact process.
static inline void dp_prefer_registered(DpSample *s, uint64_t pid, uint64_t program, bool verified) {
    if (pid && program && verified) {
        s->pid = pid;
        s->program = program;
        s->identity_valid = true;
    }
}
