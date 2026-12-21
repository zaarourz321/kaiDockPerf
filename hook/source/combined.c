// SPDX-License-Identifier: GPL-2.0-only
// Build against kaiHEN 94ad64a5. DockPerf supplies the module object and
// already attaches to RO, so we need only the sampler from attach.c.
// The unused stock entry point and its object are discarded by --gc-sections.
#define kaihenModuleObject unusedStockObject
void dockperfSyncTick(void);
void dockperfSamplerFailed(void);
#define DOCKPERF_SAMPLE_TICK() dockperfSyncTick()
#include "attach.c"
#undef kaihenModuleObject

void dockperfHookInit(void);

__attribute__((visibility("hidden"))) void dockperfFpsInit(void) {
    dockperfHookInit();
    // A disabled profile or unavailable DockPerf plugin must not suppress FPS.
    startCpuSampler();
    if (kaihenCpuLoad.status) dockperfSamplerFailed();
    kaihenFpsInit();
}
