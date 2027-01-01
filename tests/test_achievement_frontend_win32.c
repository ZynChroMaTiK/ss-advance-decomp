#define wmain embedded_achievement_entry
#include "../platform/win32/game.c"
#undef wmain
static unsigned checks;
static void achievement_capture(const uint32_t *pixels,unsigned mode,unsigned kind,unsigned width,unsigned height){
    const char *dir=getenv("SSA_ACHIEVEMENT_CAPTURE_DIR");if(!dir)return;
    char path[1024];snprintf(path,sizeof path,"%s/gameplay-%u-%u-%ux%u.ppm",dir,mode,kind,width,height);
    FILE *f=fopen(path,"wb");if(!f){fprintf(stderr,"capture open failed\n");exit(1);}
    fprintf(f,"P6\n%u %u\n255\n",width,height);
    for(unsigned i=0;i<width*height;++i){unsigned c=pixels[i];unsigned char rgb[3]={(c>>16)&255,(c>>8)&255,c&255};
        if(fwrite(rgb,1,3,f)!=3)exit(1);}
    if(fclose(f))exit(1);
}
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"achievement frontend line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void reset_notifications(App *a,uint64_t unlocked){
    memset(&a->achievement_queue,0,sizeof a->achievement_queue);a->achievement_toast_until=0;
    ssa_achievement_queue_push(&a->achievement_queue,unlocked);
}
static void clear_data(const App *source){
    /* All disk work is confined to this temporary achievement profile. */
    static App a;static SsaAchievementStore reopened;
    wchar_t directory[MAX_PATH],path[MAX_PATH],lock_path[MAX_PATH];SsaAchievements empty={0};SsaAchievementTracker empty_tracker={0};
    CHECK(GetTempPathW(MAX_PATH,directory) && GetTempFileNameW(directory,L"ach",0,path) && DeleteFileW(path));
    CHECK(ssa_win32_achievements_open(&a.achievement_store,path,1));
    a.settings=(SsaSettings)SSA_SETTINGS_DEFAULT;a.achievements_ready=1;a.menu=calloc(1,sizeof *a.menu);CHECK(a.menu);
    CHECK(ssa_menu_init(a.menu,source->rom,source->rom_size,0)==1);a.menu->achievements=&a.achievement_store.data;
    a.menu->fading=a.menu->fade_volume=0;a.menu->offset=0;
    CHECK(ssa_level_progress_complete(&a.level_progress,ssa_advance_progress_key,12,3,0,2)==1);
    CHECK(ssa_level_progress_complete(&a.level_progress,ssa_advance_progress_key,12,5,SSA_ENEMY_BALANCE_SE1,5)==1);
    a.achievement_store.data.unlocked=ssa_achievement_mask()|(UINT64_C(1)<<SSA_ACH_PARTY_ONE);
    for(unsigned i=0;i<SSA_ACH_COUNTERS;++i)a.achievement_store.data.counters[i]=1000;
    a.achievement_store.data.base_levels=a.achievement_store.data.par_levels=a.achievement_store.data.mental_levels=0xfff;
    a.achievement_store.data.enemy_types=0xfff;a.achievement_store.data.time_strike_blanks=10;a.achievement_store.data.cannon_gunrillas=10;
    CHECK(ssa_win32_achievements_store(&a.achievement_store));SsaAchievements progress=a.achievement_store.data;
    a.achievement_tracker.active=a.achievement_tracker.tommy_window=1;
    reset_notifications(&a,ssa_achievement_mask());CHECK(achievement_layer_at(&a,NULL,100)==&a.achievement_toast && a.achievement_queue.count);
    a.menu->page=a.menu->draw_page=SSA_MENU_SETTINGS;a.menu->selection=9;
    CHECK(ssa_menu_step(a.menu,SSA_MENU_CONFIRM)==1 && a.menu->selection==1);
    CHECK(ssa_menu_step(a.menu,SSA_MENU_CONFIRM)==1 && !a.menu->clear_requested);
    CHECK(!memcmp(&progress,&a.achievement_store.data,sizeof progress));
    CHECK(ssa_menu_step(a.menu,SSA_MENU_CONFIRM)==1 && ssa_menu_step(a.menu,SSA_MENU_BACK)==1 && !a.menu->clear_requested);
    /* Failure preserves the achievements and reports through Clear Data. */
    CHECK(swprintf(lock_path,MAX_PATH,L"%ls.lock",path)>0);
    HANDLE lock=CreateFileW(lock_path,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_ALWAYS,FILE_FLAG_DELETE_ON_CLOSE,NULL);CHECK(lock!=INVALID_HANDLE_VALUE);
    save_change(&a,SSA_SAVE_CLEAR,0);CHECK(a.menu_notice_ticks && !memcmp(&progress,&a.achievement_store.data,sizeof progress));
    CHECK(a.achievement_queue.count && a.achievement_toast_until && a.achievement_tracker.active);CHECK(CloseHandle(lock));
    CHECK(ssa_menu_step(a.menu,SSA_MENU_CONFIRM)==1 && ssa_menu_step(a.menu,SSA_MENU_UP)==1);
    CHECK(ssa_menu_step(a.menu,SSA_MENU_CONFIRM)==1 && a.menu->clear_requested);
    save_change(&a,SSA_SAVE_CLEAR,0);
    CHECK(!a.level_progress.count && a.menu->level_progress==&a.level_progress);
    CHECK(!memcmp(&a.achievement_store.data,&empty,sizeof empty) && !memcmp(&a.achievement_store.committed,&empty,sizeof empty));
    CHECK(!memcmp(&a.achievement_tracker,&empty_tracker,sizeof empty_tracker));
    CHECK(!a.achievement_queue.count && !a.achievement_queue.seen && !a.achievement_toast_until && !achievement_layer_at(&a,NULL,101));
    CHECK(a.menu->achievements==&a.achievement_store.data && !ssa_achievement_count(a.menu->achievements) && !ssa_achievement_shirtless_unlocked(a.menu->achievements));
    achievement_service(&a,200,1);CHECK(ssa_win32_achievements_open(&reopened,path,1) && !memcmp(&reopened.data,&empty,sizeof empty));
    achievement_event(&a,SSA_ACH_XM);CHECK(a.achievement_queue.count==1 && achievement_layer_at(&a,NULL,201)==&a.achievement_toast);
    achievement_service(&a,202,1);CHECK(ssa_win32_achievements_open(&reopened,path,1) && reopened.data.unlocked==(UINT64_C(1)<<SSA_ACH_XM) && !reopened.data.counters[SSA_ACH_KILLS]);
    CHECK(DeleteFileW(path));free(a.menu);a.menu=NULL;
}
static void popup_option(App *a){
    SsaSettings saved=a->settings;SsaMenu *menu=malloc(sizeof *menu);SsaNativeGame *world=malloc(sizeof *world);
    SsaAchievementStore store=a->achievement_store;SsaAchievementTracker tracker=a->achievement_tracker;
    CHECK(menu && world && !a->profile.enabled);*menu=*a->menu;*world=*a->game;
    a->settings.renderer=SSA_RENDER_SOFTWARE;a->settings.achievement_popups=1;a->menu->settings=a->settings;
    a->menu->page=a->menu->draw_page=SSA_MENU_EXTRA;a->menu->selection=11;a->achievements_ready=1;
    reset_notifications(a,(UINT64_C(1)<<SSA_ACH_THOUSAND)|(UINT64_C(1)<<SSA_ACH_BESTIARY));
    CHECK(achievement_layer_at(a,NULL,100)==&a->achievement_toast && a->achievement_queue.count==1);
    CHECK(ssa_menu_step(a->menu,SSA_MENU_CONFIRM)==1);settings_change(a);
    CHECK(!a->settings.achievement_popups && !a->achievement_queue.count && !a->achievement_toast_until && !a->failed);
    wchar_t directory[MAX_PATH],path[MAX_PATH];SsaSettings loaded;
    CHECK(GetTempPathW(MAX_PATH,directory) && GetTempFileNameW(directory,L"ssa",0,path));
    CHECK(ssa_win32_settings_write(&a->settings,path) && ssa_win32_settings_read(&loaded,path));
    CHECK(ssa_settings_equal(&loaded,&a->settings) && !loaded.achievement_popups);
    SsaUiOverlay *base=calloc(1,sizeof *base);CHECK(base);base->tint=1;base->pixels[0]=0x1234567;
    for(unsigned mode=SSA_ACH_SOLO;mode<=SSA_ACH_DEATHMATCH;++mode){
        memset(&a->achievement_store.data,0,sizeof a->achievement_store.data);memset(&a->achievement_tracker,0,sizeof a->achievement_tracker);
        reset_notifications(a,0);a->achievement_save_at=UINT64_MAX;
        SsaNativeGame *g=a->game;g->local_player=0;g->player_count=mode==SSA_ACH_SOLO?1:2;
        g->damage.god_mode=0;g->players[0].inventory.health=100;g->frags[0]=0;g->damage.winner=0;
        memset(g->damage.enemy_kills,0,sizeof g->damage.enemy_kills);memset(g->combat.milestones[0].enemy_kills,0,sizeof g->combat.milestones[0].enemy_kills);
        achievement_observe(a,g,mode,900+mode,0,0);++g->frame_game.counter;
        g->damage.enemy_kills[0]=g->combat.milestones[0].enemy_kills[0]=1000;g->frags[0]=1;
        achievement_observe(a,g,mode,900+mode,0,0);
        unsigned id=mode==SSA_ACH_DEATHMATCH?SSA_ACH_FIRST_FRAG:SSA_ACH_THOUSAND;
        CHECK((a->achievement_store.data.unlocked>>id)&1);
        CHECK(!a->achievement_queue.count && !a->achievement_save_at);
        for(unsigned menu_active=0;menu_active<2;++menu_active){a->menu_active=menu_active;
            CHECK(!achievement_layer_at(a,NULL,500) && achievement_layer_at(a,base,500)==base);
            CHECK(base->tint==1 && base->pixels[0]==0x1234567);
        }
    }
    /* Menu-triggered awards still save; re-enabling never replays old awards. */
    a->achievement_store.data.unlocked&=~(UINT64_C(1)<<SSA_ACH_XM);a->achievement_save_at=UINT64_MAX;
    achievement_event(a,SSA_ACH_XM);CHECK((a->achievement_store.data.unlocked>>SSA_ACH_XM)&1);
    CHECK(!a->achievement_queue.count && !a->achievement_save_at);
    achievement_service(a,600,1);CHECK(!memcmp(&a->achievement_store.data,&a->achievement_store.committed,sizeof a->achievement_store.data));
    CHECK(ssa_menu_step(a->menu,SSA_MENU_RIGHT)==1);settings_change(a);
    CHECK(a->settings.achievement_popups && !achievement_layer_at(a,NULL,1000));
    CHECK(ssa_win32_settings_write(&a->settings,path) && ssa_win32_settings_read(&loaded,path));
    CHECK(ssa_settings_equal(&loaded,&a->settings) && loaded.achievement_popups);CHECK(DeleteFileW(path));
    achievement_notify(a,UINT64_C(1)<<SSA_ACH_XM);CHECK(!a->achievement_queue.count);
    a->achievement_store.data.unlocked&=~(UINT64_C(1)<<SSA_ACH_SHIRTLESS);achievement_event(a,SSA_ACH_SHIRTLESS);
    CHECK(achievement_layer_at(a,NULL,1001)==&a->achievement_toast);
    *a->menu=*menu;*a->game=*world;a->settings=saved;a->achievement_store=store;a->achievement_tracker=tracker;
    a->menu_active=0;reset_notifications(a,0);free(base);free(world);free(menu);
}
static void par_observations(App *a){
    const unsigned targets[12]={120,300,300,420,360,360,300,360,360,360,360,360};
    SsaNativeGame *g=a->game,*copy=malloc(sizeof *g),*snapshot=malloc(sizeof *g);CHECK(copy && snapshot);memcpy(copy,g,sizeof *g);
    SsaAchievementStore saved_store=a->achievement_store;SsaAchievementTracker saved_tracker=a->achievement_tracker;SsaAchievementQueue saved_queue=a->achievement_queue;
    CHECK(!ssa_completion_par_seconds(NULL,a->rom_size,0) && !ssa_completion_par_seconds(a->rom,1,0) && !ssa_completion_par_seconds(a->rom,a->rom_size,12));
    for(unsigned map=0;map<12;++map){
        SsaCompletion tally;int16_t ammo[8]={0};CHECK(ssa_completion_init(&tally,a->rom,a->rom_size,map,1,0,0,0,0,ammo)==1);
        CHECK(tally.par_seconds==targets[map] && ssa_completion_par_seconds(a->rom,a->rom_size,map)==targets[map]);
    }
    for(unsigned mode=SSA_ACH_SOLO;mode<=SSA_ACH_COOP;++mode)for(unsigned classic=0;classic<2;++classic)
    for(unsigned difficulty=0;difficulty<(classic?6u:3u);++difficulty){
        CHECK(ssa_native_game_balance(g,classic?SSA_ENEMY_BALANCE_SE1:0,difficulty,0)==1);
        for(unsigned map=0;map<12;++map)for(unsigned boundary=0;boundary<3;++boundary){
            memset(&a->achievement_store.data,0,sizeof a->achievement_store.data);memset(&a->achievement_tracker,0,sizeof a->achievement_tracker);
            g->coop_original=mode==SSA_ACH_COOP;g->frame_game.counter=mode==SSA_ACH_COOP?targets[map]*60-2:1000000;
            g->frame_game.elapsed=mode==SSA_ACH_COOP?0:targets[map]*60-2;
            achievement_observe(a,g,mode,100,map,0);
            if(mode==SSA_ACH_COOP)g->frame_game.counter=targets[map]*60-1+boundary;
            else{++g->frame_game.counter;g->frame_game.elapsed=targets[map]*60-1+boundary;}
            memcpy(snapshot,g,sizeof *g);achievement_observe(a,g,mode,100,map,1);CHECK(!memcmp(snapshot,g,sizeof *g));
            CHECK(a->achievement_store.data.par_levels==((difficulty>=(classic?2u:1u) && !boundary)?1u<<map:0));
        }
    }
    memcpy(g,copy,sizeof *g);a->achievement_store=saved_store;a->achievement_tracker=saved_tracker;a->achievement_queue=saved_queue;free(snapshot);free(copy);
}
static void observations(App *a){
    SsaNativeGame *g=a->game,*copy=malloc(sizeof *g);CHECK(copy);memcpy(copy,g,sizeof *g);
    a->achievements_ready=1;achievement_observe(a,g,SSA_ACH_SOLO,1,0,0);CHECK(!a->achievement_store.data.unlocked);
    CHECK(game_tick(a)==1);CHECK(a->achievement_tracker.active && a->achievement_tracker.previous.tick==g->frame_game.counter);
    /* Controlled observer fixtures use the actual native storage mapping. */
    g->local_player=1;g->player_count=2;g->players[0].inventory.health=1;g->players[1].inventory.health=200;
    g->players[1].inventory.stat_c4=100;g->players[1].inventory.stat_c6=100;g->weapon.shot_serial=100;g->remote_weapons[0].shot_serial=10000;
    achievement_observe(a,g,SSA_ACH_COOP,2,0,0);++g->frame_game.counter;++g->weapon.shot_serial;++g->damage.enemy_kills[0];
    SsaNativeGame *snapshot=malloc(sizeof *snapshot);CHECK(snapshot);memcpy(snapshot,g,sizeof *g);
    achievement_observe(a,g,SSA_ACH_COOP,2,0,0);CHECK(!memcmp(g,snapshot,sizeof *g));
    CHECK(a->achievement_store.data.counters[SSA_ACH_LEGACY_SHOTS]==0 && !a->achievement_store.data.counters[SSA_ACH_KILLS] && !a->achievement_store.data.enemy_types);
    CHECK(!a->achievement_store.data.unlocked);SsaAchievements saved=a->achievement_store.data;
    ++g->frame_game.counter;g->players[1].inventory.health=0;achievement_observe(a,g,SSA_ACH_COOP,2,0,0);
    ++g->frame_game.counter;g->players[1].inventory.health=100;achievement_observe(a,g,SSA_ACH_COOP,2,0,0);
    CHECK(!memcmp(&saved,&a->achievement_store.data,sizeof saved));
    CHECK(a->achievement_tracker.active_ticks==3);
    achievement_observe(a,g,SSA_ACH_COOP,2,0,1);CHECK(a->achievement_store.data.counters[SSA_ACH_COOP_LEVELS]==1);
    CHECK(!(a->achievement_store.data.unlocked&~ssa_achievement_mask()));
    achievement_observe(a,g,SSA_ACH_DEATHMATCH,3,0,0);++g->frame_game.counter;g->damage.winner=2;g->frags[1]=5;
    achievement_observe(a,g,SSA_ACH_DEATHMATCH,3,0,1);CHECK(a->achievement_store.data.counters[SSA_ACH_WINS]==1 && a->achievement_store.data.counters[SSA_ACH_FRAGS]==5);
    /* Controlled base co-op completions exercise the real observer adapter. */
    g->coop_original=1;
    for(unsigned map=0;map<12;++map){achievement_observe(a,g,SSA_ACH_COOP,10+map,map,0);++g->frame_game.counter;
        if(map==5)++g->damage.enemy_kills[10];if(map==11)++g->damage.enemy_kills[11];
        memcpy(snapshot,g,sizeof *g);achievement_observe(a,g,SSA_ACH_COOP,10+map,map,1);CHECK(!memcmp(snapshot,g,sizeof *g));}
    CHECK((a->achievement_store.data.unlocked&((UINT64_C(1)<<SSA_ACH_EGYPT)|(UINT64_C(1)<<SSA_ACH_ROME)))==
        ((UINT64_C(1)<<SSA_ACH_EGYPT)|(UINT64_C(1)<<SSA_ACH_ROME)));
    CHECK(!(a->achievement_store.data.unlocked&((UINT64_C(1)<<SSA_ACH_SPHINX)|(UINT64_C(1)<<SSA_ACH_WOLFIATOR))));
    CHECK(!a->achievement_store.data.counters[SSA_ACH_KILLS] && !a->achievement_store.data.enemy_types);
    /* All roster sizes, including hosting alone, ignore shared team totals.
     * The separate personal-kill fixture covers each local player's counters. */
    const unsigned rosters[]={1,2,16};g->local_player=0;
    for(unsigned n=0;n<3;++n){g->player_count=rosters[n];
        achievement_observe(a,g,SSA_ACH_COOP,30+n,0,0);++g->frame_game.counter;
        for(unsigned i=0;i<12;++i)g->damage.enemy_kills[i]+=1000;
        memcpy(snapshot,g,sizeof *g);achievement_observe(a,g,SSA_ACH_COOP,30+n,0,0);CHECK(!memcmp(snapshot,g,sizeof *g));
        CHECK(!a->achievement_store.data.counters[SSA_ACH_KILLS] && !a->achievement_store.data.enemy_types && a->achievement_store.data.counters[SSA_ACH_FRAGS]==5);
    }
    g->player_count=1;achievement_observe(a,g,SSA_ACH_SOLO,40,0,0);++g->frame_game.counter;
    for(unsigned i=0;i<12;++i)++g->damage.enemy_kills[i];g->damage.enemy_kills[0]+=988;
    memcpy(snapshot,g,sizeof *g);achievement_observe(a,g,SSA_ACH_SOLO,40,0,0);CHECK(!memcmp(snapshot,g,sizeof *g));
    CHECK(a->achievement_store.data.counters[SSA_ACH_KILLS]==1000 && a->achievement_store.data.enemy_types==0xfff);
    CHECK((a->achievement_store.data.unlocked&((UINT64_C(1)<<SSA_ACH_THOUSAND)|(UINT64_C(1)<<SSA_ACH_BESTIARY)))==
        ((UINT64_C(1)<<SSA_ACH_THOUSAND)|(UINT64_C(1)<<SSA_ACH_BESTIARY)));
    achievement_service(a,GetTickCount64(),1);CHECK(!memcmp(&a->achievement_store.data,&a->achievement_store.committed,sizeof a->achievement_store.data));
    memcpy(g,copy,sizeof *g);free(snapshot);free(copy);
}
static void hidden_observations(App *a){
    SsaNativeGame *saved=a->game;a->game=calloc(1,sizeof *a->game);CHECK(a->game);
    SsaAchievements original=a->achievement_store.data;SsaAchievementTracker tracker=a->achievement_tracker;SsaAchievementQueue queue=a->achievement_queue;
    CHECK(ssa_native_game_init_campaign(a->game,a->rom,a->rom_size,0,1,NULL)==1);
    SsaNativeGame *g=a->game;
    for(unsigned observer=0;observer<2;++observer){
        memset(&a->achievement_store.data,0,sizeof a->achievement_store.data);memset(&a->achievement_tracker,0,sizeof a->achievement_tracker);
        g->local_player=observer;g->player_count=2;g->players[observer].inventory.health=100;
        achievement_observe(a,g,SSA_ACH_COOP,55+observer,0,0);
        ++g->frame_game.counter;++g->projectiles.boss_infections[1-observer];achievement_observe(a,g,SSA_ACH_COOP,55+observer,0,0);
        CHECK(!((a->achievement_store.data.unlocked>>SSA_ACH_BOSS_PRION)&1));
        ++g->frame_game.counter;++g->projectiles.boss_infections[observer];achievement_observe(a,g,SSA_ACH_COOP,55+observer,0,0);
        CHECK((a->achievement_store.data.unlocked>>SSA_ACH_BOSS_PRION)&1);
        ++g->frame_game.counter;++g->projectiles.werebull_infections[1-observer];achievement_observe(a,g,SSA_ACH_COOP,55+observer,0,0);
        CHECK(!((a->achievement_store.data.unlocked>>SSA_ACH_WEREBULL_PRION)&1));
        ++g->frame_game.counter;++g->projectiles.werebull_infections[observer];achievement_observe(a,g,SSA_ACH_COOP,55+observer,0,0);
        CHECK((a->achievement_store.data.unlocked>>SSA_ACH_WEREBULL_PRION)&1);
        ++g->frame_game.counter;++g->combat.milestones[1-observer].rocket_crabs;achievement_observe(a,g,SSA_ACH_COOP,55+observer,0,0);
        CHECK(!((a->achievement_store.data.unlocked>>SSA_ACH_ROCKET_CRAB)&1));
        ++g->frame_game.counter;++g->combat.milestones[observer].rocket_crabs;achievement_observe(a,g,SSA_ACH_COOP,55+observer,0,0);
        CHECK((a->achievement_store.data.unlocked>>SSA_ACH_ROCKET_CRAB)&1);
    }
    g->local_player=0;g->player_count=1;
    memset(&a->achievement_store.data,0,sizeof a->achievement_store.data);memset(&a->achievement_tracker,0,sizeof a->achievement_tracker);
    g->players[0].inventory.weapons|=1u<<8;g->players[0].inventory.ammo[8]=10;
    CHECK(ssa_native_game_select_weapon(g,9)==1);g->player.pitch=14000;g->player.free_aim=1;
    ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
    for(unsigned tick=0;tick<1000;++tick){
        achievement_observe(a,g,SSA_ACH_SOLO,70,0,0);
        CHECK(ssa_pc_input_runtime_button(&g->input_runtime,1,tick%100==50)==1);
        CHECK(ssa_native_game_tick(g)==1);achievement_observe(a,g,SSA_ACH_SOLO,70,0,0);
        if(tick<950)CHECK(!((a->achievement_store.data.unlocked>>SSA_ACH_BLANK)&1));
        if(tick==99)CHECK(a->achievement_store.data.time_strike_blanks==1);
        if(tick==899)CHECK(a->achievement_store.data.time_strike_blanks==9);
    }
    CHECK(((a->achievement_store.data.unlocked>>SSA_ACH_BLANK)&1) && a->achievement_store.data.time_strike_blanks==10);
    CHECK(!g->weapon_game.shots[8] && g->players[0].inventory.ammo[8]==10);
    ssa_native_game_free(g);free(g);a->game=saved;
    a->achievement_store.data=original;a->achievement_tracker=tracker;a->achievement_queue=queue;
}
static void music_setting_event(App *a){
    SsaMenu *saved_menu=a->menu;SsaSettings saved=a->settings;SsaAchievements original=a->achievement_store.data;SsaAchievementQueue queue=a->achievement_queue;
    a->menu=calloc(1,sizeof *a->menu);CHECK(a->menu);a->menu->settings=a->settings;a->menu->page=SSA_MENU_SETTINGS;
    a->achievement_store.data.unlocked&=~(UINT64_C(1)<<SSA_ACH_XM);
    a->menu->settings.music_style=SSA_MUSIC_XM;settings_change(a);
    CHECK(a->settings.music_style==SSA_MUSIC_ORIGINAL && !((a->achievement_store.data.unlocked>>SSA_ACH_XM)&1));
    /* Exercise the real commit without a device, audio thread or playback. */
    CHECK(ssa_audio_init(&a->audio.mixer,a->rom,a->rom_size,48000)==1);
    InitializeCriticalSection(&a->audio.mutex);a->audio.synchronized=1;
    a->menu->settings.music_style=SSA_MUSIC_XM;settings_change(a);
    CHECK(!a->failed && a->settings.music_style==SSA_MUSIC_XM && ((a->achievement_store.data.unlocked>>SSA_ACH_XM)&1));
    a->achievement_store.data.unlocked&=~(UINT64_C(1)<<SSA_ACH_XM);settings_change(a);
    CHECK(!((a->achievement_store.data.unlocked>>SSA_ACH_XM)&1)); /* Saved XM alone grants nothing. */
    a->audio.synchronized=0;DeleteCriticalSection(&a->audio.mutex);ssa_audio_reset(&a->audio.mixer);memset(&a->audio,0,sizeof a->audio);
    free(a->menu);a->menu=saved_menu;a->settings=saved;CHECK(ssa_native_game_apply_settings(a->game,&saved)==1);
    a->achievement_store.data=original;a->achievement_queue=queue;
}
static void notification_queue(App *a){
    SsaAchievements original=a->achievement_store.data;reset_notifications(a,0);
    a->achievement_store.data.unlocked&=~(UINT64_C(1)<<SSA_ACH_XM);
    achievement_event(a,SSA_ACH_XM);CHECK(a->achievement_queue.count==1);
    uint64_t batch=(UINT64_C(1)<<SSA_ACH_EGYPT)|(UINT64_C(1)<<SSA_ACH_FIRST_FRAG);
    ssa_achievement_queue_push(&a->achievement_queue,batch);
    SsaAchievementQueue queued=a->achievement_queue;CHECK(queued.count==3);
    SsaUiOverlay *expected=calloc(1,sizeof *expected),*base=calloc(1,sizeof *base);CHECK(expected && base);
    base->pixels[150*240+20]=0x1ff00ff;
    /* Modal screens retain every pending award; failed construction retries the
     * same head without starting its lifetime or losing later unlocks. */
    a->screen_active=1;CHECK(achievement_layer_at(a,base,9000)==base);a->screen_active=0;
    a->coop.confirm_leave=1;CHECK(achievement_layer_at(a,base,9000)==base);a->coop.confirm_leave=0;
    a->achievements_ready=0;CHECK(achievement_layer_at(a,base,9000)==base);a->achievements_ready=1;
    unsigned loaded=a->menu->canvas.loaded;a->menu->canvas.loaded=0;
    CHECK(achievement_layer_at(a,base,9000)==base && !a->achievement_toast_until);
    CHECK(!memcmp(&queued,&a->achievement_queue,sizeof queued));a->menu->canvas.loaded=loaded;
    a->menu_active=1;
    CHECK(achievement_layer_at(a,NULL,10000)==&a->achievement_toast && a->achievement_queue.count==2);
    CHECK(ssa_menu_achievement_toast(a->menu,SSA_ACH_XM,expected));
    CHECK(!memcmp(expected,&a->achievement_foreground,sizeof *expected));
    /* Newly unlocked low IDs wait behind earlier high IDs, including a batch.
     * Repeated active/pending IDs do not restart or duplicate any dialog. */
    achievement_event(a,SSA_ACH_XM);
    ssa_achievement_queue_push(&a->achievement_queue,batch|(UINT64_C(1)<<SSA_ACH_XM)|(UINT64_C(1)<<SSA_ACH_THOUSAND));
    queued=a->achievement_queue;CHECK(queued.count==3);
    for(unsigned i=0;i<3500;i+=17){
        a->menu_active=i&1; /* Crossing menu/gameplay never restarts the toast. */
        CHECK(achievement_layer_at(a,NULL,10000+i)==&a->achievement_toast);
        CHECK(a->achievement_toast_started==10000 && a->achievement_toast_until==13500);
        CHECK(!memcmp(expected,&a->achievement_foreground,sizeof *expected));
        CHECK(!memcmp(&queued,&a->achievement_queue,sizeof queued));
    }
    const unsigned ids[]={SSA_ACH_EGYPT,SSA_ACH_FIRST_FRAG,SSA_ACH_THOUSAND};
    for(unsigned i=0;i<3;++i){
        a->menu_active=i!=1;
        uint64_t now=13500+i*3500;
        CHECK(achievement_layer_at(a,base,now)==&a->achievement_composed);
        CHECK(a->achievement_queue.count==2-i && a->achievement_toast_started==now && a->achievement_toast_until==now+3500);
        CHECK(ssa_menu_achievement_toast(a->menu,ids[i],expected));
        CHECK(!memcmp(expected,&a->achievement_foreground,sizeof *expected));
        CHECK(ssa_menu_achievement_animate(a->menu,&a->achievement_foreground,a->menu->scroll&511,expected));
        CHECK(!memcmp(expected,&a->achievement_toast,sizeof *expected));
        CHECK(a->achievement_composed.pixels[150*240+20]==base->pixels[150*240+20]);
        CHECK(achievement_layer_at(a,NULL,now+3499)==&a->achievement_toast && a->achievement_queue.count==2-i);
    }
    CHECK(achievement_layer_at(a,base,24000)==base);
    ssa_achievement_queue_push(&a->achievement_queue,a->achievement_queue.seen);
    CHECK(!a->achievement_queue.count && achievement_layer_at(a,base,25000)==base);
    /* A stalled frame can expire only the visible toast, never pending ones. */
    reset_notifications(a,batch);CHECK(achievement_layer_at(a,NULL,30000)==&a->achievement_toast);
    CHECK(achievement_layer_at(a,NULL,80000)==&a->achievement_toast && !a->achievement_queue.count);
    CHECK(a->achievement_toast_started==80000 && a->achievement_toast_until==83500);
    CHECK(ssa_menu_achievement_toast(a->menu,SSA_ACH_FIRST_FRAG,expected));
    CHECK(!memcmp(expected,&a->achievement_foreground,sizeof *expected));
    CHECK(achievement_layer_at(a,NULL,83499)==&a->achievement_toast && !achievement_layer_at(a,NULL,83500));
    a->menu_active=0;a->achievement_store.data=original;reset_notifications(a,0);free(expected);free(base);
}
static void animation_timing(App *a){
    reset_notifications(a,UINT64_C(1)<<SSA_ACH_THOUSAND);
    a->menu->scroll=128;CHECK(achievement_layer_at(a,NULL,10000)==&a->achievement_toast);
    SsaMenu *saved=malloc(sizeof *saved);SsaUiOverlay *expected=malloc(sizeof *expected);CHECK(saved && expected);*saved=*a->menu;
    const unsigned milliseconds[]={0,1,16,100,133,134,266,267,400,1066,1067,2000,3499};
    const unsigned phases[]={0,0,0,0,0,1,1,2,3,7,0,7,2};
    for(unsigned i=0;i<sizeof milliseconds/sizeof *milliseconds;++i){
        a->menu_active=i&1;
        CHECK(achievement_layer_at(a,NULL,10000+milliseconds[i])==&a->achievement_toast);
        CHECK(ssa_menu_achievement_animate(a->menu,&a->achievement_foreground,(128+phases[i]*64)&511,expected));
        CHECK(!memcmp(expected,&a->achievement_toast,sizeof *expected));
        CHECK(!memcmp(saved,a->menu,sizeof *saved));
    }
    a->menu_active=0;CHECK(!achievement_layer_at(a,NULL,13500));
    reset_notifications(a,UINT64_C(1)<<SSA_ACH_THOUSAND);
    CHECK(achievement_layer(a,NULL)==&a->achievement_toast && !a->achievement_queue.count);
    free(expected);free(saved);
}
static void menu_notifications(App *a,unsigned mode){
    const unsigned pages[]={SSA_MENU_MAIN,SSA_MENU_OPTIONS,SSA_MENU_SETTINGS,SSA_MENU_PLAYER,
        SSA_MENU_LOBBY,SSA_MENU_COOP_LOBBY,SSA_MENU_ACHIEVEMENTS};
    SsaMenu *saved=malloc(sizeof *saved),*drawn=malloc(sizeof *drawn);
    uint32_t *plain=malloc(SSA_DISPLAY_PIXELS*sizeof *plain);
    uint16_t *native=malloc(SSA_DISPLAY_PIXELS*sizeof *native);CHECK(saved && drawn && plain && native);
    *saved=*a->menu;SsaAchievements original=a->achievement_store.data;
    a->settings.renderer=mode;a->original_renderer=mode==SSA_RENDER_GBA;a->menu_active=1;
    a->menu->fade_volume=a->menu->fading=a->menu->offset=0;
    a->achievement_store.data.unlocked|=(UINT64_C(1)<<SSA_ACH_XM)|(UINT64_C(1)<<SSA_ACH_SHIRTLESS);
    for(unsigned p=0;p<sizeof pages/sizeof *pages;++p){
        a->menu->page=a->menu->draw_page=pages[p];a->menu->selection=0;a->menu->scroll=128;
        a->menu->logo_y=p?-64:0;a->achievements_ready=0;CHECK(render(a));
        memcpy(plain,a->game->rgb888,SSA_DISPLAY_PIXELS*sizeof *plain);
        memcpy(native,a->game->rgb555,SSA_DISPLAY_PIXELS*sizeof *native);*drawn=*a->menu;
        reset_notifications(a,(UINT64_C(1)<<SSA_ACH_XM)|(UINT64_C(1)<<SSA_ACH_SHIRTLESS));
        a->achievements_ready=1;CHECK(render(a));
        CHECK(a->achievement_queue.count==1 && ssa_achievement_queue_peek(&a->achievement_queue)==SSA_ACH_SHIRTLESS);
        for(unsigned phase=0;phase<2;++phase){
            /* Fix only the clock phase; use the real menu render entry point. */
            a->achievement_toast_until=a->achievement_toast_started=GetTickCount64()+60000;
            a->achievement_scroll_start=128+phase*64;a->achievement_scroll_drawn=~0u;
            SsaVulkanTiming before=ssa_vulkan_timing(a->vulkan);CHECK(render(a));
            SsaVulkanTiming after=ssa_vulkan_timing(a->vulkan);
            CHECK(after.materialize_bytes==before.materialize_bytes && after.scene_readback_bytes==before.scene_readback_bytes);
            CHECK(display_source(a)==DISPLAY_NATIVE && a->bitmap.bmiHeader.biWidth==240 && a->bitmap.bmiHeader.biHeight==-160);
            CHECK(!memcmp(native,a->game->rgb555,SSA_DISPLAY_PIXELS*sizeof *native));
            CHECK(!memcmp(drawn,a->menu,sizeof *drawn) && a->achievement_queue.count==1);
            unsigned changed=0;
            for(unsigned y=0;y<160;++y)for(unsigned x=0;x<240;++x){unsigned at=y*240+x;
                unsigned panel=x>=SSA_ACH_TOAST_X && x<SSA_ACH_TOAST_X+SSA_ACH_TOAST_WIDTH && y<SSA_ACH_TOAST_HEIGHT;
                CHECK(a->game->rgb888[at]==(panel?(a->achievement_toast.pixels[at]&0xffffff):plain[at]));
                changed+=a->game->rgb888[at]!=plain[at];
            }
            CHECK(changed>1000);achievement_capture(a->game->rgb888,mode,200+p*2+phase,240,160);
        }
        /* Expiry advances one item; after both expire the untouched menu returns. */
        a->achievement_toast_until=0;CHECK(render(a) && !a->achievement_queue.count);
        a->achievement_toast_until=0;CHECK(render(a));
        CHECK(!memcmp(plain,a->game->rgb888,SSA_DISPLAY_PIXELS*sizeof *plain));
    }
    *a->menu=*saved;a->menu_active=0;a->achievement_store.data=original;reset_notifications(a,0);
    free(native);free(plain);free(drawn);free(saved);
}
#include "achievement_frontend_expansion.inc"
int wmain(int argc,wchar_t **argv){
    CHECK(argc==2 || (argc==3 && !wcscmp(argv[2],L"--no-vulkan")));
    static App a;a.rom_size=0x800000;a.rom=malloc(a.rom_size);FILE *f=_wfopen(argv[1],L"rb");CHECK(f && a.rom && fread(a.rom,1,a.rom_size,f)==a.rom_size);fclose(f);
    a.game=calloc(1,sizeof *a.game);CHECK(a.game);a.mute=a.no_music=1;a.settings=(SsaSettings)SSA_SETTINGS_DEFAULT;a.settings.music_volume=a.settings.sound_volume=0;
    CHECK(ssa_native_game_init_campaign(a.game,a.rom,a.rom_size,0,1,NULL)==1);observations(&a);par_observations(&a);hidden_observations(&a);music_setting_event(&a);expansion_observations(&a);personal_kill_observations(&a);
    reset_notifications(&a,UINT64_C(1)<<SSA_ACH_PAR_LEVELS);
    CHECK(achievement_layer(&a,NULL)==&a.achievement_toast && !a.achievement_queue.count);
    uint64_t retired=((UINT64_C(1)<<SSA_ACH_ID_LIMIT)-1)&~ssa_achievement_mask();
    reset_notifications(&a,retired);
    CHECK(!achievement_layer(&a,NULL) && !a.achievement_queue.count);
    ssa_achievement_queue_push(&a.achievement_queue,(UINT64_C(1)<<SSA_ACH_THOUSAND)|retired);
    CHECK(achievement_layer(&a,NULL)==&a.achievement_toast && a.menu && a.achievement_toast_until>GetTickCount64());
    notification_queue(&a);animation_timing(&a);
    SsaUiOverlay *score=calloc(1,sizeof *score);CHECK(score);score->pixels[150*240+20]=0x1ff00ff;score->tint=1;score->pixels[9*240+225]=0x1123456;
    const SsaUiOverlay *composed=achievement_layer(&a,score);CHECK(composed==&a.achievement_composed && composed->pixels[150*240+20]==score->pixels[150*240+20] && composed->tint==score->tint);
    CHECK(!memcmp(&composed->panel,&a.achievement_toast.panel,sizeof composed->panel));
    for(unsigned y=SSA_ACH_TOAST_Y;y<SSA_ACH_TOAST_Y+SSA_ACH_TOAST_HEIGHT;++y)
    for(unsigned x=SSA_ACH_TOAST_X;x<SSA_ACH_TOAST_X+SSA_ACH_TOAST_WIDTH;++x)
        CHECK(composed->pixels[y*240+x]==(a.achievement_toast.pixels[y*240+x]&0x1000000?a.achievement_toast.pixels[y*240+x]:score->pixels[y*240+x]));
    SsaAchievementQueue queue=a.achievement_queue;for(unsigned i=0;i<500;++i)CHECK(achievement_layer(&a,NULL)==&a.achievement_toast && !memcmp(&a.achievement_queue,&queue,sizeof queue));
    a.menu_active=1;CHECK(achievement_layer(&a,score)==&a.achievement_composed);a.menu_active=0;a.screen_active=1;CHECK(achievement_layer(&a,score)==score);a.screen_active=0;
    a.coop.confirm_leave=1;CHECK(achievement_layer(&a,score)==score);a.coop.confirm_leave=0;
    SsaNetricsa *dossier=calloc(1,sizeof *dossier);SsaNetricsaData data={0};CHECK(dossier);
    data.weapon_entries=1; /* A real dossier requires at least the starting knife. */
    CHECK(ssa_netricsa_init(dossier,a.rom,a.rom_size,0,&data)==1);
    SsaNetricsaScore rows[16]={0};
    for(unsigned i=0;i<16;++i){snprintf(rows[i].name,sizeof rows[i].name,"PLAYER %u",i+1);rows[i].player=rows[i].color=i;
        rows[i].kills=16-i;rows[i].deaths=i;rows[i].health=i?100:0;rows[i].armor=i*5;rows[i].ping_valid=i!=3;rows[i].ping_ms=i*13;}
    for(unsigned mode=0;mode<(argc==3?2u:3u);++mode){
        a.settings.renderer=mode;a.original_renderer=mode==SSA_RENDER_GBA;
        if(mode==SSA_RENDER_VULKAN){a.vulkan=ssa_vulkan_open();CHECK(a.vulkan && ssa_vulkan_present_available(a.vulkan));}
        for(unsigned size=0;size<(mode==SSA_RENDER_GBA?1u:2u);++size){
            unsigned width=size?639:240,height=size?359:160;a.render_width=width;a.render_height=height;
            size_t bytes=(size_t)width*height*sizeof(uint32_t);uint32_t *reference=malloc(bytes);CHECK(reference);
            SceneRenderRequest request=scene_request(&a,a.game,0);request.interpolate=0;request.fade_gain=request.fade_scale=0;
            a.achievements_ready=0;CHECK(render_scene(&a,&request));
            if(mode!=SSA_RENDER_GBA){CHECK(ssa_pc_renderer_readback(&a.renderer)==1);memcpy(reference,a.renderer.pixels,bytes);}
            else memcpy(reference,a.game->rgb888,bytes);
            a.achievements_ready=1;
            for(unsigned phase=0;phase<2;++phase)for(unsigned kind=0;kind<9;++kind){
                if(kind<3){memset(score,0,sizeof *score);score->pixels[150*240+20]=0x1ff00ff;score->pixels[9*240+225]=0x1123456;score->tint=kind==2;}
                else CHECK(ssa_netricsa_scoreboard_layer(dossier,rows,16,0,kind%3==2?1:0,kind%3==1,score)==1 && score->tint==1);
                unsigned toast=kind<3 || kind>=6;a.achievements_ready=toast;request.overlay=kind?score:NULL;
                /* Freeze the phase for exact cross-renderer captures. The real
                 * elapsed-time boundaries and wrap are checked above. */
                a.achievement_toast_until=a.achievement_toast_started=GetTickCount64()+60000;
                a.achievement_scroll_start=phase*64;a.achievement_scroll_drawn=~0u;
                SsaVulkanTiming before=ssa_vulkan_timing(a.vulkan);
                CHECK(render_scene(&a,&request));const uint32_t *pixels=a.game->rgb888;
                if(mode!=SSA_RENDER_GBA){SsaPcFrame frame;CHECK(ssa_pc_renderer_frame(&a.renderer,&frame)==1);
                    if(mode==SSA_RENDER_VULKAN){SsaVulkanTiming after=ssa_vulkan_timing(a.vulkan);CHECK(frame.state==SSA_PC_FRAME_DEVICE && !frame.pixels);CHECK(after.materialize_bytes==before.materialize_bytes && after.scene_readback_bytes==before.scene_readback_bytes);}
                    CHECK(ssa_pc_renderer_readback(&a.renderer)==1);pixels=a.renderer.pixels;}
                unsigned transparent=0,w,h,left,top;ssa_ui_overlay_bounds(width,height,&w,&h,&left,&top);
                for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){unsigned at=y*width+x,c=reference[at];
                    unsigned in=x>=left && x<left+w && y>=top && y<top+h,px=in?(x-left)*240/w:0,py=in?(y-top)*160/h:0;
                    unsigned panel=in && px>=8 && px<232 && py<32;
                    if(kind && score->tint){unsigned l=(77*((c>>16)&255)+150*((c>>8)&255)+29*(c&255)+128)>>8;c=((l*18/100)<<16)|((l*48/100)<<8)|(l*25/100);}
                    if(in){unsigned p=py*240+px,color=toast?a.achievement_toast.pixels[p]:0;
                        if(kind && (score->pixels[p]&0x1000000))c=score->pixels[p]&0xffffff;
                        if(color&0x1000000)c=color&0xffffff;else if(panel)++transparent;}
                    CHECK((pixels[at]&0xffffff)==c);
                }
                CHECK(toast?transparent==0:transparent>3000);achievement_capture(pixels,mode,kind+phase*9,width,height);
                CHECK(!a.renderer.overlay);if(a.vulkan){CHECK(ssa_vulkan_flush(a.vulkan));CHECK(!ssa_vulkan_validation_errors(a.vulkan));}
            }
            free(reference);
        }
        appearance_render(&a,mode);
    }
    for(unsigned mode=0;mode<(argc==3?2u:3u);++mode)menu_notifications(&a,mode);
    popup_option(&a);
    clear_data(&a);
    ssa_pc_renderer_free(&a.renderer);ssa_vulkan_close(a.vulkan);ssa_native_game_free(a.game);free(a.game);free(a.menu);free(a.rom);free(score);free(dossier);
    printf("PASS achievement frontend: %u checks; local observer, read-only worlds, notification queue and all available renderers\n",checks);return 0;
}
