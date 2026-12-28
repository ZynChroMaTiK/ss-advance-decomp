/* Reuse owned-world setup, cancellation probes, renderer and PCM assertions. */
#define main music_fixture_main
#include "test_coop_music.c"
#undef main
#ifdef _WIN32
#define main wmain
#endif
typedef struct TestAudio {SsaAudio *m;const SsaSoundBank *bank;unsigned enabled;} TestAudio;
typedef struct App {
    SsaCampaignPreview custom_campaign;
    SsaNativeGame *game;
    unsigned custom_campaign_enabled,emitter_started,emitter_stopped;
    uint64_t sound_events_seen;
    uint64_t music_seen;SsaXm *event_track;
    TestAudio audio;
} App;
static int ssa_win32_audio_custom_sound(TestAudio *a,unsigned sound,uint64_t token,const SsaAudioPoint *p,unsigned radius){
    return !a->enabled || ssa_audio_pcm(a->m,&a->bank->sounds[sound],token,p,radius)>=0;
}
static int ssa_win32_audio_stop_custom_sound(TestAudio *a,uint64_t token){
    return ssa_audio_source(a->m,SSA_AUDIO_SOURCE_STOP,SSA_AUDIO_SONGS,token,NULL)>=0;
}
/* Actual unchanged single-player frontend policy, with synchronous mixer shims. */
#include "../platform/win32/game_campaign_sounds.inc"
static SsaCoopSoundInfo sound_info(SsaCoopSession *s){SsaCoopSoundInfo v;CHECK(ssa_coop_session_sounds_info(s,&v)==1);return v;}
static void sound_same(SsaCoopSession *s,SsaCoopSoundInfo old){SsaCoopSoundInfo v=sound_info(s);
    CHECK(v.generation==old.generation && v.tick==old.tick && v.enabled==old.enabled && v.error==old.error &&
        v.events_seen==old.events_seen && v.emitters_started==old.emitters_started && v.emitters_stopped==old.emitters_stopped);
}
static void enable(SsaCoopSession *s,App *a,unsigned enabled){SsaCoopMusicInfo v=info(s);SsaNativeGame *g=ssa_coop_session_game(s);uint32_t hash=state(g);
    CHECK(ssa_coop_session_sounds_set(s,v.generation,v.tick,enabled)==1 && state(g)==hash);a->audio.enabled=enabled;
    if(!enabled)for(unsigned i=0;i<80;++i)CHECK(ssa_win32_audio_stop_custom_sound(&a->audio,UINT64_C(0xF353410000000000)+i));
}
static void reference(SsaCoopSession *s,App *a){SsaNativeGame *g=ssa_coop_session_game(s),*p=a->game;
    /* Value projection for the frontend policy, not a copied native world. */
    p->players[0].entity.body=g->players[g->local_player].entity.body;
    p->players[0].inventory.health=100;p->player.camera.eye_z=g->player.camera.eye_z;
    p->custom.enabled=1;p->custom.events_fired=g->custom.events_fired;p->frame_game.flags=g->frame_game.flags;
    unsigned selected=0;int changed=ssa_campaign_music_event(&a->custom_campaign,p,&a->music_seen,&selected);CHECK(changed>=0);
    if(changed)select_reference(a->audio.m,selected==65535?NULL:a->event_track,selected==65535?65536:a->custom_campaign.event_gains[selected]);
    if(a->audio.enabled){int32_t sine,cosine;
        ssa_sincos(&g->math,g->players[g->local_player].motion.movement.heading,&sine,&cosine);
        SsaAudioListener listener={{p->players[0].entity.body.x,p->players[0].entity.body.y,p->player.camera.eye_z},cosine,-sine};
        CHECK(ssa_audio_listen(a->audio.m,&listener)==1);
    }
    CHECK(custom_sounds_tick(a));SsaCoopSoundInfo v=sound_info(s);
    CHECK(!v.error && v.enabled==a->audio.enabled && v.events_seen==a->sound_events_seen &&
        v.emitters_started==a->emitter_started && v.emitters_stopped==a->emitter_stopped);
}
static void reset_reference(App *a,const SsaCampaignPreview *c,unsigned map,const uint8_t *rom,size_t rn,unsigned rate,SsaXm **xm){
    ssa_xm_free(*xm);*xm=NULL;memset(a->audio.m,0,sizeof *a->audio.m);CHECK(ssa_audio_init(a->audio.m,rom,rn,rate)==1);
    if(c->music_sizes[map]){*xm=ssa_xm_load(c->music[map],c->music_sizes[map],rate,c->music_repeat[map]);CHECK(*xm);}
    select_reference(a->audio.m,*xm,c->music_gain[map]);a->custom_campaign=*c;a->custom_campaign.index=map;
    a->custom_campaign.active=a->game;a->custom_campaign_enabled=1;a->audio.bank=&c->sounds;
    a->sound_events_seen=0;a->emitter_started=a->emitter_stopped=0;
    ssa_xm_free(a->event_track);a->event_track=NULL;a->music_seen=0;
    if(c->event_music_count){CHECK(c->event_music_count==1);a->event_track=ssa_xm_load(c->event_tracks[0],c->event_sizes[0],rate,c->event_repeat[0]);CHECK(a->event_track);}
}
static int sound_proceed(void *context){Budget *b=context;SsaCoopSessionInfo v;SsaCoopSoundInfo out;
    CHECK(ssa_coop_session_info(*b->s,&v)==1);
    CHECK(ssa_coop_session_sounds_set(*b->s,v.generation,v.tick,0)==-1 && ssa_coop_session_sounds_info(*b->s,&out)==-1);
    return proceed(context);
}
#ifndef SSA_COOP_SOUNDS_MAIN
#define SSA_COOP_SOUNDS_MAIN main
#endif
int SSA_COOP_SOUNDS_MAIN(int argc,PathChar **argv){size_t rn,n;unsigned cases=0,steps=0,cancellations=0,late=0;
    CHECK(argc==9);uint8_t *rom=readfile(argv[1],&rn);SsaCoopPreview *c=calloc(1,sizeof *c);
    App *a=calloc(1,sizeof *a);CHECK(c && a);a->game=calloc(1,sizeof *a->game);a->audio.m=calloc(1,sizeof *a->audio.m);CHECK(a->game && a->audio.m);
    SsaPcRenderer renderer={0};CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);
        unsigned maximum=c->campaign.sounds.count==64,rate=maximum?8000:file<5?44100:48000;
        int offset=c->starts[0][0].x-128;SsaXm *xm=NULL;
        for(unsigned observer=0;observer<c->player_count;++observer){SsaCoopSession *s=NULL;
            CHECK(ssa_coop_session_open(&s,data,n,0,observer,rom,rn,NULL)==1);SsaNativeGame *g=ssa_coop_session_game(s);
            CHECK(ssa_coop_session_sounds_set(s,1,0,1)==-1);
            CHECK(ssa_coop_session_music_start(s,1,0,rate,NULL)==1);reset_reference(a,&c->campaign,0,rom,rn,rate,&xm);
            enable(s,a,1);enable(s,a,1);CHECK(ssa_coop_session_sounds_set(s,0,0,0)==-1 && ssa_coop_session_sounds_set(s,1,1,1)==-1 && ssa_coop_session_sounds_set(s,1,0,2)==-1);
            render(s,a->audio.m,!xm);unsigned remote=(observer+1)%c->player_count;
            place(g,remote,offset+850,offset+850,0);SsaCoopMoveCommand commands[16]={0};
            for(unsigned i=0;i<c->player_count;++i)commands[i].controls_enabled=1;
            for(unsigned tick=0;tick<TICKS;++tick){
                if(tick==6)enable(s,a,0);
                if(tick==9)enable(s,a,1);
                if(tick==10)place(g,observer,offset+1400,offset+512,0);
                if(tick==15)place(g,observer,offset+256,offset+128,0x4000);
                if(tick==18)place(g,observer,offset+256,offset+128,0xc000);
                SsaCoopSoundInfo before=sound_info(s);uint32_t hash=state(g);
                commands[c->player_count-1].keys=0x80000000u;
                CHECK(ssa_coop_session_step(s,1,tick,commands,c->player_count)==-1 && state(g)==hash);sound_same(s,before);
                commands[c->player_count-1].keys=0;g->frame_game.flags|=1;
                CHECK(ssa_coop_session_step(s,1,tick,commands,c->player_count)==0);frozen(s);sound_same(s,before);g->frame_game.flags&=~1u;
                CHECK(ssa_coop_session_step(s,1,tick,commands,c->player_count)==1);reference(s,a);
                render(s,a->audio.m,(!a->audio.m->xm && !a->audio.enabled)?1:(tick==15 || tick==18)?2:0);++steps;
            }
            CHECK(sound_info(s).events_seen==(maximum?UINT64_MAX:31));
            CHECK(maximum? a->audio.m->effect_drops>0:(sound_info(s).emitters_stopped&25)==25);
            uint32_t hash=state(g);CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
            renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
            CHECK(state(g)==hash);SsaCoopSoundInfo sb=sound_info(s);
            render(s,a->audio.m,0);sound_same(s,sb);
            place(g,remote,offset+1536,offset+512,0);CHECK(ssa_coop_session_step(s,1,TICKS,commands,c->player_count)==1);reference(s,a);
            SsaCoopMusicInfo mb=info(s);sb=sound_info(s);
            for(unsigned stop=1;stop<=2;++stop){Budget b={&s,g,state(g),0,stop};SsaLoadControl control={sound_proceed,&b};
                CHECK(ssa_coop_session_advance(s,1,TICKS+1,&control)==-1 && b.calls==stop);same_info(s,mb);sound_same(s,sb);++cancellations;}
            render(s,a->audio.m,0);CHECK(ssa_coop_session_advance(s,1,TICKS+1,NULL)==1);g=ssa_coop_session_game(s);
            CHECK(sound_info(s).enabled && !sound_info(s).events_seen && !sound_info(s).emitters_started);
            reset_reference(a,&c->campaign,1,rom,rn,rate,&xm);render(s,a->audio.m,!xm);
            g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;
            CHECK(ssa_coop_session_step(s,2,0,commands,c->player_count)==SSA_COOP_TRAVERSE_FATAL);frozen(s);sb=sound_info(s);
            for(unsigned stop=1;stop<=2;++stop){Budget b={&s,g,state(g),0,stop};SsaLoadControl control={sound_proceed,&b};
                CHECK(ssa_coop_session_retry(s,2,1,&control)==-1 && b.calls==stop);sound_same(s,sb);++cancellations;}
            CHECK(ssa_coop_session_retry(s,2,1,NULL)==1);g=ssa_coop_session_game(s);
            reset_reference(a,&c->campaign,1,rom,rn,rate,&xm);CHECK(sound_info(s).enabled && !sound_info(s).events_seen);render(s,a->audio.m,!xm);
            place(g,remote,offset+1536,offset+512,0);CHECK(ssa_coop_session_step(s,3,0,commands,c->player_count)==1);reference(s,a);
            Budget b={&s,g,state(g),0,1};SsaLoadControl cancel={sound_proceed,&b};
            CHECK(ssa_coop_session_advance(s,3,1,&cancel)==-1);++cancellations;
            CHECK(ssa_coop_session_advance(s,3,1,NULL)==2);frozen(s);
            CHECK(ssa_coop_session_sounds_set(s,4,1,1)==-1 && ssa_coop_session_sounds_set(s,4,1,0)==1);
            CHECK(ssa_coop_session_close(&s)==1);++cases;
        }
        /* Late attachment observes history without replaying one-shot events. */
        SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,0,0,rom,rn,NULL)==1);SsaNativeGame *g=ssa_coop_session_game(s);
        reset_reference(a,&c->campaign,0,rom,rn,rate,&xm);a->audio.enabled=0;
        place(g,1,offset+850,offset+850,0);SsaCoopMoveCommand commands[16]={0};
        for(unsigned i=0;i<10;++i){CHECK(ssa_coop_session_step(s,1,i,commands,c->player_count)==1);reference(s,a);}
        CHECK(ssa_coop_session_music_start(s,1,10,rate,NULL)==1);enable(s,a,1);render(s,a->audio.m,!xm);
        CHECK(ssa_coop_session_step(s,1,10,commands,c->player_count)==1);reference(s,a);render(s,a->audio.m,0);
        CHECK(ssa_coop_session_music_stop(s,1,11)==1 && !sound_info(s).enabled);
        SsaCoopSoundInfo saved=sound_info(s);CHECK(ssa_coop_session_music_start(s,1,11,rate,NULL)==1);sound_same(s,saved);
        g->error_line=1;CHECK(ssa_coop_session_sounds_set(s,1,11,1)==-1);frozen(s);CHECK(ssa_coop_session_close(&s)==1);++late;
        ssa_xm_free(xm);ssa_xm_free(a->event_track);a->event_track=NULL;ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(a->audio.m);free(a->game);free(a);free(c);free(rom);
    printf("PASS co-op sounds: %u observer/map cases, %u frontend-policy PCM comparisons, %u cancellations, %u late attachments; 64 sounds/events, 16 emitters, observer spatialization, caps, pause/rejection, retry/advance/completion and %s\n",cases,steps,cancellations,late,TEST_RENDERERS);return 0;
}
