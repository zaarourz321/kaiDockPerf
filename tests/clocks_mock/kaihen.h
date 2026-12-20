#pragma once
#include <switch.h>
typedef struct {char name[32];} HenPluginName;
Result kaihenGetRoSession(Service *);
Result kaihenAttachProcess(Service *);
Result kaihenOpenHomebrewSession(Service *,Service *);
Result henOpenPlugin(Service *,const HenPluginName *,Service *);
