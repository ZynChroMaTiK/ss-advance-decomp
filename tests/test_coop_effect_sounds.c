#define SSA_COOP_RANGED_MAIN ranged_unused
#include "test_coop_ranged.c"
#include "../src/coop_internal.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"effect sounds line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
#include "coop_audio_oracle.inc"
static const uint64_t effect_token=UINT64_C(0xF353460000000000);
typedef struct Oracle {SsaNativeGame *game;unsigned count,songs[256];SsaAudioPoint points[256];SsaProjectile projectile;SsaEntity entity;} Oracle;
static Oracle oracle;
static int (*original_event)(void *,const SsaWeaponRuntime *,SsaWeaponEvent *);
static void record(unsigned song,int32_t x,int32_t y,int32_t z){CHECK(oracle.count<256);oracle.songs[oracle.count]=song;oracle.points[oracle.count++]=(SsaAudioPoint){x,y,z};}
static int oa(void *v,SsaProjectile **p){Oracle *c=v;SsaEntityPool pool=c->game->spawn.pool;unsigned slot;int result=ssa_entity_pool_allocate(&pool,&slot);CHECK(result>=0);*p=result?&c->projectile:NULL;return 0;}
static int ok(void *v,SsaProjectile *p){(void)v;(void)p;return 0;}
static int osound(void *v,SsaProjectile *p,unsigned song){(void)v;const SsaBody *b=&p->entity->body;record(song,b->x,b->y,b->z);return 0;}
static int oparticle(void *v,unsigned id,int32_t x,int32_t y,int32_t z){(void)v;memset(&oracle.projectile,0,sizeof oracle.projectile);memset(&oracle.entity,0,sizeof oracle.entity);oracle.projectile.entity=&oracle.entity;
    SsaProjectileCreator creator={0};SsaProjectile *out=NULL;const SsaParticleCreateOps ops={oa,ok,ok,osound,&oracle};CHECK(ssa_particle_create(&creator,&oracle.game->particle_rules,id,x,y,z,&ops,&out)>=0);return 0;}
static int oimpact(void *v,const SsaWeaponRuntime *w,const SsaWeaponHit *h){SsaNativeGame *g=v;const SsaWeaponImpactOps ops={oparticle,g};return ssa_weapon_impact(&g->impact,w->controller.source,g->weapon_game.motion_index,w->player->weapon.current,h->target!=NULL,h->x,h->y,h->z,&ops);}
static int oevent(void *v,const SsaWeaponRuntime *w,SsaWeaponEvent *e){if(e->kind==SSA_WEAPON_PARTICLE){CHECK(e->args[0]>=8 && e->args[0]<=12);e->result=0;return 0;}return original_event(v,w,e);}
static int oprojectile(void *v,const SsaProjectileRuntime *r,unsigned id,int32_t x,int32_t y,int32_t z){(void)r;return oparticle(v,id,x,y,z);}
static int olanding(void *v,const SsaProjectileRuntime *r,const SsaProjectile *p,unsigned song){(void)v;(void)r;const SsaBody *b=&p->entity->body;record(song,b->x,b->y,b->z);return 0;}
static SsaCoopSoundInfo info(SsaCoopSession *s){SsaCoopSoundInfo i;CHECK(ssa_coop_session_sounds_info(s,&i)==1);return i;}
static void listener(SsaAudio *m,SsaNativeGame *g){const SsaBody *b=&g->players[g->local_player].entity.body;int32_t sine,cosine;ssa_sincos(&g->math,g->players[g->local_player].motion.movement.heading,&sine,&cosine);SsaAudioListener l={{b->x,b->y,g->player.camera.eye_z},cosine,-sine};CHECK(ssa_audio_listen(m,&l)==1);}
static void compare_pcm(SsaCoopSession *s,SsaAudio *m){SsaCoopSessionInfo i;int16_t a[128],b[128];CHECK(ssa_coop_session_info(s,&i)==1 && ssa_coop_session_music_render(s,i.generation,i.tick,a,64)==1 && ssa_audio_render(m,b,64)==1);CHECK(!memcmp(a,b,sizeof a));}
static unsigned cancels,overflows,respawns;
static int cancel(void *v){SsaCoopSession *s=v;SsaCoopSessionInfo i;CHECK(ssa_coop_session_info(s,&i)==1 && ssa_coop_session_effect_sounds_set(s,i.generation,i.tick,0)==-1);++cancels;return 0;}
static SsaNativeGame *flood_game;static int (*visibility)(void *,int,int,int *);
static int flood(void *v,int a,int b,int *out){for(unsigned i=0;i<257;++i)ssa_coop_effect_sound(flood_game,0x22,0,0,0);return visibility(v,a,b,out);}
static void void_floor(SsaNativeGame *g){g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);for(unsigned i=0;i<g->map.sector_count;++i)g->map.data[g->map.sectors+20*i+10]=255;}
static void respawn_case(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned observer,unsigned rate){
    SsaCoopSession *s=NULL,*q=NULL;CHECK(ssa_coop_session_open(&s,data,n,0,observer,rom,rn,NULL)==1 && ssa_coop_session_open(&q,data,n,0,observer,rom,rn,NULL)==1);
    CHECK(ssa_coop_session_lifecycle_start(s,1,0)==1 && ssa_coop_session_lifecycle_start(q,1,0)==1);
    CHECK(ssa_coop_session_music_start(s,2,0,rate,NULL)==1 && ssa_coop_session_effect_sounds_set(s,2,0,1)==1);
    SsaNativeGame *g=ssa_coop_session_game(s),*quiet=ssa_coop_session_game(q);unsigned count=g->player_count,victim=count-1;int offset=g->plan.player_starts[0].x-128;
    SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<count;++i){cmd[i].controls_enabled=1;place(g,i,offset+1280+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);place(quiet,i,offset+1280+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
    place(g,victim,offset+128,offset+128,0);place(quiet,victim,offset+128,offset+128,0);g->custom.architecture=quiet->custom.architecture=0;g->map.data[g->map.sectors+10]=quiet->map.data[quiet->map.sectors+10]=255;
    for(unsigned tick=0;tick<320;++tick)CHECK(ssa_coop_session_step(s,2,tick,cmd,count)==1 && ssa_coop_session_step(q,2,tick,cmd,count)==1 && ranged_state(g)==ranged_state(quiet));
    CHECK(!g->players[victim].inventory.health && !info(s).effect_sounds_emitted);
    CHECK(ssa_coop_session_respawn(s,1,320,victim)==-1 && !info(s).effect_sounds_emitted);
    g->frame_game.flags|=1;CHECK(ssa_coop_session_respawn(s,2,320,victim)==0 && !info(s).effect_sounds_emitted);g->frame_game.flags&=~1u;
    g->map.data[g->map.sectors+10]=quiet->map.data[quiet->map.sectors+10]=8;
    SsaAudio *m=calloc(1,sizeof *m);CHECK(m && ssa_audio_init(m,rom,rn,rate)==1);ssa_audio_set_xm(m,NULL,1,1);
    CHECK(ssa_coop_session_respawn(s,2,320,victim)==1 && ssa_coop_session_respawn(q,2,320,victim)==1 && ranged_state(g)==ranged_state(quiet));
    CHECK(!g->coop_effect_sounds && !quiet->coop_effect_sounds && !info(s).effect_sounds_error && info(s).effect_sounds_emitted==1);
    listener(m,g);const SsaBody *b=&g->players[victim].entity.body;SsaAudioPoint p={b->x,b->y,b->z};CHECK(ssa_audio_source(m,SSA_AUDIO_SOURCE_PLAY,0x64,effect_token,&p)>=0);compare_pcm(s,m);
    CHECK(ssa_coop_session_close(&s)==1 && ssa_coop_session_close(&q)==1);free(m);++respawns;
}
int main(int argc,PathChar **argv){CHECK(argc==17);size_t rn,n;uint8_t *rom=readfile(argv[1],&rn);unsigned cases=0,steps=0,cues=0,guards=0;
    SsaCoopPreview *preview=calloc(1,sizeof *preview);SsaNativeGame *single=calloc(1,sizeof *single),*quiet=calloc(1,sizeof *quiet);SsaAudio *m=calloc(1,sizeof *m);CHECK(preview && single && quiet && m);
    SsaPcRenderer renderer={0};CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<14;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(preview,data,n)==1);unsigned count=preview->player_count,rate=count==2?8000:count==4?44100:48000;int offset=preview->starts[0][0].x-128;unsigned enemy=file>=5;
        for(unsigned variant=0;variant<(enemy?1u:11u);++variant)for(unsigned observer=0;observer<count;++observer){unsigned wall=!enemy && variant==10,selected=enemy || wall?3:variant+1,map=enemy || wall?0:1;
            SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,map,observer,rom,rn,NULL)==1);SsaNativeGame *g=ssa_coop_session_game(s);
            CHECK(ssa_coop_preview_build_entry(preview,map,observer,quiet,rom,rn)==1 && ssa_native_game_init_room(single,rom,rn,preview->campaign.maps[map],preview->campaign.map_sizes[map])==1);
            CHECK(ssa_coop_session_effect_sounds_set(s,1,0,1)==-1 && ssa_coop_session_music_start(s,1,0,rate,NULL)==1 && ssa_coop_session_effect_sounds_set(s,1,0,1)==1);
            CHECK(ssa_coop_session_effect_sounds_set(s,0,0,0)==-1 && ssa_coop_session_effect_sounds_set(s,1,1,0)==-1 && ssa_coop_session_effect_sounds_set(s,1,0,2)==-1);guards+=4;
            memset(m,0,sizeof *m);CHECK(ssa_audio_init(m,rom,rn,rate)==1);ssa_audio_set_xm(m,NULL,1,1);
            for(unsigned i=0;i<count;++i)if(i!=1){place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);place(quiet,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
            g->damage.god_mode=quiet->damage.god_mode=single->damage.god_mode=1;
            ssa_pc_input_runtime_focus(&single->input_runtime,1);ssa_pc_input_runtime_enable(&single->input_runtime,1);CHECK(ssa_native_game_select_weapon(single,selected)==1);
            memset(&oracle,0,sizeof oracle);oracle.game=single;original_event=single->weapon_ops.event;single->weapon_ops.event=oevent;single->weapon_ops.impact=oimpact;
            single->projectiles.particle_rules=NULL;single->projectile_ops.particle=oprojectile;single->projectiles.particle_sound=olanding;
            SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<count;++i)cmd[i].controls_enabled=1;unsigned enabled=1,expected=0;
            for(unsigned tick=0;tick<640;++tick){targets(g);targets(quiet);targets(single);int x=offset+(enemy?1880:1536),y=offset+(enemy?512:!tick?600:800);unsigned heading=enemy?49152:0;
                place(g,1,x,y,heading);place(quiet,1,x,y,heading);place(single,0,x,y,heading);
                g->players[1].motion.movement.impulse=quiet->players[1].motion.movement.impulse=single->players[0].motion.movement.impulse=0;
                if(tick==80){enabled=0;CHECK(ssa_coop_session_effect_sounds_set(s,1,tick,0)==1 && ssa_audio_source(m,SSA_AUDIO_SOURCE_STOP,SSA_AUDIO_SONGS,effect_token,NULL)>=0);}
                if(tick==120){enabled=1;CHECK(ssa_coop_session_effect_sounds_set(s,1,tick,1)==1 && ssa_coop_session_effect_sounds_set(s,1,tick,1)==1);}
                if(tick==95){uint32_t h=ranged_state(g);cmd[count-1].weapon=11;CHECK(ssa_coop_session_step(s,1,tick,cmd,count)==-1 && ranged_state(g)==h);cmd[count-1].weapon=0;g->frame_game.flags|=1;CHECK(ssa_coop_session_step(s,1,tick,cmd,count)==0);g->frame_game.flags&=~1u;CHECK(ranged_state(g)==h && info(s).effect_sounds_emitted==expected && !g->coop_effect_sounds);guards+=2;}
                unsigned fire=!enemy && ((tick>=40 && tick<140) || (tick>=200 && tick<250));cmd[1].weapon=tick?0:selected;cmd[1].fire_pressed=fire && !cmd[1].fire_held;cmd[1].fire_held=fire;oracle.count=0;CHECK(ssa_pc_input_runtime_button(&single->input_runtime,1,fire)==1);
                CHECK(ssa_coop_session_step(s,1,tick,cmd,count)==1 && ssa_coop_preview_traverse(quiet,tick,cmd,count)==1 && ssa_native_game_tick(single)==1);
                CHECK(ranged_state(g)==ranged_state(quiet) && !g->sound_serial && !g->coop_effect_sounds && !info(s).effect_sounds_error && !g->impact.random_state);
                listener(m,g);if(enabled)for(unsigned j=0;j<oracle.count;++j){CHECK(ssa_audio_source(m,SSA_AUDIO_SOURCE_PLAY,oracle.songs[j],effect_token,&oracle.points[j])>=0);++expected;++cues;}
                if(info(s).effect_sounds_emitted!=expected)fprintf(stderr,"cue file%d weapon%u observer%u tick%u expected%u got%llu\n",file,selected,observer,tick,expected,(unsigned long long)info(s).effect_sounds_emitted);
                CHECK(info(s).effect_sounds_emitted==expected);compare_pcm(s,m);++steps;
            }
            if((!enemy && selected!=7 && selected!=8) || file>=8)CHECK(expected>0);
            uint32_t h=ranged_state(g);CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
            renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
            CHECK(ranged_state(g)==h);void_floor(g);CHECK(ssa_coop_session_step(s,1,640,cmd,count)==SSA_COOP_TRAVERSE_FATAL && info(s).effect_sounds_emitted==expected && !g->coop_effect_sounds);
            SsaLoadControl ctl={cancel,s};CHECK(ssa_coop_session_retry(s,1,641,&ctl)==-1 && info(s).effect_sounds_emitted==expected && ssa_coop_session_retry(s,1,641,NULL)==1);
            CHECK(info(s).effect_sounds_enabled && !info(s).effect_sounds_error && !info(s).effect_sounds_emitted);g=ssa_coop_session_game(s);memset(cmd,0,sizeof cmd);for(unsigned i=0;i<count;++i)cmd[i].controls_enabled=1;
            unsigned tick=0,generation=2;
            if(!wall){flood_game=g;visibility=g->queries.ops.visibility;g->queries.ops.visibility=flood;
                while(tick<100 && !info(s).effect_sounds_error)CHECK(ssa_coop_session_step(s,2,tick++,cmd,count)==1);
                g->queries.ops.visibility=visibility;flood_game=NULL;CHECK(info(s).effect_sounds_error && !g->error_line && !g->coop_effect_sounds && !info(s).effect_sounds_emitted);++overflows;}
            place(g,0,offset+3500,offset+512,0);CHECK(ssa_coop_session_step(s,2,tick++,cmd,count)==1 && ssa_coop_session_at_exit(s));
            if(!map){CHECK(ssa_coop_session_advance(s,2,tick,&ctl)==-1 && ssa_coop_session_advance(s,2,tick,NULL)==1);
                CHECK(info(s).effect_sounds_enabled && !info(s).effect_sounds_error && !info(s).effect_sounds_emitted);g=ssa_coop_session_game(s);generation=3;tick=0;
                place(g,0,offset+3500,offset+512,0);CHECK(ssa_coop_session_step(s,generation,tick++,cmd,count)==1);}
            CHECK(ssa_coop_session_advance(s,generation,tick,NULL)==2);++generation;
            int16_t silence[128];CHECK(ssa_coop_session_music_render(s,generation,tick,silence,64)==1);for(unsigned i=0;i<128;++i)CHECK(!silence[i]);
            CHECK(ssa_coop_session_music_stop(s,generation,tick)==1 && !info(s).effect_sounds_enabled && ssa_coop_session_close(&s)==1);ssa_native_game_free(single);ssa_native_game_free(quiet);++cases;
        }ssa_coop_preview_free(preview);free(data);
    }
    for(int file=14;file<17;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(preview,data,n)==1);unsigned count=preview->player_count;for(unsigned observer=0;observer<count;++observer)respawn_case(data,n,rom,rn,observer,count==2?8000:count==4?44100:48000);ssa_coop_preview_free(preview);free(data);}
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(m);free(single);free(quiet);free(preview);free(rom);
    printf("PASS effect sounds: %u observer/weapon cases, %u PCM/quiet comparisons, %u cues, %u guards, %u cancellations, %u overflows, %u requested respawns\n",cases,steps,cues,guards,cancels,overflows,respawns);return 0;
}
