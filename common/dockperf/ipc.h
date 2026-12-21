#pragma once
#include "protocol.h"
#include <kaihen.h>
#include <string.h>
#include <switch.h>
#define DOCKPERF_SUITE_VERSION 23
// One connection/handshake implementation is used by both frontends.
static inline Result dockperfConnect(Service *out, uint32_t *version) {
    Service ro = {0}, hen = {0};
    Result rc = kaihenGetRoSession(&ro);
    if (R_SUCCEEDED(rc))
        rc = kaihenOpenHomebrewSession(&ro, &hen);
    if (R_FAILED(rc))
        return rc;
    HenPluginName name = {0};
    memcpy(name.name, DOCKPERF_PLUGIN_NAME, sizeof(DOCKPERF_PLUGIN_NAME));
    rc = henOpenPlugin(&hen, &name, out);
    serviceClose(&hen);
    if (R_FAILED(rc))
        return rc;
    uint32_t reply[2] = {0};
    rc = serviceDispatchOut(out, DockPerfCommand_GetVersion, reply);
    if (R_SUCCEEDED(rc) &&
        (reply[0] != DOCKPERF_PROTOCOL_VERSION || reply[1] < DOCKPERF_SUITE_VERSION))
        rc = MAKERESULT(Module_Libnx, LibnxError_IncompatSysVer);
    if (R_FAILED(rc))
        serviceClose(out);
    else if (version)
        *version = reply[1];
    return rc;
}
