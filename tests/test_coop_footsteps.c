#define SSA_COOP_SOUNDS_MAIN sounds_fixture_main
#include "test_coop_sounds.c"
#include "../src/coop_internal.h"
static SsaPlayerRuntime *step_player(SsaNativeGame *g,unsigned i){return i==g->local_player?&g->player:&g->remote_players[i];}
static void equal_world(SsaNativeGame *a,SsaNativeGame *b){
    CHECK(state(a)==state(b) && a->sound_serial==b->sound_serial && a->last_sound==b->last_sound);
    for(unsigned i=0;i<a->player_count;++i){SsaPlayerRuntime *x=step_player(a,i),*y=step_player(b,i);
        CHECK(!memcmp(&x->camera_frame,&y->camera_frame,sizeof x->camera_frame));
        CHECK(!memcmp(&x->game,&y->game,sizeof x->game));
    }
}
static void step_enable(SsaCoopSession *s,App *a,unsigned enabled){SsaCoopMusicInfo m=info(s);uint32_t hash=state(ssa_coop_session_game(s));
    CHECK(ssa_coop_session_footsteps_set(s,m.generation,m.tick,enabled)==1 && state(ssa_coop_session_game(s))==hash);
    if(!enabled)for(unsigned i=0;i<ssa_coop_session_game(s)->player_count;++i)
        CHECK(ssa_audio_source(a->audio.m,SSA_AUDIO_SOURCE_STOP,SSA_AUDIO_SONGS,32+i,NULL)>=0);
}
static unsigned step_reference(SsaNativeGame *g,App *a,const SsaBody *before,const SsaCameraFrame *old,unsigned tick,
                               unsigned enabled,unsigned *ground_suppressed,unsigned *wall_suppressed,unsigned *left,unsigned *right){
    int32_t sine,cosine;const SsaPlayerSpawn *observer=&g->players[g->local_player];
    ssa_sincos(&g->math,observer->motion.movement.heading,&sine,&cosine);
    SsaAudioListener listener={{observer->entity.body.x,observer->entity.body.y,g->player.camera.eye_z},cosine,-sine};
    if(enabled)CHECK(ssa_audio_listen(a->audio.m,&listener)==1);
    unsigned count=0;
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerSpawn *p=&g->players[i];SsaPlayerRuntime *r=step_player(g,i);
        SsaPlayerVertical vertical=p->vertical;SsaCamera camera=r->camera;SsaCameraFrame frame=old[i];
        frame.counter=(uint16_t)tick;frame.is_local=1;frame.footsteps_muted=0;
        /* Actual original camera routine on values; it cannot alter the world. */
        int song=ssa_camera_step(&p->entity.body,&vertical,&camera,&frame,&g->math);
        CHECK(frame.previous_bob==r->camera_frame.previous_bob);
        if(!song)continue;
        CHECK(song==13 || song==14);
        const SsaBody *b=&p->entity.body;int64_t dx=(int64_t)b->x-before[i].x,dy=(int64_t)b->y-before[i].y;
        if(b->z!=(int32_t)b->floor*65536 || before[i].z>(int32_t)before[i].floor*65536){++*ground_suppressed;continue;}
        if(!p->inventory.health || !(p->motion.movement.keys&0x3c0))continue;
        if(dx> -4096 && dx<4096 && dy> -4096 && dy<4096){++*wall_suppressed;continue;}
        if(!enabled)continue;
        SsaAudioPoint point={b->x,b->y,b->z};
        CHECK(ssa_audio_source(a->audio.m,i==g->local_player?SSA_AUDIO_SOURCE_PLAY:SSA_AUDIO_SOURCE_ENEMY_PLAY,
                              (unsigned)song,32+i,i==g->local_player?NULL:&point)>=0);
        if(song==13)++*left;else ++*right;
        ++count;
    }
    return count;
}
static int step_proceed(void *context){Budget *b=context;SsaCoopSessionInfo info;
    CHECK(ssa_coop_session_info(*b->s,&info)==1 && ssa_coop_session_footsteps_set(*b->s,info.generation,info.tick,0)==-1);
    return sound_proceed(context);
}
int main(int argc,PathChar **argv){size_t rn,n;unsigned cases=0,comparisons=0,cancellations=0,left=0,right=0,air=0,wall=0;
    CHECK(argc==8);uint8_t *rom=readfile(argv[1],&rn);SsaCoopPreview *c=calloc(1,sizeof *c);
    SsaNativeGame *quiet=calloc(1,sizeof *quiet);App *a=calloc(1,sizeof *a);CHECK(c && quiet && a);
    a->game=calloc(1,sizeof *a->game);a->audio.m=calloc(1,sizeof *a->audio.m);CHECK(a->game && a->audio.m);
    SsaPcRenderer renderer={0};CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);
        unsigned rate=c->player_count==16?8000:file<5?44100:48000;int offset=c->starts[0][0].x-128;SsaXm *xm=NULL;
        for(unsigned observer=0;observer<c->player_count;++observer){SsaCoopSession *s=NULL;
            CHECK(ssa_coop_session_open(&s,data,n,0,observer,rom,rn,NULL)==1);
            CHECK(ssa_coop_preview_build_entry(c,0,observer,quiet,rom,rn)==1);SsaNativeGame *g=ssa_coop_session_game(s);
            CHECK(ssa_coop_session_footsteps_set(s,1,0,1)==-1 && !sound_info(s).footsteps_enabled);
            CHECK(ssa_coop_session_music_start(s,1,0,rate,NULL)==1);reset_reference(a,&c->campaign,0,rom,rn,rate,&xm);
            enable(s,a,1);step_enable(s,a,1);step_enable(s,a,1);
            CHECK(ssa_coop_session_footsteps_set(s,0,0,0)==-1 && ssa_coop_session_footsteps_set(s,1,1,1)==-1 && ssa_coop_session_footsteps_set(s,1,0,2)==-1);
            for(unsigned i=0;i<c->player_count;++i){place(g,i,c->starts[0][i].x,c->starts[0][i].y,0);place(quiet,i,c->starts[0][i].x,c->starts[0][i].y,0);}
            uint64_t submitted=0;SsaCoopMoveCommand commands[16]={0};unsigned case_left=left,case_right=right;
            for(unsigned tick=0;tick<240;++tick){
                if(tick==160)for(unsigned i=0;i<c->player_count;++i){int x=offset+128+100*(int)i;
                    place(g,i,x,offset+992,0);place(quiet,i,x,offset+992,0);}
                if(tick==208)step_enable(s,a,0);
                if(tick==224)step_enable(s,a,1);
                for(unsigned i=0;i<c->player_count;++i){commands[i]=(SsaCoopMoveCommand){0};commands[i].controls_enabled=!(tick>=192 && tick<208);
                    commands[i].keys=tick<16?0:tick>=208?0x80:tick>=80?0x40:((tick/16)&1)?0x40:0x80;
                    commands[i].jump_down=tick>=80 && tick<90;
                }
                SsaBody before[16];SsaCameraFrame cameras[16];for(unsigned i=0;i<c->player_count;++i){before[i]=quiet->players[i].entity.body;cameras[i]=step_player(quiet,i)->camera_frame;}
                SsaCoopSoundInfo old=sound_info(s);uint32_t hash=state(g);unsigned saved=commands[c->player_count-1].keys;
                commands[c->player_count-1].keys=0x80000000u;
                CHECK(ssa_coop_session_step(s,1,tick,commands,c->player_count)==-1 && state(g)==hash && sound_info(s).footsteps_emitted==submitted);sound_same(s,old);
                commands[c->player_count-1].keys=saved;g->frame_game.flags|=1;
                CHECK(ssa_coop_session_step(s,1,tick,commands,c->player_count)==0);frozen(s);CHECK(sound_info(s).footsteps_emitted==submitted);g->frame_game.flags&=~1u;
                SsaCoopFootsteps rejected,copy;memset(&rejected,0xa5,sizeof rejected);copy=rejected;
                CHECK(ssa_coop_traverse_footsteps(quiet,UINT32_MAX,commands,c->player_count,&rejected)==-1 && !memcmp(&copy,&rejected,sizeof copy));
                quiet->frame_game.flags|=1;
                CHECK(ssa_coop_traverse_footsteps(quiet,tick,commands,c->player_count,&rejected)==0 && !memcmp(&copy,&rejected,sizeof copy));
                quiet->frame_game.flags&=~1u;
                CHECK(ssa_coop_session_step(s,1,tick,commands,c->player_count)==1 && ssa_coop_preview_traverse(quiet,tick,commands,c->player_count)==1);equal_world(g,quiet);
                unsigned enabled=sound_info(s).footsteps_enabled;
                submitted+=step_reference(quiet,a,before,cameras,tick,enabled,&air,&wall,&left,&right);
                reference(s,a);render(s,a->audio.m,0);CHECK(sound_info(s).footsteps_emitted==submitted && !sound_info(s).footsteps_error);++comparisons;
                if(tick<16)CHECK(!submitted);
            }
            CHECK(left>case_left && right>case_right && submitted>0);equal_world(g,quiet);
            uint32_t hash=state(g);CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
            renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
            CHECK(state(g)==hash && sound_info(s).footsteps_emitted==submitted);ssa_native_game_free(quiet);
            step_enable(s,a,0);CHECK(!sound_info(s).footsteps_enabled);render(s,a->audio.m,0);step_enable(s,a,1);
            memset(commands,0,sizeof commands);place(g,(observer+1)%c->player_count,offset+1536,offset+512,0);
            CHECK(ssa_coop_session_step(s,1,240,commands,c->player_count)==1);reference(s,a);
            uint64_t count=sound_info(s).footsteps_emitted;CHECK(count==submitted);
            for(unsigned stop=1;stop<=2;++stop){Budget b={&s,g,state(g),0,stop};SsaLoadControl ctl={step_proceed,&b};
                CHECK(ssa_coop_session_advance(s,1,241,&ctl)==-1 && b.calls==stop && sound_info(s).footsteps_emitted==count);++cancellations;}
            render(s,a->audio.m,0);CHECK(ssa_coop_session_advance(s,1,241,NULL)==1);g=ssa_coop_session_game(s);
            CHECK(sound_info(s).footsteps_enabled && !sound_info(s).footsteps_emitted);reset_reference(a,&c->campaign,1,rom,rn,rate,&xm);render(s,a->audio.m,!xm);
            /* Prove a cue is captured before hazards, then prove a fatal batch
             * with identical motion publishes neither values nor audio. */
            CHECK(ssa_coop_preview_build_entry(c,1,observer,quiet,rom,rn)==1);
            for(unsigned i=0;i<c->player_count;++i){commands[i].controls_enabled=1;commands[i].keys=0x40;
                step_player(quiet,i)->camera_frame.previous_bob=-1;step_player(g,i)->camera_frame.previous_bob=-1;}
            SsaCoopFootsteps dry={0},fatal,untouched;unsigned produced=0;
            CHECK(ssa_coop_traverse_footsteps(quiet,0,commands,c->player_count,&dry)==1);
            for(unsigned i=0;i<c->player_count;++i)produced+=dry.song[i]!=0;
            CHECK(produced>0);ssa_native_game_free(quiet);
            CHECK(ssa_coop_preview_build_entry(c,1,observer,quiet,rom,rn)==1);
            for(unsigned i=0;i<c->player_count;++i)step_player(quiet,i)->camera_frame.previous_bob=-1;
            quiet->custom.architecture=0;memset(quiet->custom.surfaces,0,sizeof quiet->custom.surfaces);quiet->map.data[quiet->map.sectors+10]=255;
            memset(&fatal,0xa5,sizeof fatal);untouched=fatal;
            CHECK(ssa_coop_traverse_footsteps(quiet,0,commands,c->player_count,&fatal)==SSA_COOP_TRAVERSE_FATAL && !memcmp(&fatal,&untouched,sizeof fatal));ssa_native_game_free(quiet);
            g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;
            CHECK(ssa_coop_session_step(s,2,0,commands,c->player_count)==SSA_COOP_TRAVERSE_FATAL);frozen(s);CHECK(!sound_info(s).footsteps_emitted);
            memset(commands,0,sizeof commands);
            for(unsigned stop=1;stop<=2;++stop){Budget b={&s,g,state(g),0,stop};SsaLoadControl ctl={step_proceed,&b};
                CHECK(ssa_coop_session_retry(s,2,1,&ctl)==-1 && b.calls==stop && !sound_info(s).footsteps_emitted);++cancellations;}
            CHECK(ssa_coop_session_retry(s,2,1,NULL)==1);g=ssa_coop_session_game(s);CHECK(sound_info(s).footsteps_enabled && !sound_info(s).footsteps_emitted);
            reset_reference(a,&c->campaign,1,rom,rn,rate,&xm);render(s,a->audio.m,!xm);
            place(g,(observer+1)%c->player_count,offset+1536,offset+512,0);CHECK(ssa_coop_session_step(s,3,0,commands,c->player_count)==1);
            Budget b={&s,g,state(g),0,1};SsaLoadControl ctl={step_proceed,&b};CHECK(ssa_coop_session_advance(s,3,1,&ctl)==-1);++cancellations;
            CHECK(ssa_coop_session_advance(s,3,1,NULL)==2);frozen(s);
            CHECK(ssa_coop_session_footsteps_set(s,4,1,1)==-1 && ssa_coop_session_footsteps_set(s,4,1,0)==1);
            CHECK(ssa_coop_session_music_stop(s,4,1)==1 && !sound_info(s).footsteps_enabled && ssa_coop_session_close(&s)==1);++cases;
        }
        ssa_xm_free(xm);ssa_xm_free(a->event_track);a->event_track=NULL;ssa_coop_preview_free(c);free(data);
    }
    CHECK(air && wall && left && right);
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(a->audio.m);free(a->game);free(a);free(quiet);free(c);free(rom);
    printf("PASS co-op footsteps: %u observer/map cases, %u unchanged traversal/PCM comparisons, %u cancellations; %u left/%u right cues, %u airborne/%u blocked candidates suppressed; 2/4/16 players, XM/authored mixing, pause/rejection and %s\n",cases,comparisons,cancellations,left,right,air,wall,TEST_RENDERERS);return 0;
}
