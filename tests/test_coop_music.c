#include "ssa/coop_session.h"
#include "ssa/pc_scene.h"
#include "ssa/audio.h"
#ifdef _WIN32
#include "vulkan_renderer.h"
#include <wchar.h>
typedef wchar_t PathChar;
#ifndef main
#define main wmain
#endif
#define open_input(path) _wfopen(path,L"rb")
#define TEST_RENDERERS "Original/Software/Vulkan"
#else
typedef char PathChar;
#define open_input(path) fopen(path,"rb")
#define TEST_RENDERERS "Original/Software"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop music line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
#include "coop_audio_oracle.inc"
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
static uint32_t state(SsaNativeGame *g){uint32_t h=ssa_native_game_arena_checksum(g);
#define H(v) bytes(&h,&(v),sizeof(v))
    H(g->score);H(g->coop_weapon_controls);H(g->pickup.game.collected);H(g->custom.activated);H(g->custom.ankh_collected);H(g->custom.armed_at);H(g->lava_ticks);H(g->custom.ticks);H(g->custom.events_fired);H(g->custom.event_armed);H(g->custom.mover_wait);H(g->custom.unlocked_movers);H(g->custom.switches_on);
    H(g->coop_teleport_cooldowns);H(g->frame_game);H(g->decoration_ticks);bytes(&h,g->map.data,g->map.size);
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerRuntime *r=i==g->local_player?&g->player:&g->remote_players[i];SsaPlayerSpawn *p=&g->players[i];
        H(p->motion);H(p->vertical);H(p->inventory);H(p->entity.body);H(r->camera);H(r->jump);H(r->pose);H(r->frame.timer);H(r->contact_impulse);}
#undef H
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];bytes(&h,&a->owned,sizeof a->owned);bytes(&h,&a->animation,6);}
    return h;
}
static void place(SsaNativeGame *g,unsigned i,int x,int y,unsigned heading){SsaPlayerSpawn *p=&g->players[i];
    CHECK(ssa_world_remove(&g->world,&p->entity)==1);p->entity.body.x=x*65536;p->entity.body.y=y*65536;
    p->entity.body.velocity_x=p->entity.body.velocity_y=p->entity.body.velocity_z=0;
    CHECK(ssa_world_insert(&g->world,&p->entity)==1);p->entity.body.z=p->entity.body.floor*65536;p->motion.velocity_z=0;
    p->motion.x=p->entity.body.x;p->motion.y=p->entity.body.y;p->motion.z=p->entity.body.z;
    p->motion.movement.heading=(uint16_t)heading;p->motion.facing=(uint8_t)(heading>>8);
}

enum { FRAMES=512, TICKS=80 };
static SsaCoopMusicInfo info(SsaCoopSession *s){SsaCoopMusicInfo v;CHECK(ssa_coop_session_music_info(s,&v)==1);return v;}
static void same_info(SsaCoopSession *s,SsaCoopMusicInfo old){SsaCoopMusicInfo now=info(s);
    CHECK(now.generation==old.generation && now.tick==old.tick && now.changed_tick==old.changed_tick &&
        now.enabled==old.enabled && now.sample_rate==old.sample_rate && now.selection==old.selection &&
        now.suspended==old.suspended && now.frames==old.frames);}
static void silence(const int16_t *pcm){for(unsigned i=0;i<2*FRAMES;++i)CHECK(!pcm[i]);}
static void render(SsaCoopSession *s,SsaAudio *reference,unsigned silent){
    int16_t actual[2*FRAMES],expected[2*FRAMES];SsaCoopMusicInfo v=info(s);
    SsaNativeGame *g=ssa_coop_session_game(s);uint32_t before=state(g);
    CHECK(ssa_coop_session_music_render(s,v.generation,v.tick,actual,FRAMES)==1 && state(g)==before);
    CHECK(ssa_audio_render(reference,expected,FRAMES)==1);
    if(memcmp(actual,expected,sizeof actual)){
        unsigned at=0;while(at<2*FRAMES && actual[at]==expected[at])++at;
        fprintf(stderr,"PCM mismatch gen%u tick%u cue%u frame%llu rate%u sample%u: %d != %d\n",v.generation,v.tick,v.selection,(unsigned long long)v.frames,v.sample_rate,at,actual[at],expected[at]);
    }
    CHECK(!memcmp(actual,expected,sizeof actual));
    if(silent==1)silence(actual);
    else if(silent==2){unsigned audible=0;for(unsigned i=0;i<2*FRAMES;++i)audible|=actual[i]!=0;CHECK(audible);}
    SsaCoopMusicInfo after=info(s);CHECK(after.frames==v.frames+FRAMES && after.selection==v.selection);same_info(s,after);
}
static void frozen(SsaCoopSession *s){int16_t pcm[2*FRAMES];SsaCoopMusicInfo v=info(s);
    CHECK(v.suspended && ssa_coop_session_music_render(s,v.generation,v.tick,pcm,FRAMES)==1);silence(pcm);same_info(s,v);
}
typedef struct Budget {SsaCoopSession **s;SsaNativeGame *g;uint32_t hash;unsigned calls,stop;} Budget;
static int proceed(void *context){Budget *b=context;SsaCoopSessionInfo v;SsaCoopMusicInfo m;int16_t pcm=123;
    ++b->calls;CHECK(ssa_coop_session_info(*b->s,&v)==1 && state(b->g)==b->hash);
    CHECK(ssa_coop_session_music_info(*b->s,&m)==-1 && !ssa_coop_session_game(*b->s));
    CHECK(ssa_coop_session_music_start(*b->s,v.generation,v.tick,44100,NULL)==-1);
    CHECK(ssa_coop_session_music_stop(*b->s,v.generation,v.tick)==-1);
    CHECK(ssa_coop_session_music_render(*b->s,v.generation,v.tick,&pcm,1)==-1 && pcm==123);
    CHECK(ssa_coop_session_advance(*b->s,v.generation,v.tick,NULL)==-1 && ssa_coop_session_retry(*b->s,v.generation,v.tick,NULL)==-1);
    CHECK(ssa_coop_session_close(b->s)==-1);return b->calls<b->stop;
}
static void select_reference(SsaAudio *m,SsaXm *track,unsigned gain){
    if(track)ssa_xm_restart(track);
    ssa_audio_set_xm(m,track,gain/65536.0,1);
}
int main(int argc,PathChar **argv){size_t rn,n;unsigned cases=0,changes=0,cancellations=0,late=0,steps=0;
    CHECK(argc==9);uint8_t *rom=readfile(argv[1],&rn),*borrowed=malloc(rn);CHECK(rn==0x800000 && borrowed);memcpy(borrowed,rom,rn);
    SsaCoopPreview *c=calloc(1,sizeof *c);SsaNativeGame *single=calloc(1,sizeof *single);SsaAudio *mix=calloc(1,sizeof *mix);
    SsaPcRenderer renderer={0};CHECK(c && single && mix && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);
        unsigned maximum=c->campaign.event_music_count==64,rate=maximum?8000:file<5?44100:48000;
        int offset=c->starts[0][0].x-128;SsaXm *initial[2]={0},*tracks[64]={0};
        for(unsigned observer=0;observer<c->player_count;++observer){
            /* Ordinary frontend entry creates fresh decoders, not a rewind of
             * a previous world's decoder/resampler state. */
            for(unsigned i=0;i<2;++i)if(c->campaign.music_sizes[i]){
                ssa_xm_free(initial[i]);initial[i]=ssa_xm_load(c->campaign.music[i],c->campaign.music_sizes[i],rate,c->campaign.music_repeat[i]);CHECK(initial[i]);}
            for(unsigned i=0;i<c->campaign.event_music_count;++i){
                ssa_xm_free(tracks[i]);tracks[i]=ssa_xm_load(c->campaign.event_tracks[i],c->campaign.event_sizes[i],rate,c->campaign.event_repeat[i]);CHECK(tracks[i]);}
            SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,0,observer,borrowed,rn,NULL)==1);
            SsaNativeGame *g=ssa_coop_session_game(s);SsaCoopMusicInfo before=info(s);
            CHECK(!before.enabled && !before.selection && !before.frames);
            CHECK(ssa_coop_session_music_start(s,0,0,rate,NULL)==-1 && ssa_coop_session_music_start(s,1,1,rate,NULL)==-1);
            CHECK(ssa_coop_session_music_start(s,1,0,7999,NULL)==-1 && ssa_coop_session_music_start(s,1,0,96001,NULL)==-1);same_info(s,before);
            for(unsigned stop=1;stop<=2;++stop){Budget b={&s,g,state(g),0,stop};SsaLoadControl control={proceed,&b};
                CHECK(ssa_coop_session_music_start(s,1,0,rate,&control)==-1 && b.calls==stop);same_info(s,before);++cancellations;}
            CHECK(ssa_coop_session_music_start(s,1,0,rate,NULL)==1 && ssa_coop_session_music_start(s,1,0,rate,NULL)==-1);
            memset(mix,0,sizeof *mix);CHECK(ssa_audio_init(mix,rom,rn,rate)==1);select_reference(mix,initial[0],c->campaign.music_gain[0]);
            render(s,mix,2);render(s,mix,0); /* Repeated reads/rendering do not retrigger. */
            CHECK(ssa_native_game_init_room(single,rom,rn,c->campaign.maps[0],c->campaign.map_sizes[0])==1);
            SsaCampaignPreview oracle=c->campaign;oracle.active=single;uint64_t seen=0;unsigned selected=0,changed_at=0,cues=0;
            place(g,1,offset+850,offset+850,0);place(single,0,offset+850,offset+850,0);
            SsaCoopMoveCommand commands[16]={0};for(unsigned i=0;i<c->player_count;++i)commands[i].controls_enabled=1;
            for(unsigned tick=0;tick<TICKS;++tick){
                before=info(s);uint32_t hash=state(g);commands[c->player_count-1].keys=0x80000000u;
                CHECK(ssa_coop_session_step(s,1,tick,commands,c->player_count)==-1 && state(g)==hash);same_info(s,before);
                commands[c->player_count-1].keys=0;g->frame_game.flags|=1;
                CHECK(ssa_coop_session_step(s,1,tick,commands,c->player_count)==0);frozen(s);g->frame_game.flags&=~1u;same_info(s,before);
                CHECK(ssa_coop_session_step(s,1,tick,commands,c->player_count)==1 && ssa_native_game_tick(single)==1);++steps;
                unsigned slot=999;int event=ssa_campaign_music_event(&oracle,single,&seen,&slot);CHECK(event>=0 && g->custom.events_fired==single->custom.events_fired);
                if(event){selected=slot==65535?65535:slot+1;changed_at=tick+1;++cues;
                    select_reference(mix,slot==65535?NULL:tracks[slot],slot==65535?65536:c->campaign.event_gains[slot]);}
                SsaCoopMusicInfo now=info(s);CHECK(now.selection==selected && now.changed_tick==changed_at);render(s,mix,selected==65535);
            }
            CHECK(cues==(maximum?1u:5u) && selected && selected!=65535);
            CHECK(ssa_xm_ended(tracks[selected-1])==!c->campaign.event_repeat[selected-1]);
            changes+=cues;ssa_native_game_free(single);
            uint32_t hash=state(g);CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
            renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
            CHECK(state(g)==hash);before=info(s);int16_t sentinel=321;
            CHECK(ssa_coop_session_music_render(s,0,TICKS,&sentinel,1)==-1 && sentinel==321);
            CHECK(ssa_coop_session_music_render(s,1,TICKS,&sentinel,SIZE_MAX)==-1 && sentinel==321);
            CHECK(ssa_coop_session_music_stop(s,0,TICKS)==-1);same_info(s,before);
            place(g,1,offset+1536,offset+512,0);CHECK(ssa_coop_session_step(s,1,TICKS,commands,c->player_count)==1);
            before=info(s);
            for(unsigned stop=1;stop<=2;++stop){Budget b={&s,g,state(g),0,stop};SsaLoadControl control={proceed,&b};
                CHECK(ssa_coop_session_advance(s,1,TICKS+1,&control)==-1 && b.calls==stop);same_info(s,before);++cancellations;}
            if(!observer){memset(borrowed,0,rn);CHECK(ssa_coop_session_advance(s,1,TICKS+1,NULL)==-1);memcpy(borrowed,rom,rn);same_info(s,before);}
            render(s,mix,0); /* Cancelled construction preserved exact old transport. */
            CHECK(ssa_coop_session_advance(s,1,TICKS+1,NULL)==1);g=ssa_coop_session_game(s);before=info(s);
            CHECK(before.generation==2 && !before.tick && !before.selection && !before.frames && before.sample_rate==rate);
            memset(mix,0,sizeof *mix);CHECK(ssa_audio_init(mix,rom,rn,rate)==1);select_reference(mix,initial[1],c->campaign.music_gain[1]);render(s,mix,!initial[1]);
            /* Existing explicit fatal/retry contract; controlled private hazard. */
            g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;
            CHECK(ssa_coop_session_step(s,2,0,commands,c->player_count)==SSA_COOP_TRAVERSE_FATAL);frozen(s);before=info(s);
            for(unsigned stop=1;stop<=2;++stop){Budget b={&s,g,state(g),0,stop};SsaLoadControl control={proceed,&b};
                CHECK(ssa_coop_session_retry(s,2,1,&control)==-1 && b.calls==stop);same_info(s,before);++cancellations;}
            CHECK(ssa_coop_session_retry(s,2,1,NULL)==1);g=ssa_coop_session_game(s);CHECK(!info(s).frames);
            if(initial[1]){ssa_xm_free(initial[1]);initial[1]=ssa_xm_load(c->campaign.music[1],c->campaign.music_sizes[1],rate,c->campaign.music_repeat[1]);CHECK(initial[1]);}
            memset(mix,0,sizeof *mix);CHECK(ssa_audio_init(mix,rom,rn,rate)==1);select_reference(mix,initial[1],c->campaign.music_gain[1]);render(s,mix,!initial[1]);
            place(g,1,offset+1536,offset+512,0);CHECK(ssa_coop_session_step(s,3,0,commands,c->player_count)==1);
            before=info(s);Budget b={&s,g,state(g),0,1};SsaLoadControl cancel={proceed,&b};
            CHECK(ssa_coop_session_advance(s,3,1,&cancel)==-1);same_info(s,before);++cancellations;
            CHECK(ssa_coop_session_advance(s,3,1,NULL)==2);frozen(s);
            CHECK(ssa_coop_session_music_start(s,4,1,rate,NULL)==-1 && ssa_coop_session_music_stop(s,4,1)==1 && ssa_coop_session_music_stop(s,4,1)==1);
            CHECK(ssa_coop_session_close(&s)==1);++cases;
        }
        /* Cue history is independent of whether a consumer is enabled. */
        SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,0,0,borrowed,rn,NULL)==1);SsaNativeGame *g=ssa_coop_session_game(s);
        place(g,1,offset+850,offset+850,0);SsaCoopMoveCommand commands[16]={0};
        for(unsigned i=0;i<TICKS;++i)CHECK(ssa_coop_session_step(s,1,i,commands,c->player_count)==1);
        unsigned selected=info(s).selection;CHECK(selected && selected!=65535 && !info(s).enabled);
        CHECK(ssa_coop_session_music_start(s,1,TICKS,rate,NULL)==1);
        ssa_xm_free(tracks[selected-1]);tracks[selected-1]=ssa_xm_load(c->campaign.event_tracks[selected-1],c->campaign.event_sizes[selected-1],rate,c->campaign.event_repeat[selected-1]);CHECK(tracks[selected-1]);
        memset(mix,0,sizeof *mix);CHECK(ssa_audio_init(mix,rom,rn,rate)==1);select_reference(mix,tracks[selected-1],c->campaign.event_gains[selected-1]);render(s,mix,0);
        CHECK(ssa_coop_session_music_stop(s,1,TICKS)==1 && info(s).selection==selected);
        CHECK(ssa_coop_session_music_start(s,1,TICKS,rate,NULL)==1);
        ssa_xm_free(tracks[selected-1]);tracks[selected-1]=ssa_xm_load(c->campaign.event_tracks[selected-1],c->campaign.event_sizes[selected-1],rate,c->campaign.event_repeat[selected-1]);CHECK(tracks[selected-1]);
        memset(mix,0,sizeof *mix);CHECK(ssa_audio_init(mix,rom,rn,rate)==1);select_reference(mix,tracks[selected-1],c->campaign.event_gains[selected-1]);render(s,mix,0);
        g->error_line=1;CHECK(ssa_coop_session_step(s,1,TICKS,commands,c->player_count)==-1);frozen(s);CHECK(ssa_coop_session_close(&s)==1);++late;
        for(unsigned i=0;i<2;++i)ssa_xm_free(initial[i]);
        for(unsigned i=0;i<64;++i)ssa_xm_free(tracks[i]);
        ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(c);free(single);free(mix);free(borrowed);free(rom);
    printf("PASS co-op music: %u observer/map cases, %u single-player event/PCM comparison steps, %u cue changes, %u cancellations, %u late attach/restart cases; 64-track boundary, carry/reset, retry/completion, paused/fatal/failed transport, stale guards and %s\n",cases,steps,changes,cancellations,late,TEST_RENDERERS);return 0;
}

