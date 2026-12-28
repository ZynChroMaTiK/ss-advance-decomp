static unsigned event_views,event_cancels,event_overflows;
typedef struct Cancel {SsaCoopSession *session;unsigned calls,stop;} Cancel;
static int cancel(void *v){Cancel *c=v;SsaCoopSessionInfo i;CHECK(ssa_coop_session_info(c->session,&i)==1);
    CHECK(ssa_coop_session_player_sounds_set(c->session,i.generation,i.tick,0)==-1);return ++c->calls!=c->stop;}
typedef struct Flood {SsaNativeGame *game;SsaPickupRuntimeOps old;} Flood;
static void flood(void *v,const SsaPickupRuntime *r,unsigned player,enum SsaPickupEvent kind,unsigned a,unsigned b){Flood *f=v;
    f->old.event(f->old.context,r,player,kind,a,b);if(kind==SSA_PICKUP_SOUND)for(unsigned j=0;j<257;++j)ssa_coop_player_sound(f->game,player,0x35,0);}
static void fatal_sector(SsaNativeGame *g,unsigned sector){g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+20*sector+10]=255;}
static void event_cases(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned switches){
    SsaCoopPreview *preview=calloc(1,sizeof *preview);SsaNativeGame *quiet=calloc(1,sizeof *quiet),*single=calloc(1,sizeof *single);SsaAudio *m=calloc(1,sizeof *m);
    CHECK(preview && quiet && single && m && ssa_coop_preview_load(preview,data,n)==1);unsigned count=preview->player_count;int offset=preview->starts[0][0].x-128;
    for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<count;++observer){
        SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,map,observer,rom,rn,NULL)==1);SsaNativeGame *g=ssa_coop_session_game(s);
        CHECK(ssa_coop_preview_build_entry(preview,map,observer,quiet,rom,rn)==1 && ssa_native_game_init_room(single,rom,rn,preview->campaign.maps[map],preview->campaign.map_sizes[map])==1);
        CHECK(ssa_coop_session_lifecycle_start(s,1,0)==1);quiet->coop_player_lifecycle=1;
        CHECK(ssa_coop_session_music_start(s,2,0,8000,NULL)==1 && ssa_coop_session_player_sounds_set(s,2,0,1)==1);
        memset(m,0,sizeof *m);CHECK(ssa_audio_init(m,rom,rn,8000)==1);ssa_audio_set_xm(m,NULL,1,1);
        Capture c={0};c.game=single;c.enabled=c.all=1;SsaNativeAudioOps ops={0};ops.play=play;ops.stop=stop;ops.play_at=play_at;ops.source=source;ops.context=&c;CHECK(ssa_native_game_bind_audio(single,&ops)==1);
        ssa_pc_input_runtime_focus(&single->input_runtime,1);ssa_pc_input_runtime_enable(&single->input_runtime,1);
        int x=offset+(switches?48:2800),y=offset+(switches?256:800);unsigned heading=switches?49152:0;
        place(g,1,x,y,heading);place(quiet,1,x,y,heading);place(single,0,x,y,heading);
        SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<count;++i)cmd[i].controls_enabled=1;
        unsigned limit=switches?20:520,pickups=0,deaths=0,jumps=0,landings=0,uses=0;
        for(unsigned tick=0;tick<limit;++tick){
            if(switches){cmd[1].keys=0x10000;CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'E',1,0)==1);}
            else{
                cmd[1].keys=tick<4?0x40:0;CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'W',tick<4,0)==1);
                cmd[1].jump_down=tick>=10 && tick<15;
                CHECK(ssa_pc_input_runtime_key(&single->input_runtime,' ',cmd[1].jump_down,0)==1);
                if(tick==200){fatal_sector(g,2);fatal_sector(quiet,2);fatal_sector(single,2);}
            }
            c.count=0;
            CHECK(ssa_coop_session_step(s,2,tick,cmd,count)==1 && ssa_coop_preview_traverse(quiet,tick,cmd,count)==1);
            /* Native one-player death goes to its continue UI after301 ticks;
             * only its original initial sound/death phase is the reference. */
            if(switches || tick<490)CHECK(ssa_native_game_tick(single)==1);
            CHECK(state(g)==state(quiet) && !si(s).player_sounds_error && !g->sound_serial && !g->coop_player_sounds);
            listen(m,g);SsaAudioPoint point={g->players[1].entity.body.x,g->players[1].entity.body.y,g->players[1].entity.body.z};
            for(unsigned j=0;j<c.count;++j){unsigned song=c.songs[j];
                if(c.commands[j]==SSA_AUDIO_SOURCE_PLAY){pickups+=song==0x35;deaths+=song==17;jumps+=song==14;landings+=song==13;uses+=song==41;}
                CHECK(ssa_audio_source(m,observer==1?c.commands[j]:SSA_AUDIO_SOURCE_ENEMY_PLAY,song,token+1,observer==1?NULL:&c.points[j])>=0);
            }
            if(observer!=1)CHECK(ssa_audio_source(m,SSA_AUDIO_SOURCE_MOVE,0,token+1,&point)>=0);
            pcm(s,m,100+switches,observer,tick);
        }
        if(switches){CHECK(uses==1 && si(s).player_sounds_emitted==1);}
        else{
            CHECK(pickups==1 && deaths==1 && jumps==1 && landings==1 && si(s).player_sounds_emitted==4);
            CHECK(ssa_coop_session_respawn(s,2,limit,1)==1);SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(s,&info)==1);
            /* Total wipe suppresses this tick's presentation and freezes PCM. */
            for(unsigned i=0;i<g->map.sector_count;++i)fatal_sector(g,i);
            /* Pending individual death emits17 before the remaining players hit the fatal floor. */
            g->players[1].inventory.health=g->players[1].entity_health=0;
            uint64_t cues=si(s).player_sounds_emitted;
            CHECK(ssa_coop_session_step(s,info.generation,info.tick,cmd,count)==SSA_COOP_TRAVERSE_FATAL && si(s).player_sounds_emitted==cues);
            CHECK(ssa_coop_session_info(s,&info)==1);int16_t frozen[128];CHECK(ssa_coop_session_music_render(s,info.generation,info.tick,frozen,64)==1);
            for(unsigned i=0;i<128;++i)CHECK(!frozen[i]);
            for(unsigned stop_at=1;stop_at<=2;++stop_at){Cancel budget={s,0,stop_at};SsaLoadControl ctl={cancel,&budget};uint32_t h=state(g);
                CHECK(ssa_coop_session_retry(s,info.generation,info.tick,&ctl)==-1 && state(g)==h && si(s).player_sounds_emitted==cues);++event_cancels;}
            CHECK(ssa_coop_session_retry(s,info.generation,info.tick,NULL)==1);g=ssa_coop_session_game(s);CHECK(ssa_coop_session_info(s,&info)==1);
            CHECK(si(s).player_sounds_enabled && !si(s).player_sounds_error && !si(s).player_sounds_emitted);
            Flood f={g,g->pickup.ops};g->pickup.ops.event=flood;g->pickup.ops.context=&f;place(g,1,offset+2800,offset+800,0);cmd[1].keys=0x40;
            CHECK(ssa_coop_session_step(s,info.generation,0,cmd,count)==1);g->pickup.ops=f.old;
            CHECK(!g->error_line && si(s).player_sounds_error && !si(s).player_sounds_emitted && !g->coop_player_sounds);
            CHECK(ssa_coop_session_player_sounds_set(s,info.generation,1,1)==-1);++event_overflows;
            place(g,0,offset+3500,offset+512,0);CHECK(ssa_coop_session_step(s,info.generation,1,cmd,count)==1 && ssa_coop_session_at_exit(s));
            CHECK(ssa_coop_session_advance(s,info.generation,2,NULL)==(map?2:1));
            if(!map)CHECK(si(s).player_sounds_enabled && !si(s).player_sounds_error && !si(s).player_sounds_emitted);
        }
        CHECK(ssa_coop_session_close(&s)==1);ssa_native_game_free(quiet);ssa_native_game_free(single);++event_views;
    }
    ssa_coop_preview_free(preview);free(preview);free(quiet);free(single);free(m);
}
