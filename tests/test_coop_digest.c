#define SSA_COOP_SELECTION_MAIN digest_baseline_unused
#include "test_coop_selection.c"
#include "ssa/coop_digest.h"
#include "ssa/coop_verify.h"
#include "../platform/win32/vulkan_renderer.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"digest line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned cases,digests,draws,mutations,guards,audio_frames,rounds,lifecycles;
static void agreement(const SsaCoopDigest *a,const SsaCoopDigest *b,unsigned count){
    SsaCoopVerify *v[16];unsigned mismatch=memcmp(a->value,b->value,32)!=0;
    for(unsigned i=0;i<count;++i){v[i]=ssa_coop_verify_open(count,i,17,23,0);CHECK(v[i]);CHECK(ssa_coop_verify_submit(v[i],i==count-1?b->value:a->value)==1);}
    for(unsigned pass=0;pass<6;++pass){for(unsigned i=0;i<count;++i)CHECK(ssa_coop_verify_poll(v[i],pass)>=0);
        for(unsigned i=0;i<count;++i)for(unsigned j=0;j<count;++j)if(i!=j && (!i || !j) && ssa_coop_verify_info(v[i]).state<SSA_COOP_VERIFY_MATCHED){uint8_t bytes[SSA_COOP_VERIFY_MESSAGE];size_t n=0;
            int result=ssa_coop_verify_outgoing(v[i],j,bytes,sizeof bytes,&n);CHECK(result>=0);
            if(result){CHECK(ssa_coop_verify_receive(v[j],i,bytes,n)==1);CHECK(ssa_coop_verify_sent(v[i],j)==1);}}}
    for(unsigned i=0;i<count;++i){SsaCoopVerifyInfo info=ssa_coop_verify_info(v[i]);CHECK(info.state==(mismatch?SSA_COOP_VERIFY_DIVERGED:SSA_COOP_VERIFY_MATCHED));
        CHECK(info.mismatches==(mismatch?1u<<(count-1):0));if(mismatch)CHECK(info.first_mismatch==count-1 && !memcmp(info.expected,a->value,32) && !memcmp(info.actual,b->value,32));
        ssa_coop_verify_close(v[i]);}++rounds;
}
static SsaCoopDigest digest(SsaCoopSession *s){SsaCoopSessionInfo info;SsaCoopDigest out;
    CHECK(ssa_coop_session_info(s,&info)==1 && ssa_coop_session_digest(s,info.generation,info.tick,&out)==1);++digests;return out;}
static void same(const SsaCoopDigest *a,const SsaCoopDigest *b,unsigned observer,unsigned tick){
    for(unsigned i=0;i<SSA_COOP_DIGEST_SECTIONS;++i)if(memcmp(a->sections[i],b->sections[i],32)){
        fprintf(stderr,"observer%u tick%u differs section%u\n",observer,tick,i);exit(1);}
    CHECK(!memcmp(a,b,sizeof *a));
}
static void changed(SsaCoopSession *s,const SsaCoopDigest *base,unsigned section){SsaCoopDigest next=digest(s);
    CHECK(memcmp(next.value,base->value,32) && memcmp(next.sections[section],base->sections[section],32));
    agreement(base,&next,ssa_coop_session_game(s)->player_count);++mutations;}
static void probes(SsaCoopSession *s){SsaNativeGame *g=ssa_coop_session_game(s);SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(s,&info)==1);
    SsaCoopDigest base=digest(s),out,copy;memset(&out,0xad,sizeof out);copy=out;
    CHECK(ssa_coop_session_digest(s,info.generation+1,info.tick,&out)==-1 && !memcmp(&out,&copy,sizeof out));++guards;
    CHECK(ssa_coop_session_digest(s,info.generation,info.tick+1,&out)==-1 && !memcmp(&out,&copy,sizeof out));++guards;
    ++g->score;changed(s,&base,SSA_COOP_DIGEST_RULES);--g->score;
    --g->players[0].inventory.ammo[0];changed(s,&base,SSA_COOP_DIGEST_PLAYERS);++g->players[0].inventory.ammo[0];
    ++g->spawn.actors[99].parameter36;changed(s,&base,SSA_COOP_DIGEST_ACTORS);--g->spawn.actors[99].parameter36;
    g->map.data[g->map.sectors]^=1;changed(s,&base,SSA_COOP_DIGEST_WORLD);g->map.data[g->map.sectors]^=1;
    ++g->custom.ticks;changed(s,&base,SSA_COOP_DIGEST_CONTROLS);--g->custom.ticks;
    g->world.query_active=1;CHECK(ssa_coop_session_digest(s,info.generation,info.tick,&out)==-1 && !memcmp(&out,&copy,sizeof out));g->world.query_active=0;++guards;
    g->world.width+=1;CHECK(ssa_coop_session_digest(s,info.generation,info.tick,&out)==-1 && !memcmp(&out,&copy,sizeof out));g->world.width-=1;++guards;
    SsaEntity unknown={0};SsaEntity *saved=g->players[0].entity.block_next;g->players[0].entity.block_next=&unknown;
    CHECK(ssa_coop_session_digest(s,info.generation,info.tick,&out)==-1 && !memcmp(&out,&copy,sizeof out));g->players[0].entity.block_next=saved;++guards;
    unsigned pending=g->players[0].inventory.pending_count;g->players[0].inventory.pending_count=11;
    CHECK(ssa_coop_session_digest(s,info.generation,info.tick,&out)==-1 && !memcmp(&out,&copy,sizeof out));g->players[0].inventory.pending_count=(uint16_t)pending;++guards;
    unsigned flags=g->frame_game.flags;g->frame_game.flags|=1;
    CHECK(ssa_coop_session_digest(s,info.generation,info.tick,&out)==-1 && !memcmp(&out,&copy,sizeof out));g->frame_game.flags=(uint16_t)flags;++guards;
    out=digest(s);same(&base,&out,info.observer,info.tick);
    agreement(&base,&out,info.players);
    unsigned high=g->high_score,hud=g->hud_target_player,serial=g->sound_serial;uint8_t color=g->player_colors[0];
    g->high_score^=12345;g->hud_target_player^=7;g->sound_serial^=6789;g->player_colors[0]^=0xff;
    out=digest(s);same(&base,&out,info.observer,info.tick);g->high_score=high;g->hud_target_player=hud;g->sound_serial=serial;g->player_colors[0]=color;
}
static void checkpoint(SsaCoopSession *s,SsaCoopDigest *history,unsigned *index,unsigned observer){SsaCoopDigest out=digest(s);
    CHECK(*index<400);if(!observer)history[*index]=out;else same(&history[*index],&out,observer,*index);++*index;}
static int cancel_digest(void *unused){(void)unused;return 0;}
static void lifecycle(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned ff){
    SsaCoopDigest *history=calloc(400,sizeof *history);CHECK(history);unsigned count=2;
    for(unsigned observer=0;observer<count;++observer){unsigned at=0;SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,0,observer,rom,rn,NULL)==1);
        SsaNativeGame *g=ssa_coop_session_game(s);count=g->player_count;unsigned victim=count-1,gen=2+ff;int offset=g->plan.player_starts[0].x-128;
        CHECK(ssa_coop_session_lifecycle_start(s,1,0)==1 && ssa_coop_session_friendly_fire_set(s,2,0,ff)==1);
        SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<count;++i){cmd[i].controls_enabled=1;place(g,i,offset+1280+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
        place(g,victim,offset+128,offset+128,0);g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;
        checkpoint(s,history,&at,observer);
        for(unsigned tick=0;tick<303;++tick){CHECK(ssa_coop_session_step(s,gen,tick,cmd,count)==1);checkpoint(s,history,&at,observer);}
        CHECK(!g->players[victim].inventory.health);g->map.data[g->map.sectors+10]=8;g->players[victim].inventory.ammo[2]=17;
        CHECK(ssa_coop_session_respawn(s,gen,303,victim)==1);++gen;checkpoint(s,history,&at,observer);
        g->map.data[g->map.sectors+10]=255;for(unsigned i=0;i<count;++i)place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);
        CHECK(ssa_coop_session_step(s,gen,303,cmd,count)==SSA_COOP_TRAVERSE_FATAL);checkpoint(s,history,&at,observer);
        SsaCoopDigest before=digest(s);SsaLoadControl cancel={cancel_digest,NULL};CHECK(ssa_coop_session_retry(s,gen,304,&cancel)==-1);
        SsaCoopDigest after=digest(s);same(&before,&after,observer,304);++guards;
        CHECK(ssa_coop_session_retry(s,gen,304,NULL)==1);++gen;g=ssa_coop_session_game(s);checkpoint(s,history,&at,observer);
        place(g,0,offset+3500,offset+512,0);CHECK(ssa_coop_session_step(s,gen,0,cmd,count)==1 && ssa_coop_session_at_exit(s));checkpoint(s,history,&at,observer);
        before=digest(s);CHECK(ssa_coop_session_advance(s,gen,1,&cancel)==-1);after=digest(s);same(&before,&after,observer,1);++guards;
        CHECK(ssa_coop_session_advance(s,gen,1,NULL)==1);++gen;g=ssa_coop_session_game(s);checkpoint(s,history,&at,observer);
        place(g,0,offset+3500,offset+512,0);CHECK(ssa_coop_session_step(s,gen,0,cmd,count)==1 && ssa_coop_session_at_exit(s));checkpoint(s,history,&at,observer);
        before=digest(s);CHECK(ssa_coop_session_advance(s,gen,1,NULL)==2);++gen;after=digest(s);
        CHECK(memcmp(before.sections[SSA_COOP_DIGEST_SESSION],after.sections[SSA_COOP_DIGEST_SESSION],32));
        for(unsigned i=0;i<5;++i)CHECK(!memcmp(before.sections[i],after.sections[i],32));++mutations;
        checkpoint(s,history,&at,observer);CHECK(ssa_coop_session_close(&s)==1);++lifecycles;
    }free(history);
}
static void run(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned map,unsigned ff,unsigned ticks,SsaPcRenderer *renderer,SsaVulkanRenderer *vk){
    SsaCoopDigest *history=calloc(ticks+1,sizeof *history);CHECK(history);unsigned count=2;
    for(unsigned observer=0;observer<count;++observer){SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,map,observer,rom,rn,NULL)==1);
        CHECK(ssa_coop_session_lifecycle_start(s,1,0)==1 && ssa_coop_session_friendly_fire_set(s,2,0,ff)==1);
        SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(s,&info)==1);count=info.players;SsaNativeGame *g=ssa_coop_session_game(s);g->damage.god_mode=1;
        for(unsigned i=0;i<count;++i)for(unsigned j=0;j<10;++j)g->players[i].inventory.ammo[j]=100;
        if(observer){CHECK(ssa_coop_session_music_start(s,2+ff,0,(unsigned[]){8000,44100,48000}[observer%3],NULL)==1);
            CHECK(ssa_coop_session_sounds_set(s,2+ff,0,1)==1 && ssa_coop_session_footsteps_set(s,2+ff,0,1)==1 &&
                  ssa_coop_session_player_sounds_set(s,2+ff,0,1)==1 && ssa_coop_session_enemy_sounds_set(s,2+ff,0,1)==1 &&
                  ssa_coop_session_mover_sounds_set(s,2+ff,0,1)==1 && ssa_coop_session_damage_sounds_set(s,2+ff,0,1)==1 &&
                  ssa_coop_session_effect_sounds_set(s,2+ff,0,1)==1);}
        for(unsigned tick=0;tick<=ticks;++tick){SsaCoopDigest value=digest(s);
            if(!observer)history[tick]=value;else same(&history[tick],&value,observer,tick);
            if(!tick || tick==ticks){
                probes(s);CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(renderer,g)==1);renderer->hardware=ssa_vulkan_backend(vk);
                CHECK(ssa_pc_scene_draw(renderer,g)==1);renderer->hardware=NULL;SsaCoopDigest after=digest(s);same(&value,&after,observer,tick);draws+=3;
            }
            if(tick==ticks)break;
            SsaCoopMoveCommand commands[16]={0};for(unsigned i=0;i<count;++i){commands[i].controls_enabled=1;commands[i].weapon=1+((tick/24+i)%10);
                commands[i].fire_held=tick%24>=8;commands[i].fire_pressed=tick%24==8;commands[i].yaw_delta=(int32_t)((tick+i)%5)-2;}
            CHECK(ssa_coop_session_step(s,2+ff,tick,commands,count)==1);
            if(observer){int16_t pcm[128];CHECK(ssa_coop_session_music_render(s,2+ff,tick+1,pcm,64)==1);audio_frames+=64;}
        }
        CHECK(ssa_coop_session_close(&s)==1);++cases;
    }free(history);
}
int main(int argc,PathChar **argv){CHECK(argc>=3);size_t rn;uint8_t *rom=readfile(argv[1],&rn);SsaPcRenderer renderer={0};
    CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
    for(int i=2;i<argc;++i){size_t n;uint8_t *data=readfile(argv[i],&n);
        if(getenv("SSA_DIGEST_LIFECYCLE")){for(unsigned ff=0;ff<2;++ff)lifecycle(data,n,rom,rn,ff);}
        else for(unsigned map=0;map<2;++map)for(unsigned ff=0;ff<2;++ff)run(data,n,rom,rn,map,ff,240,&renderer,vk);free(data);}
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);ssa_pc_renderer_free(&renderer);free(rom);
    printf("PASS native digests: %u observer cases, %u digests, %u renderer draws, %u mutations, %u atomic guards, %u PCM frames, %u agreement rounds, %u lifecycle cases\n",cases,digests,draws,mutations,guards,audio_frames,rounds,lifecycles);return 0;
}
