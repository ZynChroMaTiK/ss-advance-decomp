#define SSA_COOP_RANGED_MAIN ranged_unused
#include "test_coop_ranged.c"
#include "../src/coop_internal.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"hurt sounds line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
#include "coop_audio_oracle.inc"
static const uint64_t hurt_token=UINT64_C(0xF353450000000000);
typedef struct HurtCapture {SsaNativeGame *game;unsigned count,song[256];SsaAudioPoint point[256];} HurtCapture;
static void hurt_source(void *v,SsaAudioSourceCommand command,unsigned song,uint64_t id,const SsaAudioPoint *p){
    HurtCapture *c=v;(void)p;if(command!=SSA_AUDIO_SOURCE_PLAY || id!=1 || (song!=15 && song!=16))return;
    CHECK(c->count<256);const SsaBody *b=&c->game->players[0].entity.body;c->song[c->count]=song;c->point[c->count++]=(SsaAudioPoint){b->x,b->y,b->z};
}
static void hurt_ignore(void *v,unsigned id){(void)v;(void)id;}
static void hurt_ignore_at(void *v,unsigned id,const SsaAudioPoint *p){(void)v;(void)id;(void)p;}
static int hurt_particle(void *v,const SsaProjectileRuntime *r,unsigned id,int32_t x,int32_t y,int32_t z){(void)v;(void)r;(void)id;(void)x;(void)y;(void)z;return 0;}
static SsaCoopSoundInfo hurt_info(SsaCoopSession *s){SsaCoopSoundInfo i;CHECK(ssa_coop_session_sounds_info(s,&i)==1);return i;}
static unsigned hurt_cancels,hurt_overflows;
static int hurt_cancel(void *v){SsaCoopSession *s=v;SsaCoopSessionInfo i;CHECK(ssa_coop_session_info(s,&i)==1 && ssa_coop_session_damage_sounds_set(s,i.generation,i.tick,0)==-1);++hurt_cancels;return 0;}
static SsaNativeGame *hurt_flood_game;static int (*hurt_visibility)(void *,int,int,int *);
static int hurt_flood(void *v,int p,int e,int *blocked){
    for(unsigned i=0;i<257;++i)ssa_coop_damage_sound(hurt_flood_game,1,15);
    return hurt_visibility(v,p,e,blocked);
}
static void hurt_void(SsaNativeGame *g){g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);for(unsigned i=0;i<g->map.sector_count;++i)g->map.data[g->map.sectors+20*i+10]=255;}
static unsigned hurt_strike_live(const SsaNativeGame *g){
    for(unsigned i=0;i<100;++i)if(g->projectiles.active[i] && g->spawn.actors[i].entity.type==0xe3)return 1;
    return 0;
}
int main(int argc,PathChar **argv){CHECK(argc==11);size_t rn,n;uint8_t *rom=readfile(argv[1],&rn);unsigned cases=0,steps=0,played=0,guards=0,flashes=0;
    SsaCoopPreview *preview=calloc(1,sizeof *preview);SsaNativeGame *single=calloc(1,sizeof *single),*quiet=calloc(1,sizeof *quiet);SsaAudio *m=calloc(1,sizeof *m);CHECK(preview && single && quiet && m);
    SsaPcRenderer renderer={0};CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(preview,data,n)==1);unsigned count=preview->player_count,rate=count==2?8000:count==4?44100:48000;int offset=preview->starts[0][0].x-128;unsigned lava=file>=8;
        for(unsigned variant=0;variant<(lava?1u:3u);++variant)for(unsigned observer=0;observer<count;++observer){unsigned selected=variant?variant+7:3;
            SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,0,observer,rom,rn,NULL)==1);SsaNativeGame *g=ssa_coop_session_game(s);
            if(!lava)CHECK(g->definitions.thing[g->custom.actors[0].type].type==(file<5?0xce:0xcf));
            CHECK(ssa_coop_preview_build_entry(preview,0,observer,quiet,rom,rn)==1 && ssa_native_game_init_room(single,rom,rn,preview->campaign.maps[0],preview->campaign.map_sizes[0])==1);
            CHECK(ssa_coop_session_damage_sounds_set(s,1,0,1)==-1 && ssa_coop_session_music_start(s,1,0,rate,NULL)==1 && ssa_coop_session_damage_sounds_set(s,1,0,1)==1);
            CHECK(ssa_coop_session_damage_sounds_set(s,0,0,0)==-1 && ssa_coop_session_damage_sounds_set(s,1,1,0)==-1 && ssa_coop_session_damage_sounds_set(s,1,0,2)==-1);guards+=4;
            memset(m,0,sizeof *m);CHECK(ssa_audio_init(m,rom,rn,rate)==1);ssa_audio_set_xm(m,NULL,1,1);
            for(unsigned i=0;i<count;++i)if(i!=1){place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);place(quiet,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
            int target_x=offset+(file<5?1600:1880);
            place(g,1,offset+1880,offset+512,49152);place(quiet,1,offset+1880,offset+512,49152);place(single,0,offset+1880,offset+512,49152);
            ssa_pc_input_runtime_focus(&single->input_runtime,1);ssa_pc_input_runtime_enable(&single->input_runtime,1);CHECK(ssa_native_game_select_weapon(single,selected)==1);
            single->projectiles.particle_rules=NULL;single->projectile_ops.particle=hurt_particle;
            HurtCapture c={0};c.game=single;SsaNativeAudioOps ops={0};ops.play=hurt_ignore;ops.stop=hurt_ignore;ops.play_at=hurt_ignore_at;ops.source=hurt_source;ops.context=&c;CHECK(ssa_native_game_bind_audio(single,&ops)==1);
            SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<count;++i)cmd[i].controls_enabled=1;unsigned enabled=1,expected=0;
            for(unsigned tick=0;tick<640;++tick){targets(g);targets(quiet);targets(single);
                /* These are sustained hurt-cue fixtures, not enemy kill tests.
                 * Enemy packages now use ROM health; make this target durable
                 * after its real spawn in all three comparison worlds so the
                 * bomb cannot remove the hurt source before it attacks. */
                if(!lava && tick==1){SsaNativeGame *worlds[3]={g,quiet,single};
                    for(unsigned i=0;i<3;++i){SsaScriptActor *enemy=&worlds[i]->spawn.actors[worlds[i]->custom.first_slot];
                        CHECK(enemy->owned && enemy->activation.health>0);enemy->activation.health=30000;}
                }
                /* As in the original Strike scheduler gate, isolate its blast
                 * policy with god mode. Clear the fixture target's immunity in
                 * both worlds to compare hurt gates independently of the two
                 * schedulers' player/contact phase and deferred impulse. */
                g->damage.god_mode=quiet->damage.god_mode=single->damage.god_mode=variant==2 && hurt_strike_live(g);
                if(variant==2){g->players[1].entity.body.flags&=~1u;quiet->players[1].entity.body.flags&=~1u;single->players[0].entity.body.flags&=~1u;
                    g->combat.players[1]->frame.timer=quiet->combat.players[1]->frame.timer=single->combat.players[0]->frame.timer=0;}
                /* Keep this player nearest in every team size. Moving the
                 * caster away would legitimately retarget CF shots to peers. */
                int x=!tick?offset+1880:target_x;
                place(g,1,x,offset+512,49152);place(quiet,1,x,offset+512,49152);place(single,0,x,offset+512,49152);
                g->players[1].inventory.health=g->players[1].entity_health=quiet->players[1].inventory.health=quiet->players[1].entity_health=single->players[0].inventory.health=single->players[0].entity_health=30000;
                g->players[1].motion.movement.impulse=quiet->players[1].motion.movement.impulse=single->players[0].motion.movement.impulse=0;
                g->combat.players[1]->contact_impulse=quiet->combat.players[1]->contact_impulse=single->combat.players[0]->contact_impulse=0;
                if(tick==240 || tick==260){unsigned bit=tick==240?8:0;g->players[1].motion.movement.flags=(g->players[1].motion.movement.flags&~8u)|bit;quiet->players[1].motion.movement.flags=(quiet->players[1].motion.movement.flags&~8u)|bit;single->players[0].motion.movement.flags=(single->players[0].motion.movement.flags&~8u)|bit;}
                if(tick==60 || tick==300){enabled=0;CHECK(ssa_coop_session_damage_sounds_set(s,1,tick,0)==1);for(unsigned i=0;i<count;++i)CHECK(ssa_audio_source(m,SSA_AUDIO_SOURCE_STOP,SSA_AUDIO_SONGS,hurt_token+i,NULL)>=0);}
                if(tick==95 || tick==340){enabled=1;CHECK(ssa_coop_session_damage_sounds_set(s,1,tick,1)==1);}
                if(tick==80){uint32_t h=ranged_state(g);cmd[count-1].weapon=11;CHECK(ssa_coop_session_step(s,1,tick,cmd,count)==-1 && ranged_state(g)==h);cmd[count-1].weapon=0;
                    g->frame_game.flags|=1;CHECK(ssa_coop_session_step(s,1,tick,cmd,count)==0);g->frame_game.flags&=~1u;CHECK(ranged_state(g)==h && hurt_info(s).damage_sounds_emitted==expected && !g->combat.coop_damage_cue && !g->combat.coop_damage_context);guards+=2;}
                unsigned fire=variant && (tick==40 || (variant==1 && (tick==180 || tick==360)));cmd[1].weapon=tick?0:selected;cmd[1].fire_pressed=fire;cmd[1].fire_held=fire;c.count=0;CHECK(ssa_pc_input_runtime_button(&single->input_runtime,1,fire)==1);
                CHECK(ssa_coop_session_step(s,1,tick,cmd,count)==1 && ssa_coop_preview_traverse(quiet,tick,cmd,count)==1 && ssa_native_game_tick(single)==1);
                if(!lava && !tick)CHECK(g->custom.activated[0] && quiet->custom.activated[0] && single->custom.activated[0]);
                CHECK(ranged_state(g)==ranged_state(quiet) && !g->sound_serial && !g->combat.coop_damage_cue && !g->combat.coop_damage_context && !hurt_info(s).damage_sounds_error);
                if(g->players[1].inventory.health!=single->players[0].inventory.health)fprintf(stderr,"hurt health file%d variant%u observer%u tick%u health%d/%d flags%x/%x timer%u/%u actorstate%u/%u\n",file,variant,observer,tick,g->players[1].inventory.health,single->players[0].inventory.health,g->players[1].entity.body.flags,single->players[0].entity.body.flags,(observer==1?g->player.frame.timer:g->remote_players[1].frame.timer),single->player.frame.timer,g->spawn.actors[g->custom.first_slot].activation.state,single->spawn.actors[single->custom.first_slot].activation.state);
                CHECK(g->players[1].inventory.health==single->players[0].inventory.health);
                const SsaPlayerSpawn *p=&g->players[observer];int32_t sn,cs;ssa_sincos(&g->math,p->motion.movement.heading,&sn,&cs);SsaAudioListener listener={{p->entity.body.x,p->entity.body.y,g->player.camera.eye_z},cs,-sn};CHECK(ssa_audio_listen(m,&listener)==1);
                if(enabled){for(unsigned j=0;j<c.count;++j){CHECK(ssa_audio_source(m,observer==1?SSA_AUDIO_SOURCE_PLAY:SSA_AUDIO_SOURCE_ENEMY_PLAY,c.song[j],hurt_token+1,observer==1?NULL:&c.point[j])>=0);++expected;++played;}
                    if(observer!=1){const SsaBody *b=&g->players[1].entity.body;SsaAudioPoint point={b->x,b->y,b->z};CHECK(ssa_audio_source(m,SSA_AUDIO_SOURCE_MOVE,0,hurt_token+1,&point)>=0);}}
                CHECK(hurt_info(s).damage_sounds_emitted==expected);int16_t a[128],b[128];CHECK(ssa_coop_session_music_render(s,1,tick+1,a,64)==1 && ssa_audio_render(m,b,64)==1);
                if(memcmp(a,b,sizeof a)){fprintf(stderr,"hurt PCM file%d variant%u observer%u tick%u native%u\n",file,variant,observer,tick,c.count);CHECK(0);}++steps;
                if(tick==639){uint32_t h=ranged_state(g);CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(ranged_state(g)==h);}
            }
            if(!expected)fprintf(stderr,"no hurt file%d variant%u observer%u actor%u health%d shots%u\n",file,variant,observer,g->custom.count?g->custom.actors[0].type:0,g->custom.count?g->spawn.actors[g->custom.first_slot].activation.health:0,g->weapon_game.shots[selected-1]);
            CHECK(expected);if(variant){CHECK(g->weapon_game.shots[selected-1]>0);flashes+=g->weapon_game.shots[selected-1];}
            if(!lava)CHECK(g->spawn.actors[g->custom.first_slot].activation.health>0 &&
                          g->spawn.actors[g->custom.first_slot].activation.health==single->spawn.actors[single->custom.first_slot].activation.health);
            hurt_void(g);CHECK(ssa_coop_session_step(s,1,640,cmd,count)==SSA_COOP_TRAVERSE_FATAL && hurt_info(s).damage_sounds_emitted==expected && !g->combat.coop_damage_cue);
            int16_t silence[128];CHECK(ssa_coop_session_music_render(s,1,641,silence,64)==1);for(unsigned i=0;i<128;++i)CHECK(!silence[i]);
            SsaLoadControl ctl={hurt_cancel,s};CHECK(ssa_coop_session_retry(s,1,641,&ctl)==-1 && hurt_info(s).damage_sounds_emitted==expected);
            CHECK(ssa_coop_session_retry(s,1,641,NULL)==1 && hurt_info(s).damage_sounds_enabled && !hurt_info(s).damage_sounds_error && !hurt_info(s).damage_sounds_emitted);
            g=ssa_coop_session_game(s);memset(cmd,0,sizeof cmd);for(unsigned i=0;i<count;++i)cmd[i].controls_enabled=1;place(g,0,offset+3500,offset+512,0);
            CHECK(ssa_coop_session_step(s,2,0,cmd,count)==1 && ssa_coop_session_at_exit(s) && ssa_coop_session_advance(s,2,1,&ctl)==-1 && ssa_coop_session_advance(s,2,1,NULL)==1);
            CHECK(hurt_info(s).damage_sounds_enabled && !hurt_info(s).damage_sounds_error && !hurt_info(s).damage_sounds_emitted);g=ssa_coop_session_game(s);unsigned tick=0;
            if(!lava){hurt_flood_game=g;hurt_visibility=g->queries.ops.visibility;g->queries.ops.visibility=hurt_flood;
                while(tick<100 && !hurt_info(s).damage_sounds_error)CHECK(ssa_coop_session_step(s,3,tick++,cmd,count)==1);
                g->queries.ops.visibility=hurt_visibility;hurt_flood_game=NULL;CHECK(hurt_info(s).damage_sounds_error && !g->error_line && !g->combat.coop_damage_cue && !hurt_info(s).damage_sounds_emitted);++hurt_overflows;}
            place(g,0,offset+3500,offset+512,0);CHECK(ssa_coop_session_step(s,3,tick++,cmd,count)==1 && ssa_coop_session_advance(s,3,tick,NULL)==2 && ssa_coop_session_music_render(s,4,tick,silence,64)==1);for(unsigned i=0;i<128;++i)CHECK(!silence[i]);
            CHECK(ssa_coop_session_music_stop(s,4,tick)==1 && !hurt_info(s).damage_sounds_enabled && ssa_coop_session_close(&s)==1);ssa_native_game_free(single);ssa_native_game_free(quiet);++cases;
        }ssa_coop_preview_free(preview);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(m);free(single);free(quiet);free(preview);free(rom);
    printf("PASS hurt sounds: %u observer/weapon cases, %u PCM/quiet comparisons, %u cues, %u weapon flashes, %u guards, %u cancellations, %u overflows\n",cases,steps,played,flashes,guards,hurt_cancels,hurt_overflows);return 0;
}
