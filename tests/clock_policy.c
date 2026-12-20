#include "../backend/rewrite/clock_control.h"
#include <dockperf/clock_rates.h>
#include <assert.h>
#include <limits.h>
#include <string.h>
int main(void){
    DpCore c;dp_core_init(&c);
    assert(!c.settings.clock_control.owner);
    uint32_t range[]={306000000,1500000000};
    dp_clock_table(1,2,range,2,&c.clock_tables[1]);
    assert(c.clock_tables[1].count==13&&c.clock_tables[1].hz[12]==1389750000);
    uint32_t memory[]={1600000000,4266000000u};
    dp_clock_table(2,2,memory,2,&c.clock_tables[2]);
    assert(c.clock_tables[2].count==6&&c.clock_tables[2].hz[5]==4266000000u);
    memory[1]=3750000000u;dp_clock_table(2,2,memory,2,&c.clock_tables[2]);
    assert(c.clock_tables[2].hz[5]==3750000000u);
    memory[1]=3200000000u;dp_clock_table(2,2,memory,2,&c.clock_tables[2]);
    assert(c.clock_tables[2].count==5&&c.clock_tables[2].hz[4]==3200000000u);
    uint32_t discrete[]={1800000000,612000000,1389750000,612000000};
    dp_clock_table(1,1,discrete,4,&c.clock_tables[1]);
    assert(c.clock_tables[1].count==3&&c.clock_tables[1].hz[2]==1800000000);
    assert(dp_clock_nearest(&c.clock_tables[1],1800000000,UINT32_MAX)==1800000000);
    assert(dp_clock_nearest(&c.clock_tables[1],1800000000,816000000)==612000000);
    assert(dp_clock_cap(0,false,false,false,true)==1523200000);
    assert(dp_clock_cap(1,false,false,false,true)==612000000);
    assert(dp_clock_cap(1,false,false,false,false)==816000000);
    assert(dp_clock_cap(1,true,false,false,true)==UINT32_MAX);
    c.registered=true;c.registration.process_id=90;c.module_report.done_mask=1;
    c.settings.clock_control.owner=1;c.settings.defaults.mode=1;
    c.sample=(DpSample){.pid=90,.program=0x0400123400000000,.plugged=true,.power_known=true,
        .mode_known=true,.temperature=43000,.charge=80};dp_decide(&c);
    assert(dp_clock_eligible(&c));
    c.settings.clock_control.owner=0;assert(!dp_clock_eligible(&c));c.settings.clock_control.owner=1;
    c.sample.temperature=INT32_MIN;assert(!dp_clock_eligible(&c));
    c.sample.temperature=80000;dp_decide(&c);assert(!dp_clock_eligible(&c));
    c.sample.temperature=43000;dp_decide(&c);assert(dp_clock_eligible(&c));
    c.sample.plugged=false;c.sample.unplugged=true;dp_decide(&c);assert(!dp_clock_eligible(&c));
    c.settings.defaults.battery=1;dp_decide(&c);assert(dp_clock_eligible(&c));
    c.sample.unplugged=false;dp_decide(&c);assert(dp_clock_eligible(&c)); // weak USB: opted-in battery rules
    c.sample.unplugged=true;
    c.sample.charge=10;dp_decide(&c);assert(!dp_clock_eligible(&c));
    c.sample.charge=80;c.settings.defaults.mode=0;dp_decide(&c);assert(!dp_clock_eligible(&c));
    // Owner/limit settings persist transactionally; old files remain external.
    DpSettings s,t;dp_defaults(&s);s.clock_control=(DockPerfClockControl){1,1};
    s.defaults.gpu_hz=1389750000;s.defaults.mem_hz=4266000000u;
    FILE *file=tmpfile();assert(file&&dp_write(file,&s));rewind(file);dp_defaults(&t);
    assert(dp_parse(file,&t)&&!memcmp(&s,&t,sizeof(s)));fclose(file);
    file=tmpfile();assert(file);fputs("[global]\nclock_control=invalid\nuncapped_clocks=0\n",file);
    rewind(file);assert(dp_parse(file,&t)&&t.clock_control.owner==1&&t.clock_control.uncapped==1);fclose(file);
    puts("Clock policy passed: full GPU/conditional RAM tables, discrete rates, power/thermal gates and persisted owner selection");
}
