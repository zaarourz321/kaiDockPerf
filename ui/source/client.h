// The frontend's view of the settings. With the backend running it goes through the backend's IPC
// (the backend is the only writer of dockperf.ini); without it, it edits dockperf.ini itself.
#pragma once

#include <stdbool.h>
#include <switch.h>
#include <dockperf/protocol.h>

#include "../../backend/rewrite/settings.h"
#define CPU_MAX_HZ DP_CPU_CAP
#define GPU_MAX_HZ DP_GPU_CAP
#define MEM_MAX_HZ DP_MEM_CAP

#define DOCKPERF_CONFIG_PATH "sdmc:/kaihen/config/dockperf.ini"

typedef enum {
    ClientOnline,   // the backend answered with our protocol
    ClientOffline,  // no backend: dockperf.ini is edited directly
    ClientMismatch, // the backend speaks another protocol: read only
} ClientState;

typedef struct {
    ClientState state;
    Result open_rc;            // why the backend could not be reached
    u32 protocol, backend_version;
    Service backend;
    DpSettings file;
} Client;

unsigned client_battery_min(Client *client);
Result client_save_defaults(Client *client, const DockPerfProfile *profile, unsigned pct);
void client_open(Client *client);
void client_close(Client *client);
bool client_writable(const Client *client);
bool client_global(Client *, DockPerfGlobal *);
Result client_set_global(Client *, const DockPerfGlobal *);

bool client_status(Client *client, DockPerfStatus *out);
bool client_log_info(Client *client, DockPerfLogInfo *out);
bool client_capture_status(Client *,DockPerfCaptureStatus *);
Result client_capture(Client *,uint32_t);
Result client_capture_cancel(Client *);
bool client_clock_control(Client *,DockPerfClockControl *);
unsigned client_clock_rates(Client *,unsigned,uint32_t [65]);
Result client_save_clock_profile(Client *,const DockPerfProfile *,const DockPerfClockControl *);
// The clock's range from the backend, or the file's caps when offline.
void client_clock_range(Client *client, int clock, DockPerfClockRange *out);
// [default] for DockPerfKey_Default; an exception, false when there is none.
bool client_get_profile(Client *client, const DockPerfKey *key, DockPerfProfile *out);
Result client_set_profile(Client *client, const DockPerfProfile *profile);
Result client_delete_profile(Client *client, const DockPerfKey *key);
