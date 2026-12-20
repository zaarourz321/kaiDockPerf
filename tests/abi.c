#include <stddef.h>
#include <stdio.h>
#include <dockperf/protocol.h>

// Golden wire layouts consumed by the existing NRO, minimal overlay and module.
_Static_assert(DOCKPERF_PROTOCOL_VERSION == 1, "protocol unchanged");
_Static_assert(DockPerfCommand_GetVersion == 0 && DockPerfCommand_SaveDefaults == 12,
               "frontend command numbers");
_Static_assert(DockPerfCommand_ModuleRegister == 32 && DockPerfCommand_ModulePoll == 34,
               "module command numbers");
_Static_assert(sizeof(DockPerfKey) == 24, "key");
_Static_assert(sizeof(DockPerfProfile) == 44, "profile");
_Static_assert(sizeof(DockPerfGlobal) == 16, "global");
_Static_assert(sizeof(DockPerfDefaults) == 48, "defaults");
_Static_assert(sizeof(DockPerfStatus) == 48, "status");
_Static_assert(offsetof(DockPerfStatus, flags) == 40, "status flags offset");
_Static_assert(sizeof(DockPerfFocusStatus) == 64, "focus snapshot");
_Static_assert(sizeof(DockPerfModuleRegistration) == 40, "registration");
_Static_assert(sizeof(DockPerfModuleReply) == 20, "module reply");
_Static_assert(sizeof(DockPerfModuleReport) == 64, "extended module report");
_Static_assert(sizeof(DockPerfCaptureStatus) == 64, "capture status");
_Static_assert(sizeof(DockPerfCaptureRequest) == 16, "capture request");
_Static_assert(offsetof(DockPerfModuleReport, unresolved_mask) == 40, "legacy report prefix");
_Static_assert(offsetof(DockPerfMailbox, command) == 8, "mailbox command");
_Static_assert(sizeof(DockPerfMailbox) == 68, "mailbox");
int main(void) { puts("Existing NRO/overlay/module ABI checks passed"); }
