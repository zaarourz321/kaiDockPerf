#include "paint.h"
static const char *const sections[]={"Live status","Game library","Defaults","Module","Activity log","Diagnostics","Clocks"};
static void bar(const char *title,const char *keys){
    box(0,0,1280,720,0,BG);
    box(0,0,288,650,0,0x101c29);
    for(int j=0;j<3;j++) for(int i=0;i<30;i++)box(33+j*13+(29-i)/3,39+i,9,1,0,j==2?GOLD:MINT);
    label(89,67,193,33,WHITE,"DockPerf");
    label(35,142,220,15,DIM,"WORKSPACE");
    for(int i=0;i<7;i++){
        int y=166+52*i;
        bool active=i==app.menu_row;
        Ink fg=active?BG:DIM;
        if(active)box(20,y,248,56,12,MINT);
        icon(i,40,y+27,fg);
        label(84,y+36,181,22,fg,"%s",sections[i]);
    }
    box(34,553,218,1,0,LINE);
    label(35,591,228,18,WHITE,"DockPerf   /   3.3.2");
    label(35,621,230,16,DIM,"Switch 2     +     kaiHEN");
    label(330,77,637,38,WHITE,"%s",title);
    bool online=app.client.state==ClientOnline;
    Ink c=online?MINT:GOLD;
    box(1012,39,228,44,22,online?0x163832:0x392e24);
    box(1032,55,12,12,6,c);
    label(1058,67,177,18,c,"%s",online?"Backend online":app.client.state==ClientMismatch?"Read only":"Offline editing");
    box(0,650,1280,1,0,LINE);
    label(34,694,1104,19,WHITE,"%s",keys);
    label(1163,694,110,19,DIM,"+  Exit");
}
static void row(int y,bool on,const char *key,const char *val,Ink c){
    box(330,y,910,47,9,on?MINT:PANEL);
    label(350,y+31,550,20,on?BG:WHITE,"%s",key);
    label(919,y+31,306,19,on?BG:c,"%s",val);
}
static void clocks(int y,uint32_t cpu,uint32_t gpu,uint32_t mem){
    uint32_t hz[]={cpu,gpu,mem};
    const char *names[]={"CPU","GPU","MEMORY"};
    for(int i=0;i<3;i++){
        int x=330+308*i;
        char s[32]; if(y==374&&!app.clock_control.owner)snprintf(s,sizeof s,"External");else if(hz[i])rates_format(hz[i],s,sizeof s);else snprintf(s,sizeof s,"%s",y==374?"System":"Unknown");
        box(x,y,294,107,14,PANEL);
        label(x+21,y+34,200,16,DIM,"%s",names[i]);
        label(x+21,y+82,268,30,WHITE,"%s",s);
        for(int j=0;j<3;j++)box(x+236+j*11,y+33-6*j,7,9+j*6,2,i==0?MINT:i==1?0x86c1ff:GOLD);
    }
}
static void draw_menu(void){
    bar("Overview","Up / Down   Navigate        A   Open        X   Refresh data        Y   Edit defaults");
    landscape();
    label(362,170,435,18,MINT,"DEFAULT PROFILE");
    const char *m=mode_name(app.defaults.mode);
    char title[28]; snprintf(title,sizeof title,"%c%s",m[0]-32,m+1);
    label(359,242,505,56,WHITE,"%s",app.client.state==ClientMismatch?"Unavailable":title);
    label(363,290,510,20,WHITE,"Notifications   /   %s",app.defaults.notify?"On":"Off");
    label(363,325,494,17,DIM,"Clock control is external. Use SkyOC.");
    clocks(374,app.defaults.cpu_hz,app.defaults.gpu_hz,app.defaults.mem_hz);
    box(330,499,447,100,14,PANEL); box(793,499,447,100,14,PANEL);
    icon(1,355,548,MINT); icon(3,818,548,GOLD);
    label(402,536,348,16,DIM,"GAME LIBRARY");
    label(402,575,352,25,WHITE,"%u builds   /   %u installed",app.game_count,app.installed_count);
    label(866,536,340,16,DIM,"MODULE");
    label(866,575,357,25,WHITE,"%s",app.module.state==ModuleCurrent?"Current build":app.module.state==ModuleMissing?"Missing":app.module.backup?"Other build":"kaiHEN original");
}
static void draw_status(void){
    bar("Live status","B   Back        X   Reconnect        Y   Enable / disable mode control");
    DockPerfStatus s={0};
    if(!client_status(&app.client,&s)){
        label(330,175,910,23,GOLD,"Waiting for matched DockPerf backend...");
        label(330,218,902,19,DIM,"Reconnects automatically. Install the backend from this package.");
        return;
    }
    clocks(115,s.cpu_hz,s.gpu_hz,s.mem_hz);
    box(330,237,910,103,14,PANEL);
    label(351,269,600,16,DIM,"SOC TEMPERATURE");
    if(s.soc_mc!=INT32_MIN)label(351,316,600,31,s.flags&DockPerfStatus_Hot?RED:WHITE,"%.1f C",s.soc_mc/1000.);
    else label(351,316,600,28,DIM,"Waiting for sensor");
    DockPerfGlobal global={0};client_global(&app.client,&global);
    label(331,382,903,23,WHITE,"Mode control     %s",global.enabled?"Enabled":"Disabled (monitoring stays active)");
    label(331,427,903,23,WHITE,"Selected mode    %s",mode_name(s.mode));
    label(331,472,903,21,WHITE,"Power    %s",s.flags&DockPerfStatus_RealDocked?"In dock":
        s.flags&DockPerfStatus_Plugged?"Charger":s.flags&DockPerfStatus_Unplugged?"Battery":"Waiting for power status");
    label(331,517,903,21,WHITE,"Game module    %s",!(s.flags&DockPerfStatus_Running)?"No game running":
        !(s.flags&DockPerfStatus_Module)?"Not attached - install module, then relaunch game":
        s.flags&DockPerfStatus_Failed?"Hooks unavailable for this game":
        s.flags&DockPerfStatus_Live?"Ready for in-game changes":"Relaunch with the updated module");
    label(331,569,903,18,DIM,"Use the DockPerf overlay to change the active game while playing.");
}
static void scroll_to(int *top,int pos,int n){
    if(pos<*top)*top=pos;
    if(pos>=*top+n)*top=pos-n+1;
}
static void draw_games(void){
    if(catalog){
        bar("Title catalog","B / Y   Return to library       X   Change sort       L / R   Page       ZL / ZR   Jump 50");
        label(331,129,907,18,DIM,"Offline catalog   /   %s    /    %d of %d",by_id?"Title ID":"Name",cursor+1,TITLE_COUNT);
        scroll_to(&first_title,cursor,7);
        for(int i=first_title;i<first_title+7&&i<TITLE_COUNT;i++){
            char v[42];snprintf(v,sizeof v,"%016llX   %s",(unsigned long long)sorted[i]->id,sorted[i]->edition?"Base":"");
            row(149+(i-first_title)*53,i==cursor,sorted[i]->name,v,DIM);
        }
        label(331,553,906,18,WHITE,"%s",sorted[cursor]->name);
        label(331,590,906,16,DIM,"%s   /   Reference only. Open the game library to edit played builds.",sorted[cursor]->edition?"Edition base ID":"Application ID");
        return;
    }
    bar("Game library","Y   Title catalog        A   Edit        B   Back        X   Sort        L / R   Page        Up / Down   Select");
    const char *sort[]={"Recently played","Name","Most launches"};
    label(331,130,905,18,DIM,"%s     /     %d of %u",sort[order],app.game_count?app.game_row+1:0,app.game_count);
    if(!app.game_count)label(331,218,909,22,WHITE,"Launch a game with DockPerf running to see it here.");
    scroll_to(&app.game_top,app.game_row,8);
    for(int i=app.game_top;i<(int)app.game_count&&i<app.game_top+8;i++){
        Game *g=&app.games[indices[i]];
        DockPerfProfile p; DockPerfKey k=build_key(g);
        bool has=client_get_profile(&app.client,&k,&p);
        char name[GAME_NAME_SIZE],v[96];games_label(g,name,sizeof name);
        snprintf(v,sizeof v,"%u plays   /   %s%s",g->launches,has?(p.set_mask&DockPerfField_Mode?mode_name(p.mode):"custom"):"default",kaihen_ini_attaches(app.kaihen_ini,g->program_id)?"   + module":"");
        row(150+53*(i-app.game_top),i==app.game_row,name,v,has?MINT:DIM);
    }
    if(app.game_count)label(332,598,897,17,DIM,"Program   %016llX",(unsigned long long)app.games[indices[app.game_row]].program_id);
}
static void draw_editor(void){
    Editor *e=&app.editor;
    char name[GAME_NAME_SIZE]="Default profile";
    if(!e->is_default) games_label(&app.games[e->game],name,sizeof name);
    bar(name,"Left / Right   Change        A   Select        X   Undo all        Y   Save        B   Back");
    if(!e->is_default){
        Game *g=&app.games[e->game];char id[33];hex(g->build_id,DOCKPERF_BUILD_ID_SIZE,id);
        label(330,112,905,16,DIM,"%016llX    /    %s    /    %u launches",(unsigned long long)g->program_id,id,g->launches);
        DockPerfProfile p; DockPerfKey k=program_key(g->program_id);
        if(client_get_profile(&app.client,&k,&p))label(330,138,905,16,GOLD,"A program override exists. Build settings take priority.");
    }else label(330,123,907,19,DIM,"The minimum charge applies to all games with battery boost enabled.");
    const char *names[]={"Performance mode","Notifications","CPU clock","GPU clock","Memory clock","Boost on battery"};
    int i=0;
    for(;i<FieldCount;i++){
        if(!app.clock_control.owner && i>=FieldCpu&&i<=FieldMem){
            row(146+i*48,false,names[i],"External / SkyOC",DIM);
            continue;
        }
        bool inherited=e->value[i]<0;
        char v[36],val[64];field_text(i,inherited?profile_field(&app.defaults,i):e->value[i],v,sizeof v);
        snprintf(val,sizeof val,"<   %s%s   >",inherited?"Default / ":"",v);
        row(146+i*48,e->row==i,names[i],val,inherited?DIM:MINT);
    }
    if(e->is_default){
        char pct[32];
        snprintf(pct,sizeof pct,"<   %u%%   >",e->battery_min);
        row(146+i*48,e->row==i,"Minimum battery charge",e->battery_min?pct:"Needs backend v10",GOLD);i++;
    }else{
        row(146+i*48,e->row==i,"Load module",e->whitelist<0?"01 ID / monitor only":e->whitelist?"Yes":"No",GOLD);i++;
    }
    row(146+i*48,e->row==i,"Save profile",e->dirty?"Unsaved changes":"",GOLD);i++;
    if(e->exists)row(146+i*48,e->row==i,"Remove build override","Use fallback",RED);
    label(330,596,906,17,GOLD,"%s",e->row==FieldMode?"Handheld+ keeps the handheld layout and requests boosted performance.":e->is_default&&e->row==FieldCount?"Left / Right adjusts by 1%. Boost stops below this charge. Default 25%.":e->row==FieldBattery?"Docked and Handheld+ use the minimum charge set in Defaults.":e->is_default?"Select the clock owner in Clocks. System leaves a clock unchanged.":"Never enable the kaiHEN startup game. Shared hosts affect every game on them.");
}
static void draw_module(void){
    bar("Module & whitelist","A   Select / toggle        B   Back        L / R   Page        Up / Down   Select");
    char id[33],bundled[33];hex(app.module.build_id,16,id);hex(dockperf_module_start+0x40,16,bundled);
    label(330,113,909,17,DIM,"Installed   %s    /    Backup   %s",module_state_text(&app.module),app.module.backup?"Yes":"No");
    label(330,140,907,15,DIM,"Current   %s      Included   %s",app.module.state==ModuleMissing?"None":id,bundled);
    row(154,app.module_row==0,"Install DockPerf live module v3","",MINT);
    row(207,app.module_row==1,"Restore kaiHEN module","",MINT);
    static uint64_t ids[CANDIDATES_MAX];int count=whitelist_candidates(ids,CANDIDATES_MAX);
    int pos=app.module_row-2;
    if(!kaihen_ini_layeredfs(app.kaihen_ini))label(330,283,905,18,RED,"LayeredFS is disabled in kaihen.ini. Module switches cannot take effect until enabled.");
    else if(kaihen_ini_global_attach(app.kaihen_ini))label(330,283,905,18,GOLD,"Global attachment is on. These game switches override it. Keep the kaiHEN startup host off.");
    else label(330,283,905,17,GOLD,"Never add the kaiHEN startup game. A shared host affects all its games.    /    %d titles",count);
    scroll_to(&app.module_top,pos<0?0:pos,6);
    if(!count)label(330,353,902,22,DIM,"No Switch 2 games found.");
    for(int i=app.module_top;i<count&&i<app.module_top+6;i++){
        char name[80],v[64];program_label(ids[i],name,sizeof name);
        bool on=kaihen_ini_attaches(app.kaihen_ini,ids[i]);
        snprintf(v,sizeof v,"%016llX    %s",(unsigned long long)ids[i],on?"On":"Off");
        row(294+51*(i-app.module_top),pos==i,name,v,on?MINT:DIM);
    }
}
static void draw_log(void){
    bar("Activity log","Up / Down   Scroll        Left / Right   Pan        L / R   First / last        X   Reload        B   Back");
    label(331,125,900,17,DIM,"%u lines   /   Column %d    /    %s",app.log_count,app.log_left+1,LOG_PATH);
    if(!app.log_count)label(331,199,904,22,WHITE,"No log entries available.");
    for(int i=app.log_top;i<(int)app.log_count&&i<app.log_top+14;i++){
        char *s=app.log_lines[i]; int y=166+(i-app.log_top)*32;
        label(331,y,52,16,MINT,"%03d",i+1);
        label(386,y,855,18,WHITE,"%s",app.log_left<(int)strlen(s)?s+app.log_left:"");
    }
}
static void draw_capture(void){
    bar("Game diagnostics","A   Select        B   Back        Up / Down   Select");
    DockPerfCaptureStatus s;
    bool online=client_capture_status(&app.client,&s);
    static const char *const states[]={"Idle","Waiting for next game","Queued","Scanning modules",
        "Saving code","Completed","Failed","Cancelled"};
    label(331,136,905,22,WHITE,"Status    %s",!online?"Install backend v18":s.state<8?states[s.state]:"Unknown");
    label(331,176,905,18,DIM,"Game    %016llX    /    %.1f MiB saved    /    %u modules",
        (unsigned long long)s.program_id,s.copied/(1024.*1024.),s.modules);
    if(s.result) label(331,211,905,18,RED,"Capture error    0x%08X    /    Partial files retained",s.result);
    row(238,app.capture_row==0,"Capture running game","",MINT);
    row(295,app.capture_row==1,"Capture next game launch","Recommended",GOLD);
    row(352,app.capture_row==2,"Cancel capture","",DIM);
    label(331,420,905,19,WHITE,"Choose next launch, exit this NRO, then launch Zelda normally.");
    label(331,455,905,18,DIM,"The game's DockPerf module must be installed and enabled.");
    label(331,490,905,18,DIM,"Leave kaiHEN running. Return here later to check completion.");
    label(331,538,905,18,MINT,"Files: /kaihen/dumps/dockperf/");
    label(331,575,905,17,DIM,"Send the completed capture folder and dockperf.log. Code sections only.");
}
static void draw_clocks(void){
    bar("Clock selection","Left / Right   Change        A   Select / save        B   Back");
    const char *names[]={"Clock selection","Power limits","CPU target","GPU target","Memory target","Apply & save"};
    const uint32_t hz[]={app.clock_profile.cpu_hz,app.clock_profile.gpu_hz,app.clock_profile.mem_hz};
    for(int i=0;i<6;i++){
        char value[40];
        if(i==0)snprintf(value,sizeof(value),"%s",app.clock_draft.owner?"DockPerf":"SkyOC / External");
        else if(i==1)snprintf(value,sizeof(value),"%s",app.clock_draft.uncapped?"Full supported table":"SkyOC defaults");
        else if(i<5){if(app.clock_draft.owner)rates_format(hz[i-2],value,sizeof(value));else snprintf(value,sizeof(value),"External");}
        else value[0]=0;
        row(147+i*56,app.clocks_row==i,names[i],value,i==0?GOLD:MINT);
    }
    DockPerfClockStatus s={0};
    bool online=app.client.state==ClientOnline && app.client.backend_version>=21 &&
        R_SUCCEEDED(serviceDispatchOut(&app.client.backend,DockPerfCommand_GetClockStatus,s));
    label(331,524,905,18,WHITE,"Backend    %s    /    Result    0x%08X",!online?"Needs backend v21":s.backend==3?"OS launch boost":s.backend==2?"Via SkyOC":s.backend==1?"Direct clocks":"Idle / external",s.result);
    label(331,562,905,17,DIM,"Hardware tables determine available rates. Battery and temperature checks apply.");
    label(331,594,905,17,DIM,"SkyOC's own power limits still apply when it is running. Per-game clocks: Game library.");
}
static void draw(void){
    switch(app.screen){
        case ScreenMenu:draw_menu();break;
        case ScreenStatus:draw_status();break;
        case ScreenGames:draw_games();break;
        case ScreenEditor:draw_editor();break;
        case ScreenModule:draw_module();break;
        case ScreenLog:draw_log();break;
        case ScreenCapture:draw_capture();break;
        case ScreenClocks:draw_clocks();break;
    }
    if(app.message[0])label(330,632,910,17,GOLD,"%s",app.message);
    if(prompt){
        for(int y=0;y<720;y++)for(int x=0;x<1280;x++){
            Ink *p=canvas+y*pitch+x; *p=0xff000000|mix(*p,0,160);
        }
        box(250,246,780,224,20,PANEL);
        label(286,312,717,29,WHITE,"%s",prompt);
        label(286,361,710,18,DIM,"%s",app.screen==ScreenModule?"Check the selected entry before changing the SD card.":"This action discards unsaved changes.");
        label(286,427,703,21,MINT,"A   Confirm                 B   Cancel");
    }
}
