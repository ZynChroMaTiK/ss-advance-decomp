#define wmain embedded_graphics_entry
#include "../platform/win32/game.c"
#undef wmain
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"graphics frontend line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void toggle_index(App *a,unsigned index){a->menu->page=a->menu->draw_page=SSA_MENU_MODS;a->menu->selection=index;a->menu->fade_volume=a->menu->fading=0;
    CHECK(ssa_menu_step(a->menu,SSA_MENU_CONFIRM)==1);CHECK(browser_actions(a));CHECK(ssa_menu_step(a->menu,0)==1);}
static void toggle(App *a){toggle_index(a,0);}
static void check_active_menu(App *a,const SsaMenu *original){
    SsaMenu *expected=malloc(sizeof *expected);CHECK(expected);memcpy(expected,original,sizeof *expected);
    ssa_graphics_overrides_menu(&a->mod_library->active_graphics.graphics,expected);
    CHECK(!memcmp(a->menu->tiles,expected->tiles,sizeof expected->tiles));
    CHECK(!memcmp(a->menu->grid,expected->grid,sizeof expected->grid));
    CHECK(!memcmp(a->menu->logo,expected->logo,sizeof expected->logo));
    CHECK(!memcmp(a->menu->canvas.fonts,expected->canvas.fonts,sizeof expected->canvas.fonts));
    CHECK(memcmp(expected->logo,original->logo,sizeof expected->logo));free(expected);
}
static void stack_assets(App *a,const SsaGraphicsOverrides *p,unsigned replaced){
    unsigned actors=0,weapons=0;SsaNativeGame *base=calloc(1,sizeof *base);CHECK(base);
    CHECK(ssa_campaign_preview_begin(&a->custom_campaign,base,a->rom,a->rom_size)==1);
    for(unsigned i=0;i<p->count;++i){const SsaGraphicsRecord *r=&p->records[i];
        if(r->kind==1){const SsaActorImage *actual=ssa_actor_assets_image(&a->game->actor_assets,r->a,r->b);
            const SsaActorImage *original=ssa_actor_assets_image(&base->actor_assets,r->a,r->b);
            CHECK(actual && original && !memcmp(actual->pixels,replaced?r->pixels:original->pixels,r->size));++actors;}
        if(r->kind==2){CHECK(!memcmp(a->game->sprite_assets.images[r->a].tiles,replaced?r->pixels:base->sprite_assets.images[r->a].tiles,r->size));++weapons;}
    }
    CHECK(actors && weapons);
    CHECK(!memcmp(base->sky.pixels,a->game->sky.pixels,sizeof base->sky.pixels));
    CHECK(!memcmp(base->preview_palette,a->game->preview_palette,sizeof base->preview_palette));
    CHECK(base->map.size==a->game->map.size && !memcmp(base->map.data,a->game->map.data,base->map.size));
    for(unsigned f=0;f<2;++f)for(unsigned m=0;m<3;++m){SsaTextureArchive *x=&base->textures.families[f].archives[m],*y=&a->game->textures.families[f].archives[m];
        CHECK(x->count==y->count);for(unsigned i=0;i<x->count;++i){CHECK(x->images[i].width==y->images[i].width && x->images[i].height==y->images[i].height);
            CHECK(!memcmp(x->images[i].pixels,y->images[i].pixels,(size_t)x->images[i].width*x->images[i].height));}}
    ssa_native_game_free(base);free(base);
}
static void stack_check(App *a){
    ModLibrary *b=a->mod_library,*saved;SsaRuntimeMod heritage={0};unsigned campaign=0;
    CHECK(!a->mods_loading && b->ok && b->view.mod_count==2 && b->view.campaign_count==1);
    CHECK(b->view.campaigns[0].mod==0 && b->view.mods[0].enabled && b->view.mods[1].enabled);
    CHECK(!b->textures[0][0]); /* Campaign source declares no graphics replacement. */
    /* Old preference files retain disabled sources and completion bits. */
    {uint8_t data[96];uint32_t sum;FILE *file;
        saved=calloc(1,sizeof *saved);CHECK(saved);saved->view=b->view;
        CHECK(_snwprintf(saved->state_path,32768,L"%ls.legacy",b->state_path)>0);
        saved->record_count=2;memcpy(saved->records[0].key,b->view.mods[0].key,32);
        memcpy(saved->records[1].key,b->view.campaigns[0].identity,32);saved->records[1].kind=1;saved->records[1].value=3;
        CHECK(browser_store(saved));file=_wfopen(saved->state_path,L"rb");CHECK(file && fread(data,1,sizeof data,file)==sizeof data);fclose(file);
        memcpy(data,"SSAMODS1",8);sum=browser_sum(data,92);memcpy(data+92,&sum,4);
        file=_wfopen(saved->state_path,L"wb");CHECK(file && fwrite(data,1,sizeof data,file)==sizeof data);fclose(file);
        saved->record_count=0;browser_read_state(saved);browser_preferences(saved);
        CHECK(saved->record_count==2 && !saved->view.mods[0].enabled && saved->view.campaigns[0].completed==3);
        CHECK(DeleteFileW(saved->state_path));free(saved);
    }
    a->menu->page=a->menu->draw_page=SSA_MENU_MODS;a->menu->selection=1;a->menu->fade_volume=a->menu->fading=0;
    CHECK(render(a) && snapshot(a,L"build/graphics-overrides/mod-order.bmp"));
    CHECK(browser_load_package(a,b->textures[1],&heritage) && heritage.kind==SSA_MOD_GRAPHICS);
    CHECK(browser_start(a,campaign,0));stack_assets(a,&heritage.graphics,1);
    CHECK(browser_retry(a));stack_assets(a,&heritage.graphics,1);
    /* Render the world itself, not the introductory panel's initial fade. */
    a->mod_screen_active=a->net_active=a->map_active=a->story_active=0;
    CHECK(ssa_native_game_step(a->game)==1 && ssa_native_game_prepare_view(a->game)==1);
    for(unsigned mode=0;mode<3;++mode){a->original_renderer=mode==1;a->settings.renderer=mode==2?SSA_RENDER_VULKAN:SSA_RENDER_SOFTWARE;
        CHECK(render(a));if(mode!=1)CHECK(a->renderer.wall_pixels>0);
        if(mode==2)CHECK(snapshot(a,L"build/graphics-overrides/asterion-heritage.bmp"));}
    CHECK(browser_return(a));a->menu->page=a->menu->draw_page=SSA_MENU_MODS;a->menu->selection=0;a->menu->fade_volume=a->menu->fading=0;
    CHECK(ssa_menu_pointer(a->menu,203,43,1)==SSA_MENU_RIGHT);
    CHECK(ssa_menu_step(a->menu,SSA_MENU_RIGHT)==1 && browser_actions(a));
    CHECK(a->menu->selection==1 && b->view.campaigns[0].mod==1 && b->view.mods[0].enabled && b->view.mods[1].enabled);
    saved=calloc(1,sizeof *saved);CHECK(saved);saved->view=b->view;wcscpy_s(saved->state_path,32768,b->state_path);
    browser_swap(saved,0,1);browser_read_state(saved);browser_preferences(saved);
    CHECK(saved->view.campaigns[0].mod==1 && !memcmp(saved->view.mods[0].key,b->view.mods[0].key,32));free(saved);
    CHECK(browser_start(a,campaign,0));stack_assets(a,&heritage.graphics,1);
    CHECK(browser_retry(a));stack_assets(a,&heritage.graphics,1);CHECK(browser_return(a));
    a->menu->page=a->menu->draw_page=SSA_MENU_MODS;a->menu->selection=1;a->menu->fade_volume=a->menu->fading=0;
    CHECK(ssa_menu_step(a->menu,SSA_MENU_LEFT)==1 && browser_actions(a));
    CHECK(b->view.campaigns[0].mod==0);CHECK(browser_start(a,campaign,0));stack_assets(a,&heritage.graphics,1);
    CHECK(browser_return(a));toggle_index(a,1);CHECK(browser_start(a,campaign,0));stack_assets(a,&heritage.graphics,0);
    CHECK(browser_return(a));browser_clear(a);CHECK(b->view.campaigns[0].mod==0 && b->view.mods[1].enabled);
    ssa_runtime_mod_free(&heritage);
}
static void combined_check(App *a){
    ModLibrary *b=a->mod_library;SsaRuntimeMod combined={0};SsaNativeGame *direct=calloc(1,sizeof *direct);
    CHECK(direct && !a->mods_loading && b->ok && b->view.mod_count==1 && b->view.campaign_count==1);
    CHECK(b->view.campaigns[0].mod==0 && b->textures[0][0] && b->view.mods[0].enabled);
    CHECK(browser_load_package(a,b->campaigns[0],&combined) && combined.combined_graphics && combined.graphics.count);
    CHECK(ssa_campaign_preview_begin(&combined.campaign,direct,a->rom,a->rom_size)==1);
    a->runtime_mod=combined;memset(&combined,0,sizeof combined);
    CHECK(browser_apply_walls(a,direct));
    for(unsigned i=0;i<a->runtime_mod.graphics.count;++i){const SsaGraphicsRecord *r=&a->runtime_mod.graphics.records[i];
        if(r->kind==1){const SsaActorImage *im=ssa_actor_assets_image(&direct->actor_assets,r->a,r->b);CHECK(im && !memcmp(im->pixels,r->pixels,r->size));}
        if(r->kind==2)CHECK(!memcmp(direct->sprite_assets.images[r->a].tiles,r->pixels,r->size));}
    ssa_native_game_free(direct);free(direct);combined=a->runtime_mod;memset(&a->runtime_mod,0,sizeof a->runtime_mod);
    CHECK(browser_start(a,0,0));stack_assets(a,&combined.graphics,1);
    CHECK(browser_retry(a));stack_assets(a,&combined.graphics,1);
    CHECK(browser_return(a));toggle(a);CHECK(!b->view.mods[0].enabled && !browser_start(a,0,0));
    toggle(a);CHECK(b->view.mods[0].enabled && browser_start(a,0,0));stack_assets(a,&combined.graphics,1);
    a->mod_screen_active=a->net_active=a->map_active=a->story_active=0;
    CHECK(ssa_native_game_step(a->game)==1 && ssa_native_game_prepare_view(a->game)==1);
    for(unsigned mode=0;mode<3;++mode){a->original_renderer=mode==1;a->settings.renderer=mode==2?SSA_RENDER_VULKAN:SSA_RENDER_SOFTWARE;CHECK(render(a));}
    CHECK(browser_return(a));ssa_runtime_mod_free(&combined);
}
static void original_music_state(App *a,unsigned present,unsigned gain){
    EnterCriticalSection(&a->audio.mutex);
    CHECK((a->audio.mixer.original_tracks[1]!=NULL)==present);
    if(present)CHECK(a->audio.mixer.original_gains[1]==gain);
    LeaveCriticalSection(&a->audio.mutex);
}
static void original_music_check(App *a){
    ModLibrary *b=a->mod_library;SsaRuntimeMod direct={0};
    CHECK(!a->mods_loading && b->ok && b->view.mod_count==2 && b->view.campaign_count==1);
    CHECK(!b->active_graphics.graphics.count && b->view.mods[0].enabled && b->view.mods[1].enabled);
    original_music_state(a,1,32768);
    CHECK(ssa_win32_audio_screen(&a->audio,0,8));
    EnterCriticalSection(&a->audio.mutex);CHECK(a->audio.mixer.original_xm==a->audio.original_tracks[1]);LeaveCriticalSection(&a->audio.mutex);
    toggle_index(a,1);original_music_state(a,1,65536);
    toggle_index(a,0);original_music_state(a,0,0);
    EnterCriticalSection(&a->audio.mutex);CHECK(!a->audio.mixer.original_xm && a->audio.mixer.players[0].count);LeaveCriticalSection(&a->audio.mutex);
    toggle_index(a,0);toggle_index(a,1);original_music_state(a,1,32768);
    browser_swap(b,0,1);b->active_graphics_index=0;CHECK(browser_refresh_graphics(a));original_music_state(a,1,65536);
    CHECK(browser_start(a,0,0));
    EnterCriticalSection(&a->audio.mutex);CHECK(a->audio.mixer.custom_music && !a->audio.mixer.original_xm);LeaveCriticalSection(&a->audio.mutex);
    CHECK(browser_retry(a) && browser_return(a));original_music_state(a,1,65536);
    CHECK(browser_load_package(a,b->campaigns[0],&direct) && direct.original_xm);
    a->runtime_mod=direct;memset(&direct,0,sizeof direct);a->browser_session=0;CHECK(browser_music(a));original_music_state(a,1,65536);
    ssa_runtime_mod_free(&a->runtime_mod);CHECK(browser_music(a));
    /* Audio owns decoded data independently of the merged encoded catalogue. */
    ssa_runtime_mod_free(&b->active_graphics);original_music_state(a,1,65536);
}
static void event_music_check(App *a){
    unsigned changes=0;uint64_t previous=0;
    CHECK(!a->mods_loading && a->mod_library->ok && a->mod_library->view.campaign_count==1);
    CHECK(browser_start(a,0,0) && a->custom_campaign.event_music);
    CHECK(custom_campaign_music(a));
    {unsigned count=a->custom_campaign.event_music_count;uint16_t slot=a->custom_campaign.music_events[0][0];
        a->custom_campaign.event_music_count=65;CHECK(!ssa_win32_audio_prepare_event_music(&a->audio,&a->custom_campaign));
        a->custom_campaign.event_music_count=count;a->custom_campaign.music_events[0][0]=65;
        CHECK(!ssa_win32_audio_prepare_event_music(&a->audio,&a->custom_campaign));a->custom_campaign.music_events[0][0]=slot;}
    EnterCriticalSection(&a->audio.mutex);
    CHECK(a->audio.event_tracks[0] && a->audio.event_tracks[1] && a->audio.mixer.xm==a->audio.xm);
    LeaveCriticalSection(&a->audio.mutex);
    a->game->frame_game.flags|=1;
    for(unsigned i=0;i<4;++i)CHECK(game_tick(a)==1 && !a->music_events_seen);
    a->game->frame_game.flags&=~1u;
    for(unsigned i=0;i<30 && changes<3;++i){CHECK(game_tick(a)==1);
        if(a->music_events_seen!=previous){previous=a->music_events_seen;++changes;
            EnterCriticalSection(&a->audio.mutex);
            CHECK(a->audio.mixer.custom_music);
            CHECK(a->audio.mixer.xm==(changes==1?a->audio.event_tracks[1]:changes==2?NULL:a->audio.event_tracks[0]));
            LeaveCriticalSection(&a->audio.mutex);}}
    CHECK(changes==3 && browser_retry(a) && !a->music_events_seen);
    EnterCriticalSection(&a->audio.mutex);CHECK(a->audio.mixer.xm==a->audio.xm);LeaveCriticalSection(&a->audio.mutex);
    CHECK(browser_return(a));
    for(unsigned i=0;i<64;++i)CHECK(!a->audio.event_tracks[i]);
}
static void sounds_check(App *a){
    CHECK(!a->mods_loading && a->mod_library->ok && a->mod_library->view.mod_count==2 && a->mod_library->view.campaign_count==1);
    CHECK(a->audio.original_sounds.count==1 && a->audio.original_sounds.sounds[7].data);
    CHECK(a->audio.original_sounds.sounds[7].gain==32768);
    toggle_index(a,1);CHECK(a->audio.original_sounds.sounds[7].gain==65536);
    toggle(a);CHECK(!a->audio.original_sounds.count);toggle(a);toggle_index(a,1);CHECK(a->audio.original_sounds.count==1);
    browser_swap(a->mod_library,0,1);a->mod_library->active_graphics_index=0;
    CHECK(browser_refresh_graphics(a) && a->audio.original_sounds.sounds[7].gain==65536);
    CHECK(browser_start(a,0,0) && a->custom_campaign.campaign_sounds && custom_campaign_music(a));
    CHECK(a->audio.campaign_sounds.count==3);
    a->game->frame_game.flags|=1;
    for(unsigned i=0;i<4;++i)CHECK(game_tick(a)==1 && !a->sound_events_seen && !a->emitter_started);
    a->game->frame_game.flags&=~1u;
    unsigned observed=0;
    for(unsigned i=0;i<30 && !a->emitter_stopped;++i){CHECK(game_tick(a)==1);
        if(a->emitter_started && !a->emitter_stopped){unsigned active=0;
            EnterCriticalSection(&a->audio.mutex);
            for(unsigned j=1;j<SSA_AUDIO_PLAYERS;++j){SsaAudioPlayer *p=&a->audio.mixer.players[j];
                if(p->active && p->pcm==&a->audio.campaign_sounds.sounds[2]){CHECK(p->pcm_loop && p->pcm_radius==512);++active;}}
            LeaveCriticalSection(&a->audio.mutex);CHECK(active==1);
            if(!observed){int32_t x=a->game->players[0].entity.body.x;a->game->players[0].entity.body.x=2000*65536;
                CHECK(custom_sounds_tick(a));EnterCriticalSection(&a->audio.mutex);
                for(unsigned j=1;j<SSA_AUDIO_PLAYERS;++j)CHECK(!a->audio.mixer.players[j].active || a->audio.mixer.players[j].pcm!=&a->audio.campaign_sounds.sounds[2]);
                LeaveCriticalSection(&a->audio.mutex);a->game->players[0].entity.body.x=x;CHECK(custom_sounds_tick(a));}
            observed=1;}}
    CHECK(observed && a->emitter_stopped==1 && a->sound_events_seen==7);
    EnterCriticalSection(&a->audio.mutex);
    for(unsigned j=1;j<SSA_AUDIO_PLAYERS;++j)CHECK(!a->audio.mixer.players[j].active || a->audio.mixer.players[j].pcm!=&a->audio.campaign_sounds.sounds[2]);
    LeaveCriticalSection(&a->audio.mutex);
    CHECK(browser_retry(a) && !a->sound_events_seen && !a->emitter_started && !a->emitter_stopped);
    CHECK(browser_return(a) && !a->audio.campaign_sounds.count && a->audio.original_sounds.count==1);
    a->arena=(SsaArenaSession *)1;CHECK(browser_music(a) && !a->audio.original_sounds.count && !a->audio.campaign_sounds.count);
    a->arena=NULL;CHECK(browser_music(a) && a->audio.original_sounds.count==1);
    ssa_runtime_mod_free(&a->mod_library->active_graphics);CHECK(a->audio.original_sounds.sounds[7].data);
}
int wmain(int argc,wchar_t **argv){App *a=calloc(1,sizeof *a);SsaMenu *original=calloc(1,sizeof *original);WNDCLASSEXW wc={0};uint64_t deadline;unsigned mode;
    CHECK((argc==4 || argc==5) && a && original);a->rom_path=argv[1];a->mods_directory=argv[2];CHECK(read_rom(a,argv[1]));wcscpy_s(a->profile.path,32768,argv[3]);
    a->game=calloc(1,sizeof *a->game);a->settings=(SsaSettings)SSA_SETTINGS_DEFAULT;a->settings.renderer=SSA_RENDER_SOFTWARE;a->settings.display_mode=SSA_DISPLAY_WINDOWED;
    a->render_width=720;a->render_height=480;a->startup_test=1;
    CHECK(a->game && ssa_native_game_init(a->game,a->rom,a->rom_size,0)==1 && ssa_menu_init(original,a->rom,a->rom_size,0)==1);
    CHECK(ssa_win32_audio_open(&a->audio,a->rom,a->rom_size,0,1,0));a->vulkan=ssa_vulkan_open();CHECK(a->vulkan);
    a->bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);a->bitmap.bmiHeader.biWidth=240;a->bitmap.bmiHeader.biHeight=-160;a->bitmap.bmiHeader.biPlanes=1;a->bitmap.bmiHeader.biBitCount=32;
    wc.cbSize=sizeof wc;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(NULL);wc.lpszClassName=CLASS_NAME;CHECK(RegisterClassExW(&wc));
    a->window=CreateWindowExW(0,CLASS_NAME,L"Graphics mod test",WS_OVERLAPPEDWINDOW,0,0,720,520,NULL,NULL,wc.hInstance,a);CHECK(a->window);
    CHECK(begin_menu(a) && browser_begin(a));a->menu_wait_ticks=30;deadline=GetTickCount64()+90000;
    while(a->mods_loading && GetTickCount64()<deadline){CHECK(browser_poll(a));Sleep(2);}
    if(argc==5 && !wcscmp(argv[4],L"original-music")){original_music_check(a);goto done;}
    if(argc==5 && !wcscmp(argv[4],L"event-music")){event_music_check(a);goto done;}
    if(argc==5 && !wcscmp(argv[4],L"sounds")){sounds_check(a);goto done;}
    if(argc==5 && !wcscmp(argv[4],L"combined")){combined_check(a);goto done;}
    if(argc==5 && !wcscmp(argv[4],L"stack")){stack_check(a);goto done;}
    if(argc==5){ModLibrary *b=a->mod_library;SsaNativeGame *rome=calloc(1,sizeof *rome);unsigned family;
        CHECK(!a->mods_loading && b->ok && b->view.mod_count==3 && rome);
        CHECK(b->families[0]==1 && b->families[1]==2 && b->families[2]==3);
        CHECK(b->kinds[0]==SSA_MOD_GRAPHICS && b->kinds[1]==SSA_MOD_GRAPHICS);
        CHECK(b->view.mods[0].enabled && b->view.mods[1].enabled && b->view.mods[2].enabled);
        CHECK(ssa_native_game_init(rome,a->rom,a->rom_size,6)==1);
        for(family=0;family<2;++family){SsaNativeGame *g=family?rome:a->game;
            CHECK(browser_apply_walls(a,g) && a->browser_modified);
            CHECK(b->active_graphics_index==1);
            for(unsigned j=0;j<b->active_graphics.graphics.count;++j){const SsaGraphicsRecord *r=&b->active_graphics.graphics.records[j];
                if(r->kind!=0)continue;
                const SsaTextureImage *im=ssa_texture_assets_image(&g->textures,r->a,r->b/3,r->b%3);
                CHECK(im && !memcmp(im->pixels,r->pixels,r->size));}
        }
        toggle_index(a,2);CHECK(b->view.mods[0].enabled && b->view.mods[1].enabled && !b->view.mods[2].enabled);
        toggle_index(a,0);CHECK(!b->view.mods[0].enabled && !b->view.mods[2].enabled);toggle_index(a,0);
        CHECK(b->view.mods[0].enabled && b->view.mods[1].enabled);
        CHECK(!memcmp(a->menu->tiles,original->tiles,sizeof original->tiles));
        ssa_native_game_free(rome);free(rome);goto done;
    }
    CHECK(!a->mods_loading && a->mod_library->ok && a->menu->mods->mod_count==1 && a->menu->mods->mods[0].enabled);
    check_active_menu(a,original);
    a->menu->page=a->menu->draw_page=SSA_MENU_MAIN;a->menu->fade_volume=a->menu->fading=a->menu->offset=0;
    CHECK(render(a) && snapshot(a,L"build/graphics-overrides/menu-enabled.bmp"));
    toggle(a);CHECK(!a->menu->mods->mods[0].enabled && !memcmp(a->menu->tiles,original->tiles,sizeof original->tiles));
    CHECK(!memcmp(a->menu->logo,original->logo,sizeof original->logo) && !memcmp(a->menu->canvas.fonts,original->canvas.fonts,sizeof original->canvas.fonts));
    toggle(a);CHECK(a->menu->mods->mods[0].enabled);check_active_menu(a,original);
    toggle(a);CHECK(!a->menu->mods->mods[0].enabled);browser_clear(a);
    CHECK(a->menu->mods->mods[0].enabled);check_active_menu(a,original);
    CHECK(browser_apply_walls(a,a->game) && a->browser_modified);a->menu_active=0;a->game->surface_decals_enabled=1;CHECK(ssa_native_game_tick(a->game)==1);
    for(mode=0;mode<3;++mode){wchar_t path[160];a->original_renderer=mode==1;a->settings.renderer=mode==2?SSA_RENDER_VULKAN:SSA_RENDER_SOFTWARE;
        CHECK(render(a));swprintf(path,160,L"build/graphics-overrides/game-%u.bmp",mode);CHECK(snapshot(a,path));}
    a->game->hud_style=SSA_HUD_CLASSIC;CHECK(begin_intermission(a,0));
    CHECK(!memcmp(a->intermission->text.fonts,a->menu->canvas.fonts,sizeof a->intermission->text.fonts));
done:browser_close(a);DestroyWindow(a->window);CHECK(ssa_win32_audio_close(&a->audio));ssa_vulkan_close(a->vulkan);
    ssa_pc_renderer_free(&a->renderer);ssa_native_game_free(a->game);free(a->game);ssa_campaign_preview_free(&a->custom_campaign);
    free(a->mod_screen);free(a->netricsa);free(a->map_view);free(a->story);free(a->menu);free(a->intermission);free(a->screen_backdrop);free(a->screen_pixels);free(a->rom);free(original);free(a);
    UnregisterClassW(CLASS_NAME,wc.hInstance);printf("PASS graphics frontend: %u checks, %s\n",checks,argc==5?"ordered layers, campaign preservation, saved order, toggles and renderers":"startup application, toggling/restoration, original level and three renderers");return 0;
}
