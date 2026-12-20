// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <dockperf/protocol.h>

// Live is an explicit capability: v3 can keep pass-through imports installed
// in System mode so a later profile edit can be applied to the same launch.
static inline bool dockperf_session_enabled(const DockPerfModuleReply *r)
{
    // A legacy System session without Live remains completely unhooked.
    return (r->flags & DockPerfModuleFlag_Hook) &&
        (r->mode != DockPerfMode_System || (r->flags & DockPerfModuleFlag_Live));
}

// One shared cursor for both notification consumers. Low two bits record
// events already returned for this revision. A new revision drops stale
// pending events. Leave disabled subscriptions alone until re-enabled.
static inline uint32_t dockperf_next_event(uint64_t *cursor, DockPerfMailboxCommand command,
                                           bool op_enabled, bool perf_enabled)
{
    uint64_t seen = __atomic_load_n(cursor, __ATOMIC_ACQUIRE);
    for (;;) {
        uint32_t previous = (uint32_t)(seen >> 2);
        if ((int32_t)(command.seq - previous) < 0)
            return 0;
        uint32_t sent = previous == command.seq ? (uint32_t)(seen & 3) : 0;
        uint32_t mask = (op_enabled ? 1u : 0u) | (perf_enabled ? 2u : 0u);
        uint32_t available = command.notify ? mask & ~sent : 0;
        uint32_t bit = available & (0u - available);
        uint64_t next = ((uint64_t)command.seq << 2) | (command.notify ? sent | bit : 3u);
        if (next == seen)
            return 0;
        if (__atomic_compare_exchange_n(cursor, &seen, next, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
            return bit == 1 ? DOCKPERF_MESSAGE_OPERATION_MODE_CHANGED :
                   bit == 2 ? DOCKPERF_MESSAGE_PERFORMANCE_MODE_CHANGED : 0;
    }
}
