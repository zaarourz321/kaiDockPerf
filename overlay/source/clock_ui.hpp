#pragma once
#include <dockperf/clock_client.h>
class ClockSettings final:public tsl::Gui {
    Service service{};DockPerfClockControl control{};dp::Editor editor{};
    uint32_t rates[3][65]{};unsigned count[3]{1,1,1};
    Item *owner{},*limits{},*target[3]{},*save{},*backend{};
    bool online=false;uint64_t last=0;
    std::string message="Needs DockPerf backend v21";
    void render(){
        owner->setValue(control.owner?"DockPerf":"SkyOC / External");
        limits->setValue(control.uncapped?"Full table":"SkyOC defaults");
        for(unsigned i=0;i<3;i++){
            char value[40];rates_format(editor.value(i+2),value,sizeof(value));
            std::string text=control.owner?value:"External";
            if(control.owner && editor.draft.key.kind && !(editor.draft.set_mask&(4u<<i)))text="~ "+text;
            target[i]->setValue(text);
        }
    }
    void cycle(unsigned i){
        if(!online||!control.owner)return;
        unsigned bit=4u<<i,pos=0;
        if(editor.draft.set_mask&bit){
            while(pos<count[i]&&rates[i][pos]!=dp::get(editor.draft,i+2))pos++;
            if(++pos>=count[i]){
                if(editor.draft.key.kind){editor.draft.set_mask&=~bit;dp::put(editor.draft,i+2,0);render();return;}
                pos=0;
            }
        }
        editor.draft.set_mask|=bit;dp::put(editor.draft,i+2,rates[i][pos]);render();
    }
    void apply(){
        if(!online)return;
        DockPerfStatus current{};
        Result rc=serviceDispatchOut(&service,DockPerfCommand_GetStatus,current);
        if(R_SUCCEEDED(rc)&&editor.draft.key.kind==DockPerfKey_Build &&
            std::memcmp(editor.draft.key.key,current.build_id,16)){
            message="Game changed; reopen clock settings";return;
        }
        if(R_SUCCEEDED(rc)&&editor.draft.key.kind==DockPerfKey_Program){
            uint64_t program=0;std::memcpy(&program,editor.draft.key.key,8);
            if(program!=current.program_id){message="Game changed; reopen clock settings";return;}
        }
        DockPerfClockProfile request{editor.draft,control};
        if(R_SUCCEEDED(rc))rc=serviceDispatchIn(&service,DockPerfCommand_SaveClockProfile,request);
        char text[96];
        if(R_FAILED(rc))std::snprintf(text,sizeof(text),"Save failed: %08X",unsigned(rc));
        else std::snprintf(text,sizeof(text),"Saved. SkyOC's limits apply when present.");
        message=text;
    }
  public:
    explicit ClockSettings(DockPerfKey key){editor.draft.key=key;}
    ~ClockSettings()override{if(serviceIsActive(&service))serviceClose(&service);}
    tsl::elm::Element *createUI()override{
        auto *frame=new tsl::elm::OverlayFrame("DockPerf","Clock selection");auto *list=new tsl::elm::List();
        auto add=[list](const char *name,skin::Icon icon){auto *item=new Item(name,icon);list->addItem(item);return item;};
        list->addItem(new tsl::elm::CustomDrawer([this](tsl::gfx::Renderer *r,int x,int y,int w,int){
            r->drawString(message,false,x+4,y+24,16,skin::peach,w-8);
        }),44);
        owner=add("Clock selection",skin::Chip);
        owner->setClickListener([this](u64 k){if(!(k&HidNpadButton_A)||!online)return false;control.owner=!control.owner;render();return true;});
        limits=add("Power limits",skin::Cell);
        limits->setClickListener([this](u64 k){if(!(k&HidNpadButton_A)||!online)return false;control.uncapped=!control.uncapped;render();return true;});
        const char *names[]={"CPU target","GPU target","Memory target"};
        for(unsigned i=0;i<3;i++){
            target[i]=add(names[i],skin::Chip);
            target[i]->setClickListener([this,i](u64 k){if(!(k&HidNpadButton_A))return false;cycle(i);return true;});
        }
        save=add("Apply & save",skin::Tick);
        save->setClickListener([this](u64 k){if(!(k&HidNpadButton_A))return false;apply();return true;});
        backend=add("Backend",skin::Data);
        uint32_t version=0;Result rc=dockperfConnect(&service,&version);
        if(R_SUCCEEDED(rc)&&version>=21){
            rc=serviceDispatchOut(&service,DockPerfCommand_GetClockControl,control);
            if(R_SUCCEEDED(rc)){
                DockPerfKey key{};
                rc=serviceDispatchInOut(&service,DockPerfCommand_GetProfile,key,editor.base);
                if(R_SUCCEEDED(rc)){
                    auto selected=editor.draft.key;
                    DockPerfProfile p{};rc=serviceDispatchInOut(&service,DockPerfCommand_GetProfile,selected,p);
                    if(rc==MAKERESULT(Module_Libnx,LibnxError_NotFound)){p.key=selected;rc=0;}
                    editor.draft=p;
                    DockPerfStatus current{};
                    if(selected.kind==DockPerfKey_Build && R_SUCCEEDED(serviceDispatchOut(&service,DockPerfCommand_GetStatus,current))){
                        auto program=dp::key(current,false);
                        serviceDispatchInOut(&service,DockPerfCommand_GetProfile,program,editor.program);
                    }
                    for(unsigned i=0;i<3;i++)count[i]=dockperfClockRates(&service,i,rates[i]);
                    online=R_SUCCEEDED(rc);if(online)message="A: cycle rate; ~ inherits profile. Apply to save.";
                }
            }
        }
        render();frame->setContent(list);return frame;
    }
    void update()override{
        uint64_t now=armTicksToNs(armGetSystemTick())/1000000;
        if(!online||now-last<1000)return;
        last=now;
        DockPerfClockStatus status{};
        Result rc=serviceDispatchOut(&service,DockPerfCommand_GetClockStatus,status);
        char text[48];
        if(R_FAILED(rc)||status.result)std::snprintf(text,sizeof(text),"Error %08X",unsigned(R_FAILED(rc)?rc:status.result));
        else std::snprintf(text,sizeof(text),"%s",status.backend==3?"OS launch boost":status.backend==2?"Via SkyOC":status.backend==1?"Direct clocks":"Idle / external");
        backend->setValue(text);
    }
};
