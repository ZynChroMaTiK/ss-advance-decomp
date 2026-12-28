/* The menu keeps the sealed ZIP. The checked owner takes its own copy.
 * The single-player game remains parked for the entire co-op session. */
typedef struct CoopAdmission {
    App *app;SsaCoopLobby *lobby;SsaCoopLobbyConfig config;uint64_t polled;
} CoopAdmission;
static int coop_same_config(const SsaCoopLobbyConfig *a,const SsaCoopLobbyConfig *b){
    return a->players==b->players && a->maps==b->maps && a->friendly_fire==b->friendly_fire &&
        !memcmp(a->identity,b->identity,32);
}
static CoopAdmission coop_admission(App *a){
    CoopAdmission c={0};c.app=a;c.lobby=a->coop.lobby;
    if(c.lobby)c.config=ssa_coop_lobby_info(c.lobby).config;return c;
}
/* Admission is synchronous; service only this socket, never reenter menu or
 * gameplay ownership. Changed host content cancels the unpublished result. */
static int coop_admission_continue(void *context){
    CoopAdmission *c=context;if(!c->lobby)return 1;
    if(c->app->coop.lobby!=c->lobby)return 0;
    uint64_t now=GetTickCount64();
    if(c->polled && now-c->polled<10)return 1;
    c->polled=now;if(ssa_coop_lobby_poll(c->lobby,now)!=0)return 0;
    SsaCoopLobbyInfo info=ssa_coop_lobby_info(c->lobby);
    return info.state==SSA_COOP_LOBBY_WAITING && coop_same_config(&c->config,&info.config);
}
static int coop_adopt(App *a,uint8_t *bytes,size_t size,const SsaCoopPreview *preview){
    if(a->coop.lobby){SsaCoopLobbyInfo info=ssa_coop_lobby_info(a->coop.lobby);
        if(info.state!=SSA_COOP_LOBBY_WAITING || (info.host && !info.sealing) || !info.config.players || preview->player_count!=info.config.players ||
           memcmp(preview->identity,info.config.identity,32))return 0;}
    memcpy(a->coop.serious_key,preview->original?ssa_advance_progress_key:preview->campaign.identity,32);
    a->coop.serious_levels=preview->campaign.count;a->coop.serious_revision=preview->balance_revision;a->coop.serious_difficulty=preview->difficulty;
    SsaCoopLobbyConfig *selected=&a->coop.selected;
    memset(selected,0,sizeof *selected);memcpy(selected->identity,preview->identity,32);
    selected->players=preview->player_count;selected->maps=preview->campaign.count;
    snprintf(selected->title,sizeof selected->title,"%s",preview->campaign.title);
    for(char *p=selected->title;*p;++p)if((unsigned char)*p<32 || (unsigned char)*p>126)*p='?';
    SsaCoopSetup *c=&a->menu->coop;c->maps=selected->maps;c->players=selected->players;c->map=preview->start_map;c->rules=preview->rules;c->difficulty=preview->difficulty;
    if(a->coop.lobby){SsaCoopLobbyInfo info=ssa_coop_lobby_info(a->coop.lobby);c->players=info.max_players;c->min_players=info.min_players;}
    if(!c->slot || c->slot>=c->players)c->slot=1;
    snprintf(c->title,sizeof c->title,"%s",selected->title);
    free(a->coop.package);a->coop.package=bytes;a->coop.size=size;a->coop.launch_map=preview->start_map;return 1;
}
static int coop_roster_package(App *a,unsigned roster,SsaCoopPreview *result,uint8_t **bytes,size_t *size){
    SsaCoopPreview *source=calloc(1,sizeof *source);uint8_t identity[32];int ok=0;
    CoopAdmission admission=coop_admission(a);SsaLoadControl control={coop_admission_continue,&admission};
    if(!source)return 0;
    if(a->coop.package && ssa_coop_preview_load_controlled(source,a->coop.package,a->coop.size,&control)==1 &&
       ssa_coop_preview_roster(source,roster,identity,bytes,size)==1 &&
       ssa_coop_preview_load_controlled(result,*bytes,*size,&control)==1 && !memcmp(result->identity,identity,32) && ssa_load_continue(&control))ok=1;
    ssa_coop_preview_free(source);free(source);return ok;
}
static int coop_roster_match(App *a,const SsaCoopLobbyInfo *info){
    SsaCoopPreview *preview=calloc(1,sizeof *preview);uint8_t *bytes=NULL;size_t size=0;int ok=0;
    if(!preview)return 0;
    if(coop_roster_package(a,info->launch_roster,preview,&bytes,&size) &&
       !memcmp(preview->identity,info->config.identity,32) && coop_adopt(a,bytes,size,preview)){bytes=NULL;ok=1;}
    ssa_coop_preview_free(preview);free(preview);free(bytes);return ok;
}
static int coop_select(App *a,const wchar_t *path){
    FILE *f=_wfopen(path,L"rb");
    uint8_t *bytes=NULL;
    SsaCoopPreview *preview=NULL;
    long length;
    int result=0;
    if(!f || fseek(f,0,SEEK_END) || (length=ftell(f))<22 ||
       (size_t)length>65u*1024u*1024u+SSA_SOUND_BANK_MAX+SSA_MUSIC_BANK_LIMIT ||
       fseek(f,0,SEEK_SET))goto done;
    bytes=malloc((size_t)length);preview=calloc(1,sizeof *preview);
    if(!bytes || !preview || fread(bytes,1,(size_t)length,f)!=(size_t)length ||
       fgetc(f)!=EOF || ferror(f) || ssa_coop_preview_load(preview,bytes,(size_t)length)!=1)goto done;
    if(!coop_adopt(a,bytes,(size_t)length,preview))goto done;bytes=NULL;
    result=1;
done:
    if(f)fclose(f);
    if(preview){ssa_coop_preview_free(preview);free(preview);}
    free(bytes);return result;
}
static int coop_lobby_cancel(App *a,const char *error){
    ssa_coop_lobby_close(a->coop.lobby);a->coop.lobby=NULL;
    ssa_arena_close(a->arena);a->arena=NULL;a->arena_menu_session=0;
    a->coop.launch_fade=0;multiplayer_countdown_status(a,0);
    SsaMenu *m=a->menu;m->page=m->draw_page=SSA_MENU_MULTIPLAYER;m->selection=0;
    m->net_action=0;m->net_can_start=m->net_roster_count=m->net_connected=0;
    snprintf(m->net_status,sizeof m->net_status,"%s",error?error:"");
    a->reload_clock_reset=1;return 1;
}
static int coop_lobby_join(App *a){
    SsaMenu *m=a->menu;
    if(a->coop.lobby || a->coop.owner)return 1;
    a->coop.match_attempted=0;
    a->coop.lobby=ssa_coop_lobby_join(m->multiplayer.address,(uint16_t)atoi(m->multiplayer.port),
                                    m->multiplayer.name,m->multiplayer.color,GetTickCount64());
    return a->coop.lobby!=NULL;
}
static int coop_owner_begin(App *a,uint64_t now){
    CoopFrontend *c=&a->coop;
    release(a);
    c->error=NULL;c->vote=c->confirm_leave=c->leave=c->playing=c->dead=0;
    c->progress_at=now;c->next_draw=0;c->score_keys=c->pause_pressed=0;
    if(c->pause)c->pause->loaded=0;
    if(!a->netricsa)a->netricsa=calloc(1,sizeof *a->netricsa);
    else memset(a->netricsa,0,sizeof *a->netricsa);
    SsaNetricsaData data={0};data.weapon_entries=1;
    if(!a->netricsa || ssa_netricsa_init(a->netricsa,a->rom,a->rom_size,a->language,&data)!=1)return 0;
    if(ssa_coop_checked_controls(c->owner,(int32_t)((64*(a->settings.mouse_sensitivity+1)+5)/10))!=1 ||
       ssa_coop_checked_info(c->owner,&c->info)!=1){c->error="Could not initialize controls.";return 1;}
    (void)ssa_coop_checked_focus(c->owner,0);
    (void)ssa_coop_checked_aim_mode(c->owner,!a->original_renderer);
    if(ssa_win32_audio_active(&a->audio) && !a->audio.mixer.muted){
        ssa_win32_audio_toggle_mute(&a->audio);c->menu_muted=1;
    }
    c->silent=!a->mute && (!ssa_win32_audio_active(&a->audio) || !c->menu_muted);
    if(c->menu_muted && !a->mute){
        /* Keep 120ms queued: rendering runs on this owner thread and can take
         * longer than the old three10ms blocks at native resolution. */
        if(ssa_coop_checked_audio_open_buffered(c->owner,c->info.current.generation,0,48000,100,NULL,SSA_COOP_AUDIO_BUFFER_LIMIT)!=1 ||
           ssa_coop_checked_audio_levels(c->owner,a->no_music?0:a->settings.music_volume,a->settings.sound_volume)!=1){
            (void)ssa_coop_checked_audio_close(c->owner);c->silent=1;
        }
    }
    a->menu_pressed=a->menu_held_keys=0;
    return 1;
}
static int coop_lobby_service(App *a,uint64_t now){
    CoopFrontend *c=&a->coop;SsaMenu *m=a->menu;
    int result=ssa_coop_lobby_poll(c->lobby,now);
    SsaCoopLobbyInfo info=ssa_coop_lobby_info(c->lobby);
    if(!info.config.players && a->arena && ssa_arena_info(a->arena).connected){
        ssa_coop_lobby_close(c->lobby);c->lobby=NULL;return 1;
    }
    if(result<0){
        if(a->arena){ssa_coop_lobby_close(c->lobby);c->lobby=NULL;return 1;}
        return coop_lobby_cancel(a,"Co-op lobby disconnected. Join again.");
    }
    if(!info.config.players)return 1;
    if(a->arena){ssa_arena_close(a->arena);a->arena=NULL;a->arena_menu_session=0;}
    if(m->page!=SSA_MENU_COOP_LOBBY){m->page=m->draw_page=SSA_MENU_COOP_LOBBY;m->selection=info.host?1:0;}
    m->net_host=info.host;m->net_connected=info.connected;m->net_can_start=info.can_start && !info.sealing;
    m->coop.players=info.max_players;m->coop.min_players=info.min_players;m->coop.maps=info.config.maps;m->coop.friendly_fire=info.config.friendly_fire;
    m->coop.join=!info.host;m->coop.slot=info.local;
    memcpy(m->coop.title,info.config.title,sizeof m->coop.title);
    m->coop_content_ready=c->package && !memcmp(c->selected.identity,info.config.identity,32);
    if(!info.host && !m->coop_content_ready && (info.sealing?c->match_attempted!=2:!c->match_attempted)){
        c->match_attempted=info.sealing?2:1;
        m->coop_content_ready=info.sealing?coop_roster_match(a,&info):coop_catalog_match(a,&info.config);
        /* Admission callbacks may have received newer lobby messages. */
        now=GetTickCount64();result=ssa_coop_lobby_poll(c->lobby,now);
        SsaCoopLobbyInfo fresh=ssa_coop_lobby_info(c->lobby);
        if(result<0)return coop_lobby_cancel(a,"Co-op lobby disconnected. Join again.");
        if(!coop_same_config(&info.config,&fresh.config)){
            c->match_attempted=0;m->coop_content_ready=0;return 1;
        }
        info=fresh;
    }
    if(result!=1 && m->coop_content_ready)(void)ssa_coop_lobby_content(c->lobby,c->selected.identity);
    m->net_roster_count=0;
    for(unsigned slot=0;slot<info.config.players;++slot)if(info.roster&(1u<<slot)){
        unsigned row=m->net_roster_count++;
        snprintf(m->net_names[row],SSA_PLAYER_NAME_BYTES,"%s",info.names[slot]);m->net_colors[row]=info.colors[slot];
    }
    multiplayer_countdown_status(a,info.countdown);
    if(info.countdown==1 && !c->launch_fade){c->launch_fade=1;c->launch_at=now;}
    if(c->launch_fade==1)c->launch_gain=ssa_transition_gain(
        ssa_transition_elapsed(c->launch_at,now,SSA_SESSION_FADE_MS)*SSA_SESSION_FADE_SCALE/SSA_SESSION_FADE_MS,SSA_SESSION_FADE_SCALE,0);
    if(info.countdown){m->net_can_start=0;}
    else if(!m->coop_content_ready)snprintf(m->net_status,sizeof m->net_status,"%s",info.sealing?
        "Could not verify starting players. Cancel and rejoin.":"Matching campaign not loaded. Enable it, then rejoin.");
    else if(info.sealing)snprintf(m->net_status,sizeof m->net_status,"Checking the %u-player starting roster...",info.connected);
    else if(info.connected<info.min_players)snprintf(m->net_status,sizeof m->net_status,"Waiting for at least %u players.",info.min_players);
    else if(info.ready!=info.roster)snprintf(m->net_status,sizeof m->net_status,"Waiting for all connected campaign files.");
    else m->net_status[0]=0;
    if(result==1){
        SsaCoopConnectionConfig cfg={c->package,c->size,a->rom,a->rom_size,c->launch_map,info.local,info.config.friendly_fire};
        if(!m->coop_content_ready || ssa_coop_checked_open_lobby(&c->owner,&cfg,c->lobby,now,NULL)!=1)
            return coop_lobby_cancel(a,"Could not load co-op. Create a new lobby.");
        ++a->achievement_generation; /* A session, not a network respawn generation. */
        memcpy(c->names,info.names,sizeof c->names);memcpy(c->colors,info.colors,sizeof c->colors);
        ssa_coop_lobby_close(c->lobby);c->lobby=NULL;
        c->launch_fade=2;c->launch_at=0;c->launch_gain=0;
        multiplayer_countdown_status(a,0);
        return coop_owner_begin(a,now);
    }
    return 1;
}
static int coop_lobby_action(App *a,unsigned action){
    a->menu->net_action=0;
    if(action==SSA_MENU_NET_CANCEL)return coop_lobby_cancel(a,NULL);
    uint64_t now=GetTickCount64();
    if(!coop_lobby_service(a,now))return 0;
    if(a->coop.lobby){SsaCoopLobbyInfo info=ssa_coop_lobby_info(a->coop.lobby);
        if(info.host && info.can_start && !info.sealing && info.connected<info.config.players){
            SsaCoopPreview *preview=calloc(1,sizeof *preview);uint8_t *bytes=NULL;size_t size=0;int sealed=0;
            if(preview && coop_roster_package(a,info.roster,preview,&bytes,&size)){
                sealed=ssa_coop_lobby_finalize(a->coop.lobby,info.roster,preview->identity);
                if(sealed==1){if(coop_adopt(a,bytes,size,preview))bytes=NULL;else sealed=-1;}}
            if(preview){ssa_coop_preview_free(preview);free(preview);}free(bytes);
            if(sealed<0)return coop_lobby_cancel(a,"Could not seal co-op roster. Create a new lobby.");
            if(!sealed){strcpy(a->menu->net_status,"Could not prepare the current player roster.");return 1;}
            return coop_lobby_service(a,GetTickCount64());
        }
    }
    if(a->coop.lobby && ssa_coop_lobby_start(a->coop.lobby)==1)return coop_lobby_service(a,GetTickCount64());
    return 1;
}
static int coop_menu_action(App *a){
    SsaMenu *m=a->menu;SsaCoopSetup *s=&m->coop;CoopFrontend *c=&a->coop;
    unsigned action=m->net_action;m->net_action=0;
    if(c->owner || (m->page!=SSA_MENU_COOP && m->page!=SSA_MENU_COOP_LOBBY))return 1;
    if(c->lobby || a->arena || action!=SSA_MENU_COOP_READY)return 1;
    if(!coop_catalog_prepare(a,s->campaign,s->players,s->map))return 1;
    SsaMultiplayerConfig endpoint=m->multiplayer;memcpy(endpoint.port,s->port,sizeof endpoint.port);
    /* Hosting does not use a previously edited Join address. */
    strcpy(endpoint.address,"127.0.0.1");
    if(!ssa_multiplayer_valid(&endpoint)){strcpy(m->net_status,"Check UDP port.");return 1;}
    SsaCoopLobbyConfig config=c->selected;config.friendly_fire=s->friendly_fire;
    c->lobby=ssa_coop_lobby_host_range((uint16_t)atoi(s->port),&config,s->min_players,endpoint.name,endpoint.color,GetTickCount64());
    if(!c->lobby){strcpy(m->net_status,"Could not open co-op UDP port.");return 1;}
    if(ssa_coop_lobby_countdown(c->lobby,SSA_SESSION_COUNTDOWN_SECONDS)!=1)
        return coop_lobby_cancel(a,"Could not initialize co-op countdown.");
    c->launch_fade=0;multiplayer_countdown_status(a,0);
    memcpy(m->multiplayer.port,s->port,sizeof s->port);
    m->page=m->draw_page=SSA_MENU_COOP_LOBBY;m->selection=1;
    return coop_lobby_service(a,GetTickCount64());
}
static int coop_return(App *a){
    CoopFrontend *c=&a->coop;
    release(a);
    if(ssa_coop_checked_close(&c->owner)!=1){
        c->leave=0;c->error="Audio still busy. Press Esc to retry.";return 1;
    }
    if(c->menu_muted){ssa_win32_audio_toggle_mute(&a->audio);c->menu_muted=0;}
    c->launch_fade=0;multiplayer_countdown_status(a,0);
    c->confirm_leave=c->score_keys=c->pause_pressed=0;
    memset(c->names,0,sizeof c->names);if(c->pause){c->pause->loaded=0;c->pause->game=NULL;}
    a->menu_pressed=a->menu_held_keys=0;a->menu->net_status[0]=0;
    a->menu->page=a->menu->draw_page=SSA_MENU_MULTIPLAYER;
    a->menu->selection=0;a->menu->net_edit_page=~0u;
    a->reload_clock_reset=1;
    if(!render(a))return 0;
    InvalidateRect(a->window,NULL,FALSE);return 1;
}
static int coop_deciding(unsigned state){
    return state==SSA_CHECKED_EXIT || state==SSA_CHECKED_FATAL;
}
static int coop_input(App *a,UINT msg,WPARAM wp,LPARAM lp){
    CoopFrontend *c=&a->coop;
    if(c->confirm_leave && c->pause && c->pause->loaded && (msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN)){
        RECT bounds;int x,y,ix=(short)LOWORD(lp),iy=(short)HIWORD(lp);
        if(GetClientRect(a->window,&bounds) && ssa_ui_pointer(bounds.right,bounds.bottom,
            (int)a->screen_width,(int)a->screen_height,ix,iy,&x,&y) &&
           ssa_ui_pointer((int)a->screen_width,(int)a->screen_height,240,160,x,y,&ix,&iy))
            c->pause_pressed|=ssa_intermission_pointer(c->pause,ix,iy,msg==WM_LBUTTONDOWN);
        return 1;
    }
    if(msg==WM_MOUSEWHEEL){
        if(a->captured && c->playing && !c->confirm_leave && !c->dead && !coop_deciding(c->info.state)){
            int steps=ssa_weapon_wheel_steps(&a->wheel_remainder,(short)HIWORD(wp));
            if(steps)(void)ssa_coop_checked_cycle_weapon(c->owner,-steps);
        }else a->wheel_remainder=0;
        return 1;
    }
    if(msg==WM_MOUSEMOVE || msg==WM_CHAR || msg==WM_RBUTTONDOWN || msg==WM_RBUTTONUP)return 1;
    if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONUP){
        if(c->playing && !c->confirm_leave)(void)ssa_coop_checked_button(c->owner,1,msg==WM_LBUTTONDOWN);
        return 1;
    }
    if(msg!=WM_KEYDOWN && msg!=WM_KEYUP)return 0;
    int down=msg==WM_KEYDOWN,repeat=(lp&0x40000000)!=0;
    /* Release held lists even while a transition/vote owns key-down actions. */
    if(!down && (wp==VK_TAB || wp=='N')){c->score_keys&=~(wp==VK_TAB?1u:2u);return 1;}
    if((wp==VK_TAB || wp=='N') && !c->confirm_leave && !coop_deciding(c->info.state)){
        unsigned bit=wp==VK_TAB?1:2;if(down && c->playing)c->score_keys|=bit;else c->score_keys&=~bit;return 1;
    }
    if(down && !repeat){
        if(c->error || c->info.state==SSA_CHECKED_COMPLETE){
            if(wp==VK_ESCAPE || wp==VK_RETURN)c->leave=1;
            return 1;
        }
        if(c->confirm_leave){
            if(c->pause && c->pause->loaded){
                if(wp==VK_UP || wp=='W')c->pause_pressed|=0x400000;
                else if(wp==VK_DOWN || wp=='S')c->pause_pressed|=0x800000;
                else if(wp==VK_RETURN || wp==VK_SPACE)c->pause_pressed|=0x10000;
                else if(wp==VK_ESCAPE || wp=='P'){
                    c->pause->pause.selection=c->pause->pause.selection>=2?3:0;c->pause_pressed|=0x10000;
                }
            }
            return 1;
        }
        if(wp==VK_ESCAPE || wp=='P'){
            if(!c->playing && !coop_deciding(c->info.state))c->leave=1;
            else{session_end_reveal(a);c->confirm_leave=1;c->score_keys=c->pause_pressed=0;if(c->pause)c->pause->loaded=0;
                release(a);(void)ssa_coop_checked_overlay(c->owner,1);}
            return 1;
        }
        if(coop_deciding(c->info.state) && !c->info.voted && !c->vote){
            if(wp==VK_RETURN)c->vote=1;
            if(wp=='N')c->vote=2;
            return 1;
        }
    }
    if(c->playing && !c->confirm_leave && wp<128)(void)ssa_coop_checked_key(c->owner,(int)wp,down,repeat);
    return 1;
}
static const char *coop_failure(const SsaCoopCheckedInfo *i){
    if(i->state==SSA_CHECKED_DIVERGED || i->failure==SSA_CHECKED_DRIFT)return "Game states disagree. Session stopped.";
    if(i->state==SSA_CHECKED_EXHAUSTED)return "Session limit reached.";
    if(i->failure==SSA_CHECKED_TIMEOUT || i->admission.failure==SSA_COOP_AGREEMENT_TIMEOUT)return "Peer timed out. Check address and port.";
    if(i->admission.failure==SSA_COOP_AGREEMENT_SLOT)return "Slot unavailable. Pick a different slot.";
    if(i->admission.failure==SSA_COOP_AGREEMENT_CONTENT)return "Check campaign, ROM and Friendly fire.";
    if(i->failure==SSA_CHECKED_PROTOCOL || i->admission.failure==SSA_COOP_AGREEMENT_PROTOCOL)return "Incompatible co-op peer.";
    if(i->failure==SSA_CHECKED_NETWORK)return "Player left or connection lost.";
    return "Co-op session stopped.";
}
static void coop_overlay(const App *a,HDC dc,int w,int h){
    const CoopFrontend *c=&a->coop;const SsaCoopCheckedInfo *i=&c->info;
    char message[384];
    int compact=0;
    if(c->error)snprintf(message,sizeof message,"%s\nEsc to return to setup",c->error);
    else if(i->state==SSA_CHECKED_COMPLETE)strcpy(message,"Campaign complete\nEnter to return to setup");
    else if(c->confirm_leave)return; /* Shared HUD-aware pause is already composed. */
    else if(coop_deciding(i->state)){
        const char *action=i->state==SSA_CHECKED_FATAL?"Team wiped. Retry this map?":
            i->current.map+1==a->menu->coop.maps?"Finish the campaign?":"Continue to the next map?";
        snprintf(message,sizeof message,"%s\n%s\n%s",action,
            i->voted?"Waiting for all players...":"Enter to accept     N to decline     Esc to leave",
            i->rejected?"Previous vote declined or load failed.":"Every player must agree.");
    }else if(!c->playing){
        snprintf(message,sizeof message,"%s   |   Slot %u   |   UDP %s\n%u / %u matched   |   Friendly fire %s\n%s    Esc to cancel",
            a->menu->coop.join?"Joining":"Hosting",i->current.observer,a->menu->coop.port,
            i->admission.matched,i->current.players,i->current.friendly_fire?"on":"off",
            i->state==SSA_CHECKED_ADMITTING?"Waiting for players...":"Checking game state...");
    }else{
        compact=1;
        if(GetTickCount64()>c->progress_at+1500)strcpy(message,"Waiting for players...    Esc to leave");
        else if(c->score_keys)return;
        else if(c->dead)strcpy(message,"Press R to request respawn when ready");
        else if(c->silent)strcpy(message,"Audio unavailable");
        else return;
    }
    int size=h/28;if(size>w/34)size=w/34;if(size<10)size=10;
    HFONT font=CreateFontW(-size,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    HGDIOBJ old=font?SelectObject(dc,font):NULL;
    RECT panel={0,compact?0:h/2-3*size,w,compact?2*size:h/2+3*size};
    FillRect(dc,&panel,(HBRUSH)GetStockObject(BLACK_BRUSH));
    panel.top+=compact?size/3:size;
    SetTextColor(dc,RGB(255,225,145));DrawTextA(dc,message,-1,&panel,DT_CENTER|DT_NOPREFIX|DT_WORDBREAK);
    if(font){SelectObject(dc,old);DeleteObject(font);}
}
/* Only the draw callback borrows the active game. Keep the last completed
 * pixels for WM_PAINT, including after a map transition frees the old game. */
static int coop_draw(void *context,SsaNativeGame *world){
    App *a=context;
    /* Each map/retry owns a new world. Apply this observer's presentation
     * choices while borrowed, without importing solo gameplay/host rules. */
    if(ssa_native_game_apply_view_settings(world,&a->settings)!=1)return 0;
    /* Roster appearances are observer presentation, excluded from the checked
     * world digest. Every new map receives them; no game/menu owner is swapped. */
    for(unsigned i=0;i<world->player_count;++i)if(a->coop.names[i][0]){
        unsigned color=a->coop.colors[i];if(color>=SSA_PLAYER_COLORS)return 0;
        if(color>=4 && color<16 && !world->actor_assets.resources[142].images &&
           ssa_actor_assets_player_colors(&world->actor_assets,world->palette_effect.colors)!=1)return 0;
        world->player_colors[i]=(uint8_t)color;
    }
    if(a->coop.presentation_tick!=world->frame_game.counter || !a->coop.presentation_at.QuadPart){
        a->coop.presentation_tick=world->frame_game.counter;
        if(!QueryPerformanceCounter(&a->coop.presentation_at))return 0;}
    double alpha=(double)elapsed_us(a->coop.presentation_at)*60/1000000;
    if(alpha>1)alpha=1;
    CoopFrontend *c=&a->coop;
    if(c->launch_fade==2 && c->playing){
        uint64_t now=c->frame_now?c->frame_now:GetTickCount64();
        if(!c->launch_at)c->launch_at=now;
        c->launch_gain=ssa_transition_elapsed(c->launch_at,now,SSA_SESSION_FADE_MS)*SSA_SESSION_FADE_SCALE/SSA_SESSION_FADE_MS;
        if(c->launch_gain==SSA_SESSION_FADE_SCALE)c->launch_fade=0;
    }
    SceneRenderRequest request=scene_request(a,world,alpha);
    if(c->score_keys && !c->confirm_leave){
        SsaNetricsaScore rows[SSA_MAX_PLAYERS]={0};
        for(unsigned i=0;i<world->player_count;++i){rows[i].player=i;
            rows[i].color=c->names[i][0]?c->colors[i]:world->player_colors[i];
            rows[i].health=world->players[i].inventory.health;rows[i].armor=world->players[i].inventory.stat_c4;
            rows[i].ping_valid=ssa_coop_checked_ping(c->owner,i,&rows[i].ping_ms);
            if(c->names[i][0])snprintf(rows[i].name,sizeof rows[i].name,"%s",c->names[i]);
            else snprintf(rows[i].name,sizeof rows[i].name,"Player %u",i+1);
        }
        if(ssa_netricsa_scoreboard_layer(a->netricsa,rows,world->player_count,world->local_player,0,1,&a->scoreboard)!=1)return 0;
        request.overlay=&a->scoreboard;
    }
    if(!render_scene(a,&request))return 0;
    a->coop.dead=world->players[world->local_player].inventory.health<=0;
    if(a->coop.dead)a->wheel_remainder=0;
    if(c->confirm_leave){
        if(!c->pause)c->pause=calloc(1,sizeof *c->pause);
        if(!c->pause)return 0;
        SsaIntermission *pause=c->pause;uint64_t now=GetTickCount64();
        unsigned generation=c->info.current.generation;
        int ok=1,active=1;
        if(!pause->loaded || c->pause_generation!=generation){
            ok=ssa_intermission_init(pause,world,a->language,0)==1;
            if(ok){const SsaGraphicsOverrides *graphics;ok=browser_graphics(a,&graphics);
                if(ok)ssa_graphics_overrides_map(graphics,&pause->text);}
            c->pause_generation=generation;c->pause_at=now;
        }
        pause->game=world;
        if(ok && (c->pause_pressed || now-c->pause_at>=16)){
            active=ssa_intermission_step(pause,0,c->pause_pressed,1);c->pause_pressed=0;c->pause_at=now;ok=active>=0;
        }
        if(ok && active){
            unsigned w=(unsigned)a->bitmap.bmiHeader.biWidth,h=(unsigned)-a->bitmap.bmiHeader.biHeight;
            if(!a->screen_pixels || a->screen_width!=w || a->screen_height!=h){
                uint32_t *pixels=realloc(a->screen_pixels,(size_t)w*h*sizeof *pixels);
                if(!pixels)ok=0;else{a->screen_pixels=pixels;a->screen_width=w;a->screen_height=h;}
            }
            if(ok && request.view==SCENE_PC)ok=ssa_pc_renderer_readback(&a->renderer)==1;
            if(ok)ok=ssa_intermission_overlay(pause,request.view==SCENE_PC?a->renderer.pixels:a->game->rgb888,w,h,a->screen_pixels)==1;
            if(ok)a->frame_source=DISPLAY_SCREEN;
        }
        pause->game=NULL; /* No borrowed world escapes the checked callback. */
        if(!ok)return 0;
        if(!active){c->confirm_leave=0;c->leave=pause->pause.input_state==5;pause->loaded=0;
            }
    }
    return 1;
}
static int coop_service(App *a,uint64_t now){
    CoopFrontend *c=&a->coop;c->frame_now=now;
    if(c->leave)return coop_return(a);
    int draw=ssa_coop_presentation_due(now,c->next_draw);
    if(c->error){
        /* The final agreement release can still need retransmission. */
        if(c->info.state==SSA_CHECKED_DIVERGED || c->info.state==SSA_CHECKED_EXHAUSTED)
            (void)ssa_coop_checked_poll(c->owner,now);
    }else{
        SsaCoopFrame frame={0};
        achievement_observe(a,ssa_coop_checked_game(c->owner),SSA_ACH_COOP,a->achievement_generation,c->info.current.map,c->info.state==SSA_CHECKED_EXIT || c->info.state==SSA_CHECKED_COMPLETE);
        if(c->vote){
            SsaCoopCheckedInfo *i=&c->info;
            (void)ssa_coop_checked_transition(c->owner,i->current.generation,i->current.tick,
                i->attempt,c->vote==1,now,NULL);
            c->vote=0;
        }
        unsigned was_paused=c->confirm_leave;
        int r=ssa_coop_checked_frame(c->owner,now,draw?coop_draw:NULL,a,&frame);
        if(was_paused && !c->confirm_leave)(void)ssa_coop_checked_overlay(c->owner,0);
        uint32_t generation=c->info.current.generation;unsigned old_map=c->info.current.map,old_status=c->info.current.status;
        if(ssa_coop_checked_info(c->owner,&c->info)!=1)return 0;
        if(r>=0 && c->info.state!=SSA_CHECKED_DIVERGED && c->info.state!=SSA_CHECKED_FAILED && c->info.state!=SSA_CHECKED_EXHAUSTED)
            achievement_observe(a,ssa_coop_checked_game(c->owner),SSA_ACH_COOP,a->achievement_generation,c->info.current.map,c->info.state==SSA_CHECKED_EXIT || c->info.state==SSA_CHECKED_COMPLETE);
        if((c->info.current.map==old_map+1 && c->info.current.status==SSA_COOP_SESSION_ACTIVE) ||
           (old_status!=SSA_COOP_SESSION_COMPLETE && c->info.current.status==SSA_COOP_SESSION_COMPLETE))
            serious_complete(a,c->serious_key,c->serious_levels,old_map,c->serious_revision,c->serious_difficulty);
        if(c->info.current.generation!=generation){a->wheel_remainder=0;c->launch_fade=0;++a->presentation_epoch;c->presentation_at.QuadPart=0;}
        if(r<0 || frame.state==SSA_CHECKED_DIVERGED || frame.state==SSA_CHECKED_EXHAUSTED)c->error=coop_failure(&c->info);
        else if(frame.draw_failed)c->error="Cannot draw the current map.";
        if(frame.advanced)c->progress_at=now;
        if(frame.state==SSA_CHECKED_INPUT || frame.advanced)c->playing=1;
        if(c->error || c->info.state>=SSA_CHECKED_DIVERGED){
            if(c->playing || a->captured)release(a);
            c->playing=0;c->launch_fade=0;
        }else if(!a->startup_test && c->playing && !c->confirm_leave)capture(a);
        if(draw && !c->silent){
            SsaCoopCheckedAudioInfo audio;
            if(ssa_coop_checked_audio_info(c->owner,&audio)==1 && audio.device.error)c->silent=1;
        }
    }
    if(draw){
        c->next_draw=ssa_coop_presentation_next(now,
            !a->original_renderer && c->playing && a->captured && !c->confirm_leave && !c->error);
        HDC dc=GetDC(a->window);if(!dc)return 0;
        int ok=present(a,dc);ReleaseDC(a->window,dc);
        if(!ok)return 0;
    }
    return 1;
}
