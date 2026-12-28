static int multiplayer_read(App *a){uint8_t bytes[65];DWORD n;HANDLE f;
    f=CreateFileW(a->multiplayer_path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_FILE_NOT_FOUND;
    if(!ReadFile(f,bytes,sizeof bytes,&n,NULL)){CloseHandle(f);return 0;}CloseHandle(f);
    return ssa_multiplayer_decode(&a->multiplayer,bytes,n)==1;
}
static int multiplayer_write(App *a){uint8_t bytes[64];DWORD n;HANDLE f;wchar_t temporary[32768];unsigned attempt;int ok;
    if(!a->profile.enabled || a->browser_arena_choice || a->browser_arena_owned)return 1;
    if(ssa_multiplayer_encode(&a->multiplayer,bytes,sizeof bytes)!=1)return 0;
    for(attempt=0;attempt<32;++attempt){
        if(swprintf(temporary,32768,L"%ls.tmp-%lu-%u",a->multiplayer_path,(unsigned long)GetCurrentProcessId(),attempt)<0)return 0;
        f=CreateFileW(temporary,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        if(f!=INVALID_HANDLE_VALUE)break;if(GetLastError()!=ERROR_FILE_EXISTS)return 0;
    }
    if(f==INVALID_HANDLE_VALUE)return 0;
    ok=WriteFile(f,bytes,sizeof bytes,&n,NULL) && n==sizeof bytes && FlushFileBuffers(f);CloseHandle(f);
    if(ok)ok=MoveFileExW(temporary,a->multiplayer_path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    if(!ok)DeleteFileW(temporary);return ok;
}
/* UDP competitive frontend. This is a separate session from campaign saves. */
static int arena_package_adopt(App *a){SsaRuntimeMod *m=&a->runtime_mod;SsaMultiplayerContent content={0};
    if(a->arena_preview || m->kind!=SSA_MOD_ARENA || ssa_runtime_mod_multiplayer_content(m,&content)!=1 ||
       a->arena_players>content.player_limit)return 0;
    a->arena_preview=m->arena_storage;a->arena_preview_size=m->arena_size;a->arena_content=content;
    m->arena_storage=NULL;m->arena_size=0;return 1;
}
static int arena_preview_read(App *a,const wchar_t *path){FILE *f;long size;uint8_t *bytes;SsaMultiplayerContent content={0};size_t n;int bad;
    if(a->arena_preview || _wfopen_s(&f,path,L"rb") || !f)return 0;
    if(fseek(f,0,SEEK_END) || (size=ftell(f))<=0 || size>8*1024*1024){fclose(f);return 0;}
    rewind(f);bytes=malloc((size_t)size+1);if(!bytes){fclose(f);return 0;}
    n=fread(bytes,1,(size_t)size+1,f);bad=ferror(f);fclose(f);
    if(bad || n!=(size_t)size || ssa_arena_preview_content(&content,bytes,n)!=1 || a->arena_players>content.player_limit){free(bytes);return 0;}
    a->arena_preview=bytes;a->arena_preview_size=n;a->arena_content=content;return 1;
}
static int arena_initialize(App *a,SsaNativeGame *g,SsaArenaInfo info){
    if(a->arena_preview){if(info.map!=SSA_MP_CUSTOM_MAP_SLOT || !info.content_required)return -1;
        return ssa_native_game_init_arena_preview(g,a->rom,a->rom_size,a->arena_preview,a->arena_preview_size,info.players,info.local,info.frag_limit);}
    return ssa_native_game_init_arena(g,a->rom,a->rom_size,info.map,info.players,info.local,info.frag_limit);
}
static int arena_open(App *a)
{
    uint64_t start=GetTickCount64();HWND wait=NULL;SsaArenaInfo info;
    /* Increment when simulation/wire behavior changes. read_rom already checks
     * the full European ROM SHA-1 before any peer is accepted. */
    const uint32_t protocol=SSA_ARENA_PROTOCOL;
    if(a->arena_mod_enabled || a->arena_preview)a->arena=a->arena_players?
        ssa_arena_host_content((uint16_t)a->arena_port,protocol,a->arena_players,a->arena_preview?SSA_MP_CUSTOM_MAP_SLOT:12+a->arena_map,a->arena_limit,start,&a->arena_content,0):
        ssa_arena_join_content(a->arena_address,(uint16_t)a->arena_port,protocol,start,&a->arena_content);
    else a->arena=a->arena_players?ssa_arena_host((uint16_t)a->arena_port,protocol,a->arena_players,
        12+a->arena_map,a->arena_limit,start):ssa_arena_join(a->arena_address,(uint16_t)a->arena_port,protocol,start);
    if(!a->arena)return 0;
    if(ssa_arena_set_color(a->arena,a->arena_color)!=1 || ssa_arena_set_name(a->arena,a->arena_name)!=1){fprintf(stderr,"Username must contain 1-24 printable ASCII characters.\n");return 0;}
    if(!a->arena_players){
        wait=CreateWindowExW(WS_EX_TOPMOST,L"STATIC",L"Connecting to the arena host... Close this window to cancel.",
            WS_OVERLAPPEDWINDOW|WS_VISIBLE|SS_CENTER,CW_USEDEFAULT,CW_USEDEFAULT,540,120,NULL,NULL,GetModuleHandleW(NULL),NULL);
        if(!wait)return 0;
    }
    for(;;){MSG msg;
        if(ssa_arena_poll(a->arena,GetTickCount64())<0)break;
        info=ssa_arena_info(a->arena);if(info.state==SSA_ARENA_LOADING){if(wait)DestroyWindow(wait);
            a->arena_limit=info.frag_limit;a->level=a->arena_preview?0:info.map;a->arena_local=info.local;a->arena_players=info.players;return 1;}
        while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        if(!IsWindow(wait) || GetTickCount64()-start>30000)break;
        Sleep(5);
    }
    if(wait && IsWindow(wait))DestroyWindow(wait);
    fprintf(stderr,"%s Check host address, UDP port, firewall and matching game build.\n",ssa_arena_failure_message(a->arena));return 0;
}
static int arena_tick(App *a)
{
    SsaArenaCommand commands[SSA_MAX_PLAYERS],local={0};SsaArenaInfo info;unsigned i;int result;wchar_t title[256];
    if(ssa_arena_poll(a->arena,GetTickCount64())<0){if(a->arena_test_done){a->running=0;return 0;}fprintf(stderr,"%s\n",ssa_arena_failure_message(a->arena));return -1;}
    info=ssa_arena_info(a->arena);
    if(a->arena_test_done){if(GetTickCount64()-a->arena_test_done>1000)a->running=0;return 0;}
    if(info.state!=SSA_ARENA_RUNNING){
        swprintf(title,256,L"Serious Sam Advance - waiting for players (%u/%u), UDP %u",info.connected,info.players,a->arena_port);
        SetWindowTextW(a->window,title);InvalidateRect(a->window,NULL,FALSE);return 0;
    }
    if(ssa_arena_can_submit(a->arena)){
        if(a->arena_test_frames){local.input.enabled=1;local.input.keys=(info.tick/90+info.local)%2?0x40:0x80;
            local.input.yaw_delta=(int32_t)(11+10*info.local);local.input.held=info.tick%180<120;local.input.pressed=info.tick%180==0;}
        else if(ssa_pc_input_sample(&a->game->input,&local.input)!=1)return -1;
        local.free_aim=(uint8_t)((info.rules&SSA_ARENA_VERTICAL_AIM) && !a->original_renderer);
        if(!local.free_aim)local.input.pitch_delta=0;
        if(!(info.rules&SSA_ARENA_JUMP))local.input.jump_down=0;
        if(!(info.rules&SSA_ARENA_ENHANCED_WEAPONS))local.input.reload_pressed=0;
        if(!(info.rules&SSA_ARENA_THIRDPERSON))local.input.view_toggle=0;
        local.weapon=(uint8_t)a->game->arena_requested_weapon;
        local.variant=(uint8_t)a->game->arena_requested_variant;
        /* Keep contributing lockstep commands during local overlays/fades. */
        if(a->screen_active || a->arena_transition || a->arena_results)memset(&local,0,sizeof local);
        if(ssa_arena_submit(a->arena,&local)!=1)return -1;
        a->game->arena_requested_weapon=a->game->arena_requested_variant=0;
    }
    result=ssa_arena_next(a->arena,commands);if(result<=0)return result;
    for(i=0;i<info.players;++i){a->game->arena_input[i]=commands[i].input;a->game->arena_weapon[i]=commands[i].weapon;
        a->game->arena_variant[i]=commands[i].variant;a->game->arena_free_aim[i]=commands[i].free_aim;}
    if(!a->game->frame_game.counter)++a->achievement_generation;
    achievement_observe(a,a->game,SSA_ACH_DEATHMATCH,a->achievement_generation,info.map,0);
    if(ssa_native_game_tick(a->game)!=1){fprintf(stderr,"Arena simulation failed at line%u stage%u slot%u\n",a->game->error_line,a->game->error_stage,a->game->error_slot);return -1;}
    if(ssa_arena_verify(a->arena,ssa_native_game_arena_checksum(a->game))<0){fprintf(stderr,"%s\n",ssa_arena_failure_message(a->arena));return -1;}
    achievement_observe(a,a->game,SSA_ACH_DEATHMATCH,a->achievement_generation,info.map,a->game->finished && a->game->damage.winner);
    if(a->game->finished && a->game->damage.winner && !a->arena_results){
        release(a);a->arena_results=1;a->arena_score_keys=0;
        a->screen_active=a->screen_pressed=a->screen_held=0;
        free(a->screen_backdrop);free(a->screen_pixels);a->screen_backdrop=a->screen_pixels=NULL;
        free(a->intermission);a->intermission=NULL;++a->transition_frame;
    }
    for(i=0;i<info.players;++i){a->game->player_colors[i]=(uint8_t)ssa_arena_color(a->arena,i);
        snprintf(a->game->player_names[i],sizeof a->game->player_names[i],"%s",ssa_arena_name(a->arena,i));}
    if(!a->arena_ticks)ssa_win32_audio_menu_command(&a->audio,2,a->level,!a->no_music);
    ++a->arena_ticks;
    if(!QueryPerformanceCounter(&a->arena_tick_at))return -1;
    if(a->arena_test_frames && !a->arena_transition){
        unsigned tick=a->arena_ticks;
        if(tick==30 || tick==90){SendMessageW(a->window,WM_KEYDOWN,tick==30?VK_TAB:'N',0);if(!a->arena_score_keys)return -1;}
        if(tick==60 || tick==120){SendMessageW(a->window,WM_KEYUP,tick==60?VK_TAB:'N',0);if(a->arena_score_keys)return -1;}
    }
    {wchar_t name[SSA_PLAYER_NAME_BYTES];unsigned player=a->game->damage.winner?a->game->damage.winner-1:info.local;
        if(!MultiByteToWideChar(CP_UTF8,0,ssa_arena_name(a->arena,player),-1,name,SSA_PLAYER_NAME_BYTES))return -1;
        if(a->game->damage.winner)swprintf(title,256,L"Serious Sam Advance - %ls wins! | Esc: menu",name);
        else swprintf(title,256,L"Serious Sam Advance - %ls | Kills %u / Deaths %u | First to %u | Hold Tab: scoreboard",
            name,a->game->frags[info.local],a->game->deaths[info.local],info.frag_limit);
    }
    if(a->arena_ticks%30==1 || a->game->damage.winner)SetWindowTextW(a->window,title);
    if(a->arena_test_frames && a->arena_ticks>=a->arena_test_frames){
        a->arena_score_keys=1;
        printf("Arena peer%u: %u synchronized simulation ticks, frags %u/%u/%u/%u\n",info.local,a->arena_ticks,
            a->game->frags[0],a->game->frags[1],a->game->frags[2],a->game->frags[3]);a->arena_test_done=GetTickCount64();}
    return 1;
}
