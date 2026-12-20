static void sort_games(void){
    for(int i=0;i<(int)app.game_count;i++){
        int j=i;
        while(order&&j>0){
            Game *a=&app.games[indices[j-1]],*b=&app.games[i];
            char left[GAME_NAME_SIZE],right[GAME_NAME_SIZE];
            games_label(a,left,sizeof left);games_label(b,right,sizeof right);
            if(order==1?strcasecmp(left,right)<=0:a->launches>=b->launches)break;
            indices[j]=indices[j-1];j--;
        }
        indices[j]=i;
    }
}
static void reconnect(void){
    client_close(&app.client);client_open(&app.client);
    reload();sort_games();
    app.game_row=app.game_top=app.module_row=app.module_top=samples=0;
    say("Refreshed game library, settings and backend connection.");
}
static void page(u64 down,int *value,int count,int size){
    if(!count)return;
    if(down&HidNpadButton_L)*value-=size;
    if(down&HidNpadButton_R)*value+=size;
    if(*value<0)*value=0;
    if(*value>=count)*value=count-1;
}
static bool quit;
static u64 pending;
static void confirm_action(const char *question,u64 action){
    prompt=question;pending=action;
}
static void handle(u64 down){
    if(!down)return;
    bool confirmed=prompt!=NULL;
    if(confirmed){
        if(down&HidNpadButton_B){prompt=NULL;return;}
        if(!(down&HidNpadButton_A))return;
        down=pending;prompt=NULL;
    }
    app.message[0]=0;
    Editor *e=&app.editor;
    if(app.screen==ScreenCapture && (down&HidNpadButton_A)){
        if(!confirmed){
            confirm_action(app.capture_row==2?"Cancel the capture?":"Save game code to the SD card?",HidNpadButton_A);
            return;
        }
        Result rc=app.capture_row==2?client_capture_cancel(&app.client):client_capture(&app.client,(uint32_t)app.capture_row);
        if(R_FAILED(rc))say("Capture request failed: 0x%08X. Needs backend v18 and an attached game.",(unsigned)rc);
        else say(app.capture_row==1?"Armed. Exit this NRO, then launch Zelda. Keep kaiHEN running.":
                 app.capture_row==0?"Capture queued. You can return to the game.":"Capture cancelled; partial files are retained.");
        return;
    }
    if(down&HidNpadButton_Plus){
        if(!confirmed&&app.screen==ScreenEditor&&e->dirty)confirm_action("Discard edits and exit?",HidNpadButton_Plus);
        else quit=true;
        return;
    }
    if((app.screen==ScreenMenu||app.screen==ScreenStatus)&&(down&HidNpadButton_X)){reconnect();return;}
    if(app.screen==ScreenMenu&&(down&HidNpadButton_Y)){app.menu_row=2;open_editor(-1);return;}
    if(app.screen==ScreenStatus&&(down&HidNpadButton_Y)){
        DockPerfGlobal global;
        if(client_global(&app.client,&global)){
            global.enabled=!global.enabled;
            Result rc=client_set_global(&app.client,&global);
            if(R_FAILED(rc))say("Could not change DockPerf: 0x%08X",(unsigned)rc);
            else say("Mode overrides %s. Monitoring remains available.",global.enabled?"enabled":"disabled");
        }else say("Backend unavailable. Press X to reconnect.");
        return;
    }
    if(app.screen==ScreenGames){
        if(catalog){
            if(down&(HidNpadButton_Y|HidNpadButton_B)){catalog=false;return;}
            if(down&HidNpadButton_X){by_id=!by_id;arrange(sorted[cursor]->id);}
            if(down&HidNpadButton_AnyUp)cursor=(cursor+TITLE_COUNT-1)%TITLE_COUNT;
            if(down&HidNpadButton_AnyDown)cursor=(cursor+1)%TITLE_COUNT;
            if(down&HidNpadButton_ZL)cursor-=50;
            if(down&HidNpadButton_ZR)cursor+=50;
            page(down,&cursor,TITLE_COUNT,7);
            return;
        }
        if(down&HidNpadButton_Y){
            arrange(app.game_count?app.games[indices[app.game_row]].program_id:0);
            catalog=true;return;
        }
        if((down&HidNpadButton_X)&&app.game_count){
            int old=indices[app.game_row];order=(order+1)%3;sort_games();
            for(int i=0;i<(int)app.game_count;i++)if(indices[i]==old)app.game_row=i;
            return;
        }
        page(down,&app.game_row,app.game_count,8);
    }
    if(app.screen==ScreenModule){
        static uint64_t ids[CANDIDATES_MAX];
        page(down,&app.module_row,2+whitelist_candidates(ids,CANDIDATES_MAX),6);
        if(down&HidNpadButton_A){
            if(!client_writable(&app.client)){say("Protocol mismatch. Read only.");return;}
            if(!confirmed){
                confirm_action(app.module_row==0?"Install the included module?":app.module_row==1?"Restore the original module?":"Change this program's whitelist entry?",HidNpadButton_A);return;
            }
        }
    }
    if(app.screen==ScreenEditor){
        if(down&HidNpadButton_B){
            if(e->dirty&&!confirmed){confirm_action("Discard unsaved changes?",HidNpadButton_B);return;}
            editor_input(HidNpadButton_B);return;
        }
        if(!client_writable(&app.client)){say("Protocol mismatch. Read only.");return;}
        if(down&HidNpadButton_X){int row=e->row;open_editor(e->game);e->row=row<editor_rows(e)?row:0;say("Restored saved values.");return;}
        if((down&HidNpadButton_Y)||((down&HidNpadButton_A)&&e->row==FieldCount+1)){
            if(e->whitelist!=e->whitelist_saved&&!confirmed){confirm_action("Save and change the whitelist?",HidNpadButton_Y);return;}
            save_editor();return;
        }
        if((down&HidNpadButton_A)&&e->row==FieldCount+2&&e->exists){
            if(!confirmed){confirm_action("Remove this build override?",HidNpadButton_A);return;}
            remove_exception();if(!e->exists)e->whitelist=e->whitelist_saved;return;
        }
        if(down&HidNpadButton_A)down=HidNpadButton_A;
    }
    if(app.screen==ScreenLog){
        if(down&HidNpadButton_L)app.log_top=app.log_left=0;
        if(down&HidNpadButton_R)app.log_top=app.log_count>14?(int)app.log_count-14:0;
    }
    input(down);
}
#ifndef HOST_PREVIEW
int main(void){
    Framebuffer fb;
    if(!stbtt_InitFont(&face,dock_font,0))return 1;
    if(R_FAILED(framebufferCreate(&fb,nwindowGetDefault(),1280,720,PIXEL_FORMAT_RGBA_8888,2)))return 1;
    if(R_FAILED(framebufferMakeLinear(&fb))){framebufferClose(&fb);return 1;}
    padConfigureInput(1,HidNpadStyleSet_NpadStandard);
    PadState pad;padInitializeDefault(&pad);
    client_open(&app.client);reload();sort_games();
    u64 last=0;bool first=true;
    while(appletMainLoop()){
        padUpdate(&pad);u64 down=padGetButtonsDown(&pad);
        handle(down);if(quit)break;
        u64 now=armGetSystemTick();
        if(first||down||((app.screen==ScreenStatus||app.screen==ScreenCapture||app.screen==ScreenClocks)&&now-last>=armGetSystemTickFreq())){
            u32 bytes=0;canvas=(Ink*)framebufferBegin(&fb,&bytes);
            if(!canvas)break;
            pitch=bytes/4;draw();framebufferEnd(&fb);
            last=now;first=false;
        }
        svcSleepThread(16000000LL);
    }
    client_close(&app.client);free(app.kaihen_ini);framebufferClose(&fb);
    return 0;
}
#endif
