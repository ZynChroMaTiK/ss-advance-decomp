enum { ARENA_FADE_TICKS=30 };
static void multiplayer_rules_settings(App *a,unsigned rules){
    a->settings.vertical_aim=(rules&SSA_ARENA_VERTICAL_AIM)!=0;
    a->settings.thirdperson_enabled=(rules&SSA_ARENA_THIRDPERSON)!=0;
    a->settings.jump_enabled=(rules&SSA_ARENA_JUMP)!=0;
    a->settings.alternate_weapons=(rules&SSA_ARENA_ENHANCED_WEAPONS)!=0;
    a->settings.ingame_netricsa=a->settings.automap_enabled=0;
}
static int multiplayer_begin_load(App *a){
    if(!a->arena_transition){release(a);a->arena_transition=1;a->arena_transition_ticks=0;
        a->menu_pressed=a->menu_held_keys=0;a->menu->net_action=0;++a->transition_frame;}
    return 1;
}
/* Menu-driven sessions stay in this process; cancellation never exits the game. */
static int multiplayer_leave(App *a,const char *message){
    ssa_coop_lobby_close(a->coop.lobby);a->coop.lobby=NULL;
    release(a);ssa_arena_close(a->arena);a->arena=NULL;a->arena_players=a->arena_ticks=a->arena_score_keys=0;
    a->arena_leave_requested=a->arena_menu_session=0;a->arena_transition=a->arena_transition_ticks=0;a->arena_test_done=0;
    a->arena_results=0;
    a->screen_active=a->screen_pressed=a->screen_held=0;
    free(a->screen_backdrop);free(a->screen_pixels);a->screen_backdrop=a->screen_pixels=NULL;
    free(a->intermission);a->intermission=NULL;
    if(a->arena_settings_saved){a->settings=a->arena_saved_settings;a->arena_settings_saved=0;}
    a->original_renderer=a->settings.renderer==SSA_RENDER_GBA;
    if(!begin_menu(a))return 0;
    if(!browser_music(a))return 0;
    a->menu->page=a->menu->draw_page=SSA_MENU_MULTIPLAYER;a->menu->fade_volume=0;a->menu->fading=0;
    if(message)snprintf(a->menu->net_status,sizeof a->menu->net_status,"%s",message);
    SetWindowTextW(a->window,TITLE);
    if(ssa_win32_audio_active(&a->audio))(void)ssa_win32_audio_screen(&a->audio,0,8);
    return render(a);
}
/* The local menu has its own clock, including while a peer is catching up. */
static int multiplayer_tick(App *a){
    if(a->screen_active && !intermission_tick(a))return -1;
    if(a->arena_leave_requested)return multiplayer_leave(a,NULL)?0:-1;
    {int advanced=arena_tick(a);
        if(advanced>0 && a->arena_transition==2){++a->transition_frame;
            if(++a->arena_transition_ticks>=ARENA_FADE_TICKS){a->arena_transition=0;capture(a);}}
        return advanced;}

}
static int multiplayer_load(App *a){SsaArenaInfo info=ssa_arena_info(a->arena);SsaNativeGame *next=calloc(1,sizeof(*next));SsaNetricsaData data={0};
    if(!next)return multiplayer_leave(a,"Could not allocate the arena.");
    if(arena_initialize(a,next,info)!=1){
        ssa_native_game_free(next);free(next);return multiplayer_leave(a,"Could not load the arena.");}
    a->arena_saved_settings=a->settings;a->arena_settings_saved=1;
    multiplayer_rules_settings(a,info.rules);
    release(a);ssa_native_game_free(a->game);free(a->game);a->game=next;ssa_pc_renderer_free(&a->renderer);
    if(a->browser_session){ssa_campaign_preview_free(&a->custom_campaign);a->custom_campaign_enabled=a->browser_session=0;}
    a->browser_modified=0; /* Only an explicitly agreed arena pack can apply. */
    a->level=next->level;a->arena_players=info.players;a->arena_local=info.local;a->arena_limit=info.frag_limit;a->arena_ticks=0;
    if(!level_options(a,next) || !browser_apply_walls(a,next) || ssa_native_game_arena_rules(next,info.rules)!=1)return multiplayer_leave(a,"Could not configure the arena.");
    if(ssa_win32_audio_active(&a->audio)){SsaNativeAudioOps ops={ssa_win32_audio_play,ssa_win32_audio_stop,&a->audio,
        ssa_win32_audio_play_at,ssa_win32_audio_listen,ssa_win32_audio_move,ssa_win32_audio_music,ssa_win32_audio_source};
        if(ssa_native_game_bind_audio(next,&ops)!=1)return multiplayer_leave(a,"Could not initialize arena audio.");
        (void)ssa_win32_audio_screen(&a->audio,a->level,8);}
    free(a->netricsa);a->netricsa=calloc(1,sizeof(*a->netricsa));data.weapon_entries=1;
    if(!a->netricsa || ssa_netricsa_init(a->netricsa,a->rom,a->rom_size,a->language,&data)!=1 || ssa_arena_ready(a->arena)!=1)
        return multiplayer_leave(a,"Could not initialize the scoreboard.");
    a->menu_active=a->menu_pressed=a->menu_held_keys=0;
    a->death_active=a->screen_active=a->map_active=a->story_active=a->net_active=a->level_revealing=0;
    a->reload=a->advance=a->arena_score_keys=a->arena_results=0;
    a->arena_transition=2;a->arena_transition_ticks=0;++a->transition_frame;return render(a);
}
static int multiplayer_transition_tick(App *a){
    ++a->transition_frame;
    /* Hold the fully black frame for a presentation before loading. */
    if(a->arena_transition_ticks++>=ARENA_FADE_TICKS)return multiplayer_load(a);
    return 1;
}
static void multiplayer_countdown_status(App *a,unsigned countdown){
    SsaMenu *m=a->menu;
    if(countdown && m->net_countdown!=countdown)
        ssa_win32_audio_menu_command(&a->audio,12,a->level,!a->no_music);
    else if(!countdown && m->net_countdown)ssa_win32_audio_stop(&a->audio,1);
    m->net_countdown=countdown;
    if(countdown)snprintf(m->net_status,sizeof m->net_status,"Starting in %u...",countdown);
}
static void multiplayer_lobby_status(App *a,SsaArenaInfo info){SsaMenu *m=a->menu;SsaArenaLobbyPlayer row;
    m->net_roster_count=0;
    while(m->net_roster_count<SSA_MAX_PLAYERS && ssa_arena_lobby_player(a->arena,m->net_roster_count,&row)){
        unsigned i=m->net_roster_count++;memcpy(m->net_names[i],row.name,sizeof row.name);m->net_colors[i]=(uint8_t)row.color;}
    multiplayer_countdown_status(a,info.countdown);
    m->net_connected=info.connected;m->net_target_players=info.players;
    m->net_can_start=info.can_start;m->net_lobby_revision=info.lobby_revision;
    if(!info.countdown){if(info.can_start)m->net_status[0]=0;
    else if(info.players)snprintf(m->net_status,sizeof m->net_status,"Waiting for at least %u players...",info.min_players);
    else snprintf(m->net_status,sizeof m->net_status,"Connecting to host...");}
    if(!info.countdown && !info.content_verified){
        if(a->arena_preview)snprintf(m->net_status,sizeof m->net_status,"Checking arena content...");
        else if(a->arena_mod_enabled)snprintf(m->net_status,sizeof m->net_status,"Checking pack %.48s...",a->runtime_mod.id);
    }
}
static int multiplayer_poll(App *a){SsaArenaInfo info;
    if(a->arena_leave_requested)return multiplayer_leave(a,NULL);
    if(ssa_arena_poll(a->arena,GetTickCount64())<0){if(a->arena_test_done){a->running=0;return 1;}
        if(a->arena_test_frames){fprintf(stderr,"%s\n",ssa_arena_failure_message(a->arena));return 0;}return multiplayer_leave(a,ssa_arena_failure_message(a->arena));}
    if(!a->menu_active)return 1;
    info=ssa_arena_info(a->arena);
    if(info.state==SSA_ARENA_LOADING){
        if(!a->arena_transition && a->menu->net_countdown)ssa_win32_audio_menu_command(&a->audio,13,a->level,!a->no_music);
        return multiplayer_begin_load(a);}

    multiplayer_lobby_status(a,info);
    return 1;
}
static int multiplayer_action(App *a){unsigned action=a->menu->net_action;
    SsaMultiplayerConfig selected=a->menu->multiplayer;
    /* Commit host rules/port even when Join contains an unfinished address.
     * Keep the edit in the menu and retain the last valid address on disk. */
    if(action==SSA_MENU_NET_HOST && ssa_multiplayer_host_valid(&selected) && !ssa_multiplayer_valid(&selected)){
        memcpy(selected.address,a->multiplayer.address,sizeof selected.address);
        if(!ssa_multiplayer_valid(&selected)){memset(selected.address,0,sizeof selected.address);strcpy(selected.address,"127.0.0.1");}
    }
    if(selected.color==SSA_PLAYER_SHIRTLESS && !ssa_achievement_shirtless_unlocked(&a->achievement_store.data))
        a->menu->multiplayer.color=selected.color=3;
    int selected_valid=ssa_multiplayer_valid(&selected);
    if(selected_valid && selected.color==SSA_PLAYER_SHIRTLESS)achievement_event(a,SSA_ACH_SHIRTLESS);
    if(selected_valid && !ssa_multiplayer_equal(&a->multiplayer,&selected)){
        a->multiplayer=selected;
        if(!multiplayer_write(a)){a->menu_notice="Could not save multiplayer preferences.";a->menu_notice_ticks=300;}}
    if(action==SSA_MENU_NET_CANCEL)return multiplayer_leave(a,NULL);
    if(action==SSA_MENU_NET_START){
        /* Poll departures before accepting an otherwise enabled Start click. */
        if(a->arena){if(!multiplayer_poll(a))return 0;
            if(a->arena && ssa_arena_start(a->arena)==1)multiplayer_lobby_status(a,ssa_arena_info(a->arena));}return 1;}
    if(action!=SSA_MENU_NET_HOST && action!=SSA_MENU_NET_JOIN)return 1;
    if(a->arena)return 1;
    a->menu->net_action=0; /* A rejected selection requires another explicit attempt. */
    if(action==SSA_MENU_NET_JOIN){
        if(!coop_lobby_join(a)){strcpy(a->menu->net_status,"Could not connect to host.");return 1;}
        a->menu->page=a->menu->draw_page=SSA_MENU_LOBBY;a->menu->net_host=0;a->menu->selection=1;
        a->menu->net_countdown=a->menu->net_can_start=a->menu->net_connected=a->menu->net_roster_count=0;
        a->menu->net_target_players=0;
    }
    if(!browser_arena_prepare(a,action==SSA_MENU_NET_HOST?a->multiplayer.players:0))return 1;
    if(a->arena_preview && action==SSA_MENU_NET_HOST && a->multiplayer.players>a->arena_content.player_limit){
        snprintf(a->menu->net_status,sizeof a->menu->net_status,"Custom arena allows up to %u players.",a->arena_content.player_limit);return 1;}
    a->arena_port=(unsigned)atoi(a->multiplayer.port);a->arena_menu_session=1;
    if(a->arena_mod_enabled || a->arena_preview)a->arena=action==SSA_MENU_NET_HOST?
        ssa_arena_host_content((uint16_t)a->arena_port,SSA_ARENA_PROTOCOL,a->multiplayer.players,a->arena_preview?SSA_MP_CUSTOM_MAP_SLOT:12+a->multiplayer.map,a->multiplayer.kills,GetTickCount64(),&a->arena_content,1):
        ssa_arena_join_content(a->multiplayer.address,(uint16_t)a->arena_port,SSA_ARENA_PROTOCOL,GetTickCount64(),&a->arena_content);
    else a->arena=action==SSA_MENU_NET_HOST?ssa_arena_host_lobby((uint16_t)a->arena_port,SSA_ARENA_PROTOCOL,a->multiplayer.players,
        12+a->multiplayer.map,a->multiplayer.kills,GetTickCount64()):
        ssa_arena_join(a->multiplayer.address,(uint16_t)a->arena_port,SSA_ARENA_PROTOCOL,GetTickCount64());
    if(!a->arena){strcpy(a->menu->net_status,"Could not open UDP port or address.");return 1;}
    if(!browser_music(a))return multiplayer_leave(a,"Could not initialize arena audio.");
    if(ssa_arena_set_name(a->arena,a->multiplayer.name)!=1 || ssa_arena_set_color(a->arena,a->multiplayer.color)!=1)
        return multiplayer_leave(a,"Invalid player configuration.");
    if(action==SSA_MENU_NET_HOST){
        if(ssa_arena_set_rules(a->arena,a->multiplayer.rules)!=1 ||
           ssa_arena_min_players(a->arena,a->multiplayer.min_players)!=1)return multiplayer_leave(a,"Could not configure the lobby.");
    }
    a->menu->page=a->menu->draw_page=SSA_MENU_LOBBY;a->menu->net_host=action==SSA_MENU_NET_HOST;
    a->menu->net_connected=a->menu->net_host?1:0;a->menu->selection=a->menu->net_host?0:1;
    a->menu->net_countdown=a->menu->net_can_start=a->menu->net_lobby_revision=0;
    multiplayer_lobby_status(a,ssa_arena_info(a->arena));return 1;
}
