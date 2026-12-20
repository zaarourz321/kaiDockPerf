#pragma once
#include "protocol.h"
#include <switch.h>
static inline unsigned dockperfClockRates(Service *service,unsigned clock,uint32_t out[65]) {
    out[0]=0;unsigned offset=0,total=0;
    do {
        DockPerfClockTableRequest request={clock,offset};DockPerfClockTableReply reply;
        if(R_FAILED(serviceDispatchInOut(service,DockPerfCommand_GetClockTable,request,reply)) ||
           reply.total>64 || reply.count>14 || reply.count>reply.total || offset>reply.total-reply.count ||
           (offset && reply.total!=total))return 1;
        total=reply.total;
        if(total && !reply.count)return 1;
        for(unsigned i=0;i<reply.count;i++)out[1+offset+i]=reply.hz[i];
        offset+=reply.count;
    }while(offset<total);
    return total+1;
}
