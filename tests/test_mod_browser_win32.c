/* Real hidden frontend: startup worker, UI, validated campaign play and saves. */
#define wmain embedded_mod_browser_entry
#include "../platform/win32/game.c"
#undef wmain
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"mod browser line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned checks;
static void lease_check(const wchar_t *content){
    wchar_t path[32768],*slash;char bytes[1025],birth[64];FILE *f;size_t n;
    FILETIME created,exited,kernel,user;ULARGE_INTEGER stamp;
    CHECK(wcsstr(content,L".prepared-v2\\")!=NULL);
    wcscpy_s(path,32768,content);slash=wcsrchr(path,L'\\');CHECK(slash);
    _snwprintf(slash+1,32,L"lease-%lu.json",GetCurrentProcessId());
    CHECK(GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user));
    stamp.LowPart=created.dwLowDateTime;stamp.HighPart=created.dwHighDateTime;
    snprintf(birth,sizeof birth,"win-%016llx",(unsigned long long)stamp.QuadPart);
    f=_wfopen(path,L"rb");CHECK(f);n=fread(bytes,1,sizeof bytes-1,f);CHECK(n && n<sizeof bytes-1 && fgetc(f)==EOF);CHECK(!fclose(f));
    bytes[n]=0;CHECK(strstr(bytes,birth)!=NULL);
}
static void music_check(App *a,unsigned custom){
    EnterCriticalSection(&a->audio.mutex);
    CHECK(a->audio.mixer.custom_music==custom && (a->audio.xm!=NULL)==custom);
    if(custom)CHECK(a->audio.mixer.xm_playing && !a->audio.mixer.synth.context && a->audio.mixer.music_enabled);
    LeaveCriticalSection(&a->audio.mutex);
}
static void tick(App *a,unsigned input){CHECK(ssa_menu_step(a->menu,input)==1);CHECK(menu_action(a));if(a->menu_active)CHECK(ssa_menu_step(a->menu,0)==1);}
static void page_test(App *a,unsigned p,unsigned selection){a->menu->page=a->menu->draw_page=p;a->menu->selection=selection;a->menu->fading=a->menu->fade_volume=0;}
static void photo(App *a,const wchar_t *name){CHECK(render(a));CHECK(snapshot(a,name));}
static void loading_detail_check(App *a){
    ModLibrary *b=calloc(1,sizeof *b);uint8_t bytes[149]={0};uint32_t done=1,total=2;
    wchar_t directory[MAX_PATH],path[MAX_PATH];FILE *file;SsaModLoadingProgress saved;uint16_t before[240*8];int fade=a->menu->fade_volume;
    CHECK(b);InitializeSRWLock(&b->progress_lock);
    CHECK(GetTempPathW(MAX_PATH,directory) && GetTempFileNameW(directory,L"smp",0,path));
    memcpy(bytes,"SSAPRG02",8);memcpy(bytes+8,&done,4);memcpy(bytes+12,&total,4);
    memcpy(bytes+16,"Heritage Graphics",18);memcpy(bytes+80,"Checking images 800/3786",25);
    file=_wfopen(path,L"wb");CHECK(file && fwrite(bytes,1,144,file)==144 && !fclose(file));
    browser_progress_read(b,path);CHECK(b->progress.percent==37 && !strcmp(b->progress.detail,"Checking images 800/3786"));saved=b->progress;
    for(unsigned test=0;test<5;++test){uint8_t bad[145];size_t size=144;memcpy(bad,bytes,sizeof bad);
        if(test==0)memset(bad+80,'X',64);
        else if(test==1)bad[80]=1;
        else if(test==2)bad[8]=3;
        else if(test==3)size=145;
        else size=143;
        file=_wfopen(path,L"wb");CHECK(file && fwrite(bad,1,size,file)==size && !fclose(file));
        browser_progress_read(b,path);CHECK(!memcmp(&saved,&b->progress,sizeof saved));
    }
    memcpy(bytes,"SSAPRG01",8);file=_wfopen(path,L"wb");CHECK(file && fwrite(bytes,1,80,file)==80 && !fclose(file));
    browser_progress_read(b,path);CHECK(!strcmp(b->progress.detail,"Preparing content"));
    memcpy(bytes,"SSAPRG03",8);
    for(uint32_t fraction=0;fraction<=10000;fraction+=1000){
        memcpy(bytes+144,&fraction,4);file=_wfopen(path,L"wb");CHECK(file && fwrite(bytes,1,148,file)==148 && !fclose(file));
        browser_progress_read(b,path);CHECK(b->progress.percent==(10000+fraction)*75/20000);
    }
    saved=b->progress;
    for(unsigned test=0;test<8;++test){uint8_t bad[149];size_t size=148;uint32_t fraction=10001;memcpy(bad,bytes,sizeof bad);
        if(test==0)memcpy(bad+144,&fraction,4);
        else if(test==1)bad[8]=2; /* Finished mods cannot carry partial work. */
        else if(test==2)size=149;
        else if(test==3)size=147;
        else if(test==4)memset(bad+16,'X',64);
        else if(test==5)bad[80]=127;
        else if(test==6)bad[12]=33;
        else memset(bad+80,'X',64);
        file=_wfopen(path,L"wb");CHECK(file && fwrite(bad,1,size,file)==size && !fclose(file));
        browser_progress_read(b,path);CHECK(!memcmp(&saved,&b->progress,sizeof saved));
    }
    memset(bytes+144,0,4);file=_wfopen(path,L"wb");CHECK(file && fwrite(bytes,1,148,file)==148 && !fclose(file));
    browser_progress_read(b,path);CHECK(b->progress.percent==75); /* Stale status cannot rewind the bar. */
    bytes[8]=2;file=_wfopen(path,L"wb");CHECK(file && fwrite(bytes,1,148,file)==148 && !fclose(file));
    browser_progress_read(b,path);CHECK(b->progress.percent==75); /* Native admission is still pending. */
    CHECK(DeleteFileW(path));free(b);
    a->menu->page=a->menu->draw_page=SSA_MENU_MODS_LOADING;a->menu->mod_loading=saved;
    a->menu->fade_volume=0;
    a->menu->mod_loading.detail[0]=0;CHECK(render(a));memcpy(before,a->game->rgb555+112*240,sizeof before);
    a->menu->mod_loading=saved;CHECK(render(a));CHECK(memcmp(before,a->game->rgb555+112*240,sizeof before));
    CHECK(snapshot(a,L"loading-detail.bmp"));a->menu->fade_volume=fade;memset(&a->menu->mod_loading,0,sizeof a->menu->mod_loading);
}
static void wait_browser(App *a,unsigned page){uint64_t deadline=GetTickCount64()+90000;
    while(a->mods_loading && GetTickCount64()<deadline){
        CHECK(!a->menu->mods);CHECK(ssa_menu_step(a->menu,0)==1);++a->menu_wait_ticks;CHECK(browser_poll(a));Sleep(2);}
    CHECK(!a->mods_loading && a->mod_library->ok && a->menu->page==page && a->menu->mods);
}
static void deferred_receipts(App *a){
    wchar_t tmp[MAX_PATH],path[MAX_PATH];uint8_t bytes[16+196]={0};unsigned one=1,flag;
    CHECK(GetTempPathW(MAX_PATH,tmp) && GetTempFileNameW(tmp,L"sdt",0,path));
    memcpy(bytes,"SSAMENU2",8);memcpy(bytes+8,&one,4);memcpy(bytes+48,"Deferred fixture",17);
    for(unsigned test=0;test<5;++test){ModLibrary *b=calloc(1,sizeof *b);FILE *f;CHECK(b);b->app=a;b->cancel=a->mod_library->cancel;
        flag=test==2?2:test==4?0:1;memcpy(bytes+208,&flag,4);bytes[112]=test==3?'!':0;
        if(test){b->record_count=1;b->records[0].kind=0;b->records[0].value=0;}
        f=_wfopen(path,L"wb");CHECK(f && fwrite(bytes,1,sizeof bytes,f)==sizeof bytes && !fclose(f));
        CHECK(browser_parse(b,path)==(test==1 || test==4));
        if(test==1){browser_preferences(b);CHECK(b->view.mods[0].deferred && b->view.mods[0].available && !b->view.mods[0].enabled);}
        free(b);
    }CHECK(DeleteFileW(path));
}
int wmain(int argc,wchar_t **argv){App *a=calloc(1,sizeof *a);WNDCLASSEXW wc={0};uint64_t deadline;unsigned campaign,mod,i,first;uint16_t old[38400];ModLibrary *saved;
    CHECK((argc==4 || (argc==5 && !wcscmp(argv[4],L"--catalogue-check"))) && a);a->rom_path=argv[1];a->mods_directory=argv[2];CHECK(read_rom(a,argv[1]));
    a->game=calloc(1,sizeof(*a->game));CHECK(a->game);a->settings=(SsaSettings)SSA_SETTINGS_DEFAULT;
    a->settings.renderer=SSA_RENDER_SOFTWARE;a->settings.display_mode=SSA_DISPLAY_WINDOWED;a->difficulty=1;a->startup_test=1;
    CHECK(ssa_win32_audio_open(&a->audio,a->rom,a->rom_size,0,1,0)); /* Muted device; real threaded mixer. */
    a->render_width=360;a->render_height=240;wcscpy_s(a->profile.path,32768,argv[3]);
    CHECK(ssa_native_game_init_campaign(a->game,a->rom,a->rom_size,0,1,NULL)==1);
    a->bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);a->bitmap.bmiHeader.biWidth=240;a->bitmap.bmiHeader.biHeight=-160;
    a->bitmap.bmiHeader.biPlanes=1;a->bitmap.bmiHeader.biBitCount=32;
    wc.cbSize=sizeof wc;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(NULL);wc.lpszClassName=CLASS_NAME;CHECK(RegisterClassExW(&wc));
    a->window=CreateWindowExW(0,CLASS_NAME,L"Mod browser test",WS_OVERLAPPEDWINDOW,0,0,720,520,NULL,NULL,wc.hInstance,a);CHECK(a->window);
    CHECK(begin_menu(a));loading_detail_check(a);CHECK(browser_begin(a));CHECK(a->menu->page==SSA_MENU_MODS_LOADING);
    if(argc==5){
        uint64_t started=GetTickCount64();unsigned percent=0,details=0;char previous[64]={0};
        deadline=started+300000;
        while(a->mods_loading && GetTickCount64()<deadline){
            CHECK(ssa_menu_step(a->menu,0)==1);++a->menu_wait_ticks;CHECK(browser_poll(a));
            CHECK(!a->game->frame_game.counter && a->menu->mod_loading.percent>=percent);
            if(a->menu->mod_loading.detail[0] && strcmp(previous,a->menu->mod_loading.detail)){
                snprintf(previous,sizeof previous,"%s",a->menu->mod_loading.detail);++details;
                printf("LOADING %u%% %s: %s\n",a->menu->mod_loading.percent,a->menu->mod_loading.title,previous);
            }
            percent=a->menu->mod_loading.percent;Sleep(2);
        }
        CHECK(!a->mods_loading && a->mod_library->ok && a->menu->page==SSA_MENU_TITLE);
        CHECK(percent==100 && details && a->menu->mods && a->menu->mods->mod_count);
        for(i=0;i<a->menu->mods->mod_count;++i){
            const SsaBrowserMod *entry=&a->menu->mods->mods[i];
            printf("MOD %s: %s\n",entry->title,entry->status);CHECK(entry->available && entry->enabled && !entry->deferred);
        }
        CHECK(render(a));
        printf("PASS catalogue startup: %u mods, %u resources, %llu ms, title rendered\n",
            a->menu->mods->mod_count,a->menu->mod_loading.resources,(unsigned long long)(GetTickCount64()-started));
        goto cleanup;
    }
    photo(a,L"build/net-check/mods-loading.bmp");memcpy(old,a->game->rgb555,sizeof old);
    for(i=0;i<16;++i){CHECK(ssa_menu_step(a->menu,0)==1);++a->menu_wait_ticks;}CHECK(render(a));
    CHECK(memcmp(old,a->game->rgb555,sizeof old) && !a->game->frame_game.counter);
    deadline=GetTickCount64()+90000;
    {unsigned percent=0,shown=0,ready=0;
        while(a->mods_loading && GetTickCount64()<deadline){CHECK(ssa_menu_step(a->menu,0)==1);++a->menu_wait_ticks;CHECK(browser_poll(a));
            CHECK(!a->game->frame_game.counter && a->menu->mod_loading.percent>=percent && a->menu->mod_loading.percent<=100);
            percent=a->menu->mod_loading.percent;
            if(a->mods_loading && !shown && a->menu->mod_loading.total){photo(a,L"build/net-check/mods-progress.bmp");shown=1;}
            if(a->mods_loading && !ready && a->menu->mod_loading.stage==3){photo(a,L"build/net-check/mods-ready.bmp");ready=1;}
            Sleep(2);}
        CHECK(shown && ready && percent==100 && a->menu->mod_loading.total==3 && a->menu->mod_loading.resources>=5);
    }
    CHECK(!a->mods_loading && a->mod_library->ok && a->menu->page==SSA_MENU_TITLE);
    deferred_receipts(a);
    CHECK(a->menu->mods->mod_count==3 && a->menu->mods->campaign_count==1);
    lease_check(a->mod_library->campaigns[0]);
    for(i=0;i<3;++i)if(a->mod_library->textures[i][0])lease_check(a->mod_library->textures[i]);
    /* Standalone source launch must protect the same handoff after Python exits. */
    {wchar_t source[32768],prepared[32768];unsigned kind,level;
        _snwprintf(source,32768,L"%ls\\campaign.gro",argv[2]);
        CHECK(prepare_source_mod(source,argv[1],NULL,NULL,prepared,&kind,&level) && kind==1);
        lease_check(prepared);
    }
    campaign=0;mod=a->menu->mods->campaigns[0].mod;CHECK(a->menu->mods->mods[mod].enabled);
    page_test(a,SSA_MENU_OPTIONS,3);tick(a,SSA_MENU_CONFIRM);CHECK(a->menu->page==SSA_MENU_MODS);
    photo(a,L"build/net-check/mods-list.bmp");
    CHECK(ssa_menu_pointer(a->menu,210,43+(int)mod*16,1)==SSA_MENU_CONFIRM && a->menu->selection==mod);
    tick(a,SSA_MENU_CONFIRM);CHECK(!a->menu->mods->mods[mod].enabled);
    page_test(a,SSA_MENU_CUSTOM_CAMPAIGNS,0);tick(a,SSA_MENU_CONFIRM);CHECK(a->menu_active && a->menu->page==SSA_MENU_CUSTOM_CAMPAIGNS);
    page_test(a,SSA_MENU_MODS,mod);tick(a,SSA_MENU_CONFIRM);CHECK(a->menu->mods->mods[mod].enabled);
    page_test(a,SSA_MENU_SINGLE,3);tick(a,SSA_MENU_CONFIRM);CHECK(a->menu->page==SSA_MENU_CUSTOM_CAMPAIGNS);
    photo(a,L"build/net-check/custom-campaigns.bmp");tick(a,SSA_MENU_CONFIRM);CHECK(a->menu->page==SSA_MENU_CUSTOM_LEVELS);
    photo(a,L"build/net-check/custom-levels.bmp");
    CHECK(ssa_menu_pointer(a->menu,120,59,1)==SSA_MENU_CONFIRM && a->menu->selection==1);
    tick(a,SSA_MENU_CONFIRM);CHECK(a->menu_active && !a->browser_session);
    tick(a,SSA_MENU_UP);tick(a,SSA_MENU_CONFIRM);CHECK(!a->menu_active && a->browser_session==1 && a->game->room_preview);
    music_check(a,1);
    ssa_pc_input_runtime_focus(&a->game->input_runtime,1);ssa_pc_input_runtime_enable(&a->game->input_runtime,1);
    ssa_pc_input_runtime_key(&a->game->input_runtime,'W',1,0);
    for(i=0;i<200 && !ssa_campaign_preview_at_exit(&a->custom_campaign,a->game);++i)CHECK(game_tick(a)==1);
    CHECK(ssa_campaign_preview_at_exit(&a->custom_campaign,a->game));first=a->custom_campaign.index;
    CHECK(custom_campaign_advance(a)==1);browser_completed(a,first);CHECK(a->menu->mods->campaigns[0].completed==1);
    music_check(a,1);
    CHECK(browser_return(a) && a->menu_active && a->menu->page==SSA_MENU_MAIN);
    music_check(a,0);
    CHECK(browser_start(a,campaign,1) && a->custom_campaign.index==1);CHECK(browser_retry(a) && a->custom_campaign.index==1);
    music_check(a,1);
    {SsaEntity source={0};unsigned lives=a->game->game.life_game.continue_flag;source.type=0xcd;
        for(i=0;i<24;++i)CHECK(game_tick(a)==1);
        a->game->players[0].entity.body.flags&=(uint16_t)~1u;
        CHECK(ssa_combat_runtime_damage(&a->game->combat,&a->game->players[0].entity,&source,NULL,10000,&a->game->combat_ops)==0);
        for(i=0;i<450 && !a->death_active;++i)CHECK(game_tick(a)==1);
        CHECK(a->death_active);for(i=0;i<61;++i)CHECK(death_tick(a));CHECK(render(a));
        {HDC dc=GetDC(a->window);CHECK(dc && present(a,dc));ReleaseDC(a->window,dc);}
        CHECK(a->death_black && death_tick(a) && !a->death_active && !a->menu_active);
        CHECK(a->game->players[0].inventory.health>0 && a->game->game.life_game.continue_flag==lives-1 && a->custom_campaign.index==1);
        music_check(a,1);
    }
    CHECK(begin_intermission(a,0));a->intermission->pause.input_state=5;CHECK(finish_intermission(a) && a->menu_active && !a->custom_campaign_enabled);
    music_check(a,0);
    saved=calloc(1,sizeof *saved);CHECK(saved);wcscpy_s(saved->state_path,32768,a->mod_library->state_path);saved->view=a->mod_library->view;
    browser_read_state(saved);browser_preferences(saved);CHECK(saved->view.campaigns[0].completed==1 && saved->view.mods[mod].enabled);free(saved);
    CHECK(browser_start(a,campaign,1));ssa_pc_input_runtime_focus(&a->game->input_runtime,1);ssa_pc_input_runtime_enable(&a->game->input_runtime,1);
    ssa_pc_input_runtime_key(&a->game->input_runtime,'W',1,0);
    for(i=0;i<200 && !ssa_campaign_preview_at_exit(&a->custom_campaign,a->game);++i)CHECK(game_tick(a)==1);
    CHECK(custom_campaign_advance(a)==2);browser_completed(a,1);CHECK(browser_return(a) && a->menu->mods->campaigns[0].completed==3);
    page_test(a,SSA_MENU_SETTINGS,3);photo(a,L"build/net-check/settings-mods.bmp");tick(a,SSA_MENU_UP);CHECK(a->menu->selection==8);
    page_test(a,SSA_MENU_SETTINGS,9);tick(a,SSA_MENU_CONFIRM);CHECK(a->menu->page==SSA_MENU_CLEAR_DATA && a->menu->selection==1);
    tick(a,SSA_MENU_BACK);CHECK(a->menu->page==SSA_MENU_SETTINGS && a->menu->selection==9);
    page_test(a,SSA_MENU_GRAPHICS,13);a->menu->vsync_available=1;photo(a,L"build/net-check/graphics-checkboxes.bmp");
    CHECK(a->game->rgb555[59*240+147]==0x7fff && a->game->rgb555[56*240+144]==0x7fff);
    page_test(a,SSA_MENU_EXTRA,0);photo(a,L"build/net-check/extras-checkboxes.bmp");
    /* Persist disabled campaign/graphics, restart, then explicitly load one.
     * Deferred rows carry no runtime paths, levels or admitted resource count. */
    for(i=0;i<a->menu->mods->mod_count;++i)if(a->menu->mods->mods[i].enabled){page_test(a,SSA_MENU_MODS,i);tick(a,SSA_MENU_CONFIRM);}
    browser_close(a);a->menu->mods=NULL;CHECK(browser_begin(a));wait_browser(a,SSA_MENU_TITLE);
    CHECK(a->menu->mods->mod_count==3 && !a->menu->mods->campaign_count && !a->menu->mod_loading.resources);
    for(i=0;i<3;++i){CHECK(!a->menu->mods->mods[i].enabled && !a->mod_library->textures[i][0]);}
    CHECK(a->menu->mods->mods[mod].deferred && a->menu->mods->mods[mod].available);
    page_test(a,SSA_MENU_MODS,mod);tick(a,SSA_MENU_CONFIRM);CHECK(a->mods_loading && !a->menu->mods);
    wait_browser(a,SSA_MENU_MODS);CHECK(a->menu->selection==mod);
    CHECK(a->menu->mods->mods[mod].enabled && !a->menu->mods->mods[mod].deferred);
    CHECK(a->menu->mods->campaign_count==1 && a->menu->mods->campaigns[0].completed==3);
    /* Clear Data must also prepare deferred graphics instead of silently enabling
     * unvalidated rows, and return to the settings page after the worker joins. */
    browser_clear(a);CHECK(a->mods_loading);wait_browser(a,SSA_MENU_SETTINGS);
    CHECK(!a->menu->mods->campaigns[0].completed);
    /* Enabled original-wall replacements apply only to fresh original levels. */
    page_test(a,SSA_MENU_SINGLE,0);a->menu->level=0;a->menu->loadout=1;CHECK(finish_menu(a));CHECK(a->browser_modified && !a->browser_session && !a->game->room_preview);
    CHECK(browser_return(a));
cleanup:
    browser_close(a);release(a);DestroyWindow(a->window);a->window=NULL;
    CHECK(ssa_win32_audio_close(&a->audio));ssa_native_game_free(a->game);free(a->game);ssa_campaign_preview_free(&a->custom_campaign);ssa_pc_renderer_free(&a->renderer);
    free(a->menu);free(a->map_view);free(a->netricsa);free(a->intermission);free(a->screen_backdrop);free(a->screen_pixels);free(a->rom);free(a);
    UnregisterClassW(CLASS_NAME,wc.hInstance);
    if(argc==4)printf("PASS mod browser: %u checks, animated startup, filtering, locked levels, actual campaign exit, persistence, pause/return, settings and wall mods\n",checks);
    return 0;
}
