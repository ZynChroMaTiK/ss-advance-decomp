static void expansion_place(SsaNativeGame *g,int x,int y){SsaPlayerSpawn *p=&g->players[0];
    CHECK(ssa_world_remove(&g->world,&p->entity)==1);p->entity.body.x=x*65536;p->entity.body.y=y*65536;
    p->entity.body.velocity_x=p->entity.body.velocity_y=p->entity.body.velocity_z=0;
    CHECK(ssa_world_insert(&g->world,&p->entity)==1);p->entity.body.z=p->entity.body.floor*65536;
    p->motion.x=p->entity.body.x;p->motion.y=p->entity.body.y;p->motion.z=p->entity.body.z;p->motion.velocity_z=0;
}
static void expansion_observations(App *a){
    SsaNativeGame *saved=a->game;SsaAchievementStore store=a->achievement_store;
    SsaAchievementTracker tracker=a->achievement_tracker;SsaAchievementQueue queue=a->achievement_queue;
    for(unsigned deny=0;deny<3;++deny){
        a->game=calloc(1,sizeof *a->game);SsaNativeGame *g=a->game;CHECK(g && ssa_native_game_init_campaign(g,a->rom,a->rom_size,1,1,NULL)==1);
        SsaSettings settings=SSA_SETTINGS_DEFAULT;settings.jump_enabled=1;settings.vertical_aim=1;
        CHECK(ssa_native_game_apply_settings(g,&settings)==1);ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
        memset(&a->achievement_store.data,0,sizeof a->achievement_store.data);memset(&a->achievement_tracker,0,sizeof a->achievement_tracker);
        expansion_place(g,-2688,96);g->players[0].motion.movement.heading=32768;g->players[0].motion.facing=128;
        if(deny==1)CHECK(ssa_sector_movers_command(&g->level_runtime.movers,9,SSA_SECTOR_MOVER_OPEN,NULL)==1);
        achievement_observe(a,g,SSA_ACH_SOLO,100+deny,1,0);
        unsigned window=0,picked=0;int oldsector=g->players[0].entity.sector;
        for(unsigned tick=0;tick<200 && !picked;++tick){
            /* Real forward jump through window28, then turn toward pickup77. */
            if(g->players[0].entity.body.y< -390*65536){g->players[0].motion.movement.heading=49152;g->players[0].motion.facing=192;}
            CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',1,0)==1);
            CHECK(ssa_pc_input_runtime_key(&g->input_runtime,' ',tick<30,0)==1);
            CHECK(ssa_native_game_tick(g)==1);
            unsigned sector=(unsigned)g->players[0].entity.sector;window|=sector==28;
            if(window && deny==2)CHECK(ssa_sector_movers_command(&g->level_runtime.movers,9,SSA_SECTOR_MOVER_OPEN,NULL)==1);
            achievement_observe(a,g,SSA_ACH_SOLO,100+deny,1,0);picked=g->pickup.tommygun_pickups[0];
            if(oldsector!=(int)sector){fprintf(stdout,"tommy deny%u tick%u sector%u (%d,%d,%d)\n",deny,tick,sector,g->players[0].entity.body.x/65536,g->players[0].entity.body.y/65536,g->players[0].entity.body.z/65536);oldsector=(int)sector;}
        }
        fprintf(stdout,"tommy deny%u window%u pickup%u unlock%u wall%u\n",deny,window,picked,(unsigned)((a->achievement_store.data.unlocked>>SSA_ACH_TOMMY_WINDOW)&1),a->achievement_tracker.previous.tommy_wall_open);fflush(stdout);
        CHECK(window && picked && ((a->achievement_store.data.unlocked>>SSA_ACH_TOMMY_WINDOW)&1)==!deny);
        ssa_native_game_free(g);free(g);
    }
    a->game=saved;a->achievement_store=store;a->achievement_tracker=tracker;a->achievement_queue=queue;
    /* Actual menu commit earns the skin award only with the completion mask. */
    SsaMenu *menu=a->menu;SsaMultiplayerConfig old=a->multiplayer;a->menu=calloc(1,sizeof *a->menu);CHECK(a->menu);
    ssa_multiplayer_defaults(&a->multiplayer);a->menu->multiplayer=a->multiplayer;
    a->achievement_store.data.mental_levels=0;a->menu->multiplayer.color=16;
    CHECK(multiplayer_action(a) && a->multiplayer.color==3 && !((a->achievement_store.data.unlocked>>SSA_ACH_SHIRTLESS)&1));
    a->achievement_store.data.mental_levels=0xfff;a->menu->multiplayer.color=16;
    CHECK(multiplayer_action(a) && a->multiplayer.color==16 && ((a->achievement_store.data.unlocked>>SSA_ACH_SHIRTLESS)&1));
    free(a->menu);a->menu=menu;a->multiplayer=old;a->achievement_store=store;a->achievement_tracker=tracker;a->achievement_queue=queue;
}
static void personal_kill_observations(App *a){
    SsaNativeGame *g=a->game,*saved=malloc(sizeof *g),*snapshot=malloc(sizeof *g);CHECK(saved && snapshot);
    memcpy(saved,g,sizeof *g);SsaAchievementStore store=a->achievement_store;
    SsaAchievementTracker tracker=a->achievement_tracker;SsaAchievementQueue queue=a->achievement_queue;
    const unsigned rosters[]={1,2,16};
    for(unsigned n=0;n<3;++n)for(unsigned observer=0;observer<rosters[n];++observer){
        memset(&a->achievement_store.data,0,sizeof a->achievement_store.data);memset(&a->achievement_tracker,0,sizeof a->achievement_tracker);
        memset(&a->achievement_queue,0,sizeof a->achievement_queue);
        g->player_count=rosters[n];g->local_player=observer;g->players[observer].inventory.health=100;
        g->damage.god_mode=0;g->frame_game.counter=100;
        for(unsigned p=0;p<16;++p)for(unsigned i=0;i<12;++i)g->combat.milestones[p].enemy_kills[i]=100;
        a->achievement_store.data.counters[SSA_ACH_KILLS]=999;a->achievement_store.data.enemy_types=0x7ff;
        achievement_observe(a,g,SSA_ACH_COOP,90+n,0,0);
        ++g->frame_game.counter;
        for(unsigned i=0;i<12;++i){g->damage.enemy_kills[i]+=1000;
            for(unsigned p=0;p<rosters[n];++p)if(p!=observer)g->combat.milestones[p].enemy_kills[i]+=1000;}
        memcpy(snapshot,g,sizeof *g);achievement_observe(a,g,SSA_ACH_COOP,90+n,0,0);CHECK(!memcmp(snapshot,g,sizeof *g));
        CHECK(a->achievement_store.data.counters[SSA_ACH_KILLS]==999 && a->achievement_store.data.enemy_types==0x7ff);
        ++g->frame_game.counter;++g->combat.milestones[observer].enemy_kills[11];
        memcpy(snapshot,g,sizeof *g);achievement_observe(a,g,SSA_ACH_COOP,90+n,0,0);CHECK(!memcmp(snapshot,g,sizeof *g));
        CHECK(a->achievement_store.data.counters[SSA_ACH_KILLS]==1000 && a->achievement_store.data.enemy_types==0xfff);
        CHECK((a->achievement_store.data.unlocked&((UINT64_C(1)<<SSA_ACH_THOUSAND)|(UINT64_C(1)<<SSA_ACH_BESTIARY)))==
            ((UINT64_C(1)<<SSA_ACH_THOUSAND)|(UINT64_C(1)<<SSA_ACH_BESTIARY)));
        achievement_observe(a,g,SSA_ACH_COOP,90+n,0,0);CHECK(a->achievement_store.data.counters[SSA_ACH_KILLS]==1000);
        /* Retry resets world counters without importing or underflowing them. */
        g->frame_game.counter=0;memset(g->combat.milestones[observer].enemy_kills,0,sizeof g->combat.milestones[observer].enemy_kills);
        achievement_observe(a,g,SSA_ACH_COOP,90+n,0,0);CHECK(a->achievement_store.data.counters[SSA_ACH_KILLS]==1000);
        ++g->frame_game.counter;++g->combat.milestones[observer].enemy_kills[0];
        achievement_observe(a,g,SSA_ACH_COOP,90+n,0,0);CHECK(a->achievement_store.data.counters[SSA_ACH_KILLS]==1001);
    }
    memcpy(g,saved,sizeof *g);a->achievement_store=store;a->achievement_tracker=tracker;a->achievement_queue=queue;
    free(snapshot);free(saved);
}
static void appearance_render(App *a,unsigned mode){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g && ssa_native_game_init_arena(g,a->rom,a->rom_size,12,2,0,20)==1);
    SsaPlayerSpawn *local=&g->players[0],*other=&g->players[1];
    int x=local->entity.body.x/65536,y=local->entity.body.y/65536;
    CHECK(ssa_world_remove(&g->world,&other->entity)==1);
    other->entity.body.x=x*65536;other->entity.body.y=(y+128)*65536;
    CHECK(ssa_world_insert(&g->world,&other->entity)==1);other->entity.body.z=other->entity.body.floor*65536;
    local->motion.movement.heading=0;local->motion.facing=0;
    CHECK(ssa_native_game_prepare_view(g)==1);
    uint32_t checksum=ssa_native_game_arena_checksum(g);unsigned ready=a->achievements_ready;
    a->achievements_ready=0;a->render_width=240;a->render_height=160;
    uint32_t *before=malloc(240*160*4);CHECK(before);
    SceneRenderRequest request=scene_request(a,g,0);request.interpolate=0;request.fade_gain=request.fade_scale=0;
    for(unsigned skin=0;skin<2;++skin){
        g->player_colors[1]=(uint8_t)(skin?16:3);CHECK(render_scene(a,&request));
        const uint32_t *pixels=g->rgb888;
        if(mode!=SSA_RENDER_GBA){CHECK(ssa_pc_renderer_readback(&a->renderer)==1);pixels=a->renderer.pixels;}
        if(!skin)memcpy(before,pixels,240*160*4);
        else {unsigned different=0;for(unsigned i=0;i<240*160;++i)different+=before[i]!=pixels[i];
            fprintf(stdout,"appearance renderer%u changed%u pixels\n",mode,different);CHECK(different>10);}
        achievement_capture(pixels,mode,100+skin,240,160);
        CHECK(ssa_native_game_arena_checksum(g)==checksum);
    }
    a->achievements_ready=ready;free(before);ssa_native_game_free(g);free(g);
}
