#include "net_test_relay.h"
#define SSA_COOP_RANGED_MAIN live_baseline_unused
#include "test_coop_ranged.c"
#include "ssa/coop_connection.h"
#include "ssa/net.h"
#include "../platform/win32/vulkan_renderer.h"
#include "../src/coop_agreement_internal.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"live owner line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned live_teams,live_worlds,live_steps,live_guards,live_draws,live_cancels,live_callbacks,live_closes,live_fatals,live_departures;
static SsaCoopConnectionInfo live_info(SsaCoopConnection *c){SsaCoopConnectionInfo i;CHECK(ssa_coop_connection_info(c,&i)==1);return i;}
static SsaCoopMoveCommand live_input(unsigned slot,unsigned tick){SsaCoopMoveCommand c={0};unsigned v=slot+tick;
    c.keys=(v&1)?0x10:0x100;c.yaw_delta=v%16==0?-32768:v%16==1?32767:(int32_t)(v%65)-32;
    c.jump_down=v%19==0;c.controls_enabled=v%13!=0;c.weapon=v%11;c.fire_held=v%17==0;c.fire_pressed=v%23==0;return c;}
static SsaCoopConnectionConfig live_config(const void *p,size_t n,const uint8_t *rom,size_t rn,unsigned map,unsigned observer,unsigned ff){SsaCoopConnectionConfig c={p,n,rom,rn,map,observer,ff};return c;}
static void live_guard(const SsaCoopConnectionConfig *cfg,unsigned kind){SsaCoopConnection *c=NULL;SsaNet *listener=ssa_net_host(0,SSA_COOP_STREAM_PROTOCOL,0);CHECK(listener);
    CHECK(cfg->observer?ssa_coop_connection_join_live(&c,cfg,"127.0.0.1",ssa_net_port(listener),0,NULL)==1:ssa_coop_connection_host_live(&c,cfg,0,0,NULL)==1);
    SsaNativeGame *g=ssa_coop_connection_game(c);CHECK(g);uint32_t h=ranged_state(g);
    switch(kind){case 0:++g->frame_game.counter;break;case 1:g->frame_game.flags|=1;break;case 2:g->error_line=1;break;case 3:g->world.query_active=1;break;default:g->finished=1;break;}
    CHECK(ssa_coop_connection_poll(c,1)==-1 && live_info(c).stop==SSA_COOP_CONNECTION_FAILED && live_info(c).local_error);
    if(kind==3){SsaCoopConnection *same=c;CHECK(ssa_coop_connection_close(&c)==-1 && c==same && ssa_coop_connection_game(c)==g);++live_closes;}
    switch(kind){case 0:--g->frame_game.counter;break;case 1:g->frame_game.flags&=~1u;break;case 2:g->error_line=0;break;case 3:g->world.query_active=0;break;default:g->finished=0;break;}
    SsaCoopMoveCommand input={0};CHECK(ranged_state(g)==h && ssa_coop_connection_submit(c,2+cfg->friendly_fire,0,&input,2)==-1 && ssa_coop_connection_step(c,2+cfg->friendly_fire,0,2)==-1);
    CHECK(ssa_coop_connection_close(&c)==1 && !c);ssa_net_close(listener);++live_guards;
}
typedef struct LiveCancel {unsigned calls,stop;SsaCoopConnection **out,*old;SsaNativeGame *world;uint32_t hash;} LiveCancel;
static int live_cancel(void *v){LiveCancel *c=v;CHECK(!*c->out && ssa_coop_connection_game(c->old)==c->world && ranged_state(c->world)==c->hash);++live_callbacks;return ++c->calls!=c->stop;}
static void live_cancellation(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn){SsaCoopConnection *old=NULL,*next=NULL;SsaCoopConnectionConfig cfg=live_config(data,n,rom,rn,0,0,1);
    CHECK(ssa_coop_connection_host_live(&old,&cfg,0,0,NULL)==1);SsaNativeGame *g=ssa_coop_connection_game(old);LiveCancel c={0,0,&next,old,g,ranged_state(g)};SsaLoadControl control={live_cancel,&c};
    CHECK(ssa_coop_connection_host_live(&old,&cfg,0,0,&control)==-1 && !c.calls);
    cfg.map=1;cfg.friendly_fire=0;
    for(unsigned guest=0;guest<2;++guest){cfg.observer=guest;c.calls=c.stop=0;
        CHECK(guest?ssa_coop_connection_join_live(&next,&cfg,"127.0.0.1",ssa_coop_connection_port(old),0,&control)==1:ssa_coop_connection_host_live(&next,&cfg,0,0,&control)==1);
        unsigned total=c.calls;CHECK(total>=3 && ssa_coop_connection_close(&next)==1);
        for(unsigned stop=1;stop<=total;++stop){c.calls=0;c.stop=stop;
            CHECK(guest?ssa_coop_connection_join_live(&next,&cfg,"127.0.0.1",ssa_coop_connection_port(old),0,&control)==-1:ssa_coop_connection_host_live(&next,&cfg,0,0,&control)==-1);
            CHECK(!next && c.calls==stop && ranged_state(g)==c.hash);++live_cancels;}
    }CHECK(ssa_coop_connection_close(&old)==1);
}
static void live_team(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned players,unsigned map,unsigned ff,SsaPcRenderer *renderer,SsaVulkanRenderer *vk){
    SsaCoopConnection *c[16]={0};SsaCoopSession *reference[16]={0};SsaNativeGame *world[16],*baseline[16];Relay wire[15];unsigned checked[16]={0};
    uint8_t *source=malloc(n);CHECK(source);memcpy(source,data,n);SsaCoopConnectionConfig cfg=live_config(source,n,rom,rn,map,0,ff);
    CHECK(ssa_coop_connection_host_live(&c[0],&cfg,0,0,NULL)==1);
    for(unsigned slot=players-1;slot;--slot){cfg.observer=slot;uint16_t p=relay_open(&wire[slot-1],ssa_coop_connection_port(c[0]));CHECK(ssa_coop_connection_join_live(&c[slot],&cfg,"127.0.0.1",p,0,NULL)==1);}
    memset(source,0,n);free(source);
    for(unsigned slot=0;slot<players;++slot){CHECK(ssa_coop_session_open(&reference[slot],data,n,map,slot,rom,rn,NULL)==1 && ssa_coop_session_lifecycle_start(reference[slot],1,0)==1 && ssa_coop_session_friendly_fire_set(reference[slot],2,0,ff)==1);
        world[slot]=ssa_coop_connection_game(c[slot]);baseline[slot]=ssa_coop_session_game(reference[slot]);CHECK(world[slot] && baseline[slot] && ranged_state(world[slot])==ranged_state(baseline[slot]));}
    uint64_t now,started=0,hold=0;unsigned loss=0;
    for(now=0;now<28000;now+=5){unsigned done=0;for(unsigned i=1;i<players;++i)relay_pump(&wire[i-1]);
        for(unsigned reverse=players;reverse;--reverse){unsigned slot=reverse-1;uint32_t hash=ranged_state(world[slot]);
            CHECK(ssa_coop_connection_poll(c[slot],now)==0 && ranged_state(world[slot])==hash);SsaCoopConnectionInfo info=live_info(c[slot]);unsigned tick=info.current.tick;
            CHECK(info.live && !info.stop && !info.entry.tick && info.current.generation==2+ff && info.current.observer==slot && info.relay.commands.tick==tick && world[slot]->frame_game.counter==tick && ssa_coop_connection_game(c[slot])==world[slot]);
            if(info.agreement.state!=SSA_COOP_AGREEMENT_AGREED){CHECK(!tick);continue;}
            if(!started){started=now;hold=now+200;}if(tick>=96){++done;continue;}
            SsaCoopMoveCommand input=live_input(slot,tick),bad=input;
            if(!checked[slot]){CHECK(ssa_coop_connection_submit(c[slot],3+ff,tick,&input,now)==-1 && ssa_coop_connection_step(c[slot],2+ff,tick+1,now)==-1);bad.weapon=11;
                CHECK(ssa_coop_connection_submit(c[slot],2+ff,tick,&bad,now)==-1 && !live_info(c[slot]).stop && ranged_state(world[slot])==hash);checked[slot]=1;live_guards+=3;}
            CHECK(ssa_coop_connection_submit(c[slot],2+ff,tick,&input,now)>=0 && ssa_coop_connection_submit(c[slot],2+ff,tick,&input,now)==0 && ranged_state(world[slot])==hash);
            if(!slot && now<hold)continue;
            int result=ssa_coop_connection_step(c[slot],2+ff,tick,now);CHECK(result>=0 && result<=1);if(!result){CHECK(ranged_state(world[slot])==hash);continue;}
            SsaCoopMoveCommand direct[16];for(unsigned i=0;i<players;++i)direct[i]=live_input(i,tick);
            CHECK(ssa_coop_session_step(reference[slot],2+ff,tick,direct,players)==1 && ranged_state(world[slot])==ranged_state(baseline[slot]));
            hash=ranged_state(world[slot]);CHECK(ssa_coop_connection_step(c[slot],2+ff,tick,now)==-1 && ssa_coop_connection_step(c[slot],2+ff,tick+1,now)==0 && ranged_state(world[slot])==hash);
            CHECK(live_info(c[slot]).current.tick==tick+1 && !live_info(c[slot]).entry.tick);++live_steps;
        }
        if(!loss && world[0]->frame_game.counter>=16){for(unsigned i=1;i<players;++i)wire[i-1].dropped&=~((1u<<4)|(1u<<5));loss=1;hold=now+200;}
        if(done==players)break;
    }CHECK(now<28000 && started && loss);
    for(unsigned i=0;i<players;++i){uint32_t h=ranged_state(world[i]);CHECK(ssa_native_game_draw(world[i])==1 && ssa_pc_scene_draw(renderer,world[i])==1);
        renderer->hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(renderer,world[i])==1);renderer->hardware=NULL;CHECK(ranged_state(world[i])==h && h==ranged_state(baseline[i]));live_draws+=3;++live_worlds;}
    unsigned victim=players-1;
    if(map){SsaNativeGame *g=world[0];int offset=g->plan.player_starts[0].x-128;g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;
        for(unsigned i=0;i<players;++i)place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);
        SsaCoopMoveCommand input={0};input.controls_enabled=1;for(unsigned i=0;i<players;++i)CHECK(ssa_coop_connection_submit(c[i],2+ff,96,&input,now)==1);
        int result=0;uint64_t end=now+3000;
        for(;now<end && !result;now+=5){for(unsigned i=1;i<players;++i)relay_pump(&wire[i-1]);for(unsigned i=1;i<players;++i)CHECK(ssa_coop_connection_poll(c[i],now)==0);result=ssa_coop_connection_step(c[0],2+ff,96,now);}
        CHECK(result==2 && live_info(c[0]).stop==SSA_COOP_CONNECTION_FATAL && live_info(c[0]).current.tick==97 && live_info(c[0]).current.status==SSA_COOP_SESSION_FATAL && !live_info(c[0]).local_error);
        uint32_t h=ranged_state(g);CHECK(ssa_coop_connection_step(c[0],2+ff,97,now)==-1 && ssa_coop_connection_submit(c[0],2+ff,97,&input,now)==-1 && ssa_coop_connection_poll(c[0],now)==-1 && ranged_state(g)==h);++live_fatals;
        g->world.query_active=1;SsaCoopConnection *same=c[0];CHECK(ssa_coop_connection_close(&c[0])==-1 && c[0]==same && live_info(c[0]).stop==SSA_COOP_CONNECTION_FATAL);g->world.query_active=0;++live_closes;victim=0;
    }else{CHECK(ssa_coop_connection_close(&c[victim])==1);++live_departures;}
    unsigned witness=victim?0:1;uint32_t before=ranged_state(world[witness]);uint64_t end=now+3000;
    for(;now<end && !live_info(c[witness]).stop;now+=5){for(unsigned i=1;i<players;++i)relay_pump(&wire[i-1]);for(unsigned i=0;i<players;++i)if(i!=victim && c[i])(void)ssa_coop_connection_poll(c[i],now);}
    CHECK(live_info(c[witness]).stop==SSA_COOP_CONNECTION_FAILED && !live_info(c[witness]).local_error && live_info(c[witness]).agreement.failure==SSA_COOP_AGREEMENT_LEFT && ranged_state(world[witness])==before && live_info(c[witness]).current.tick==96);
    for(unsigned i=0;i<players;++i){CHECK(ssa_coop_connection_close(&c[i])==1 && ssa_coop_session_close(&reference[i])==1);}
    for(unsigned i=1;i<players;++i){CHECK(wire[i-1].duplicates && (wire[i-1].dropped&0x3e)==0x3e);CLOSE(wire[i-1].socket);}
    for(unsigned i=0;i<players;++i){cfg=live_config(data,n,rom,rn,map,i,ff);live_guard(&cfg,(i+map+ff)%5);}++live_teams;
}
int main(int argc,PathChar **argv){CHECK(argc==11);size_t rn;uint8_t *rom=readfile(argv[1],&rn);SsaPcRenderer renderer={0};CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
    for(unsigned file=2;file<11;++file){size_t n;uint8_t *data=readfile(argv[file],&n);unsigned players=(file-2)%3==0?2:(file-2)%3==1?4:16;
        for(unsigned map=0;map<2;++map)for(unsigned ff=0;ff<2;++ff)live_team(data,n,rom,rn,players,map,ff,&renderer,vk);
        live_cancellation(data,n,rom,rn);free(data);}
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);ssa_pc_renderer_free(&renderer);free(rom);
    printf("PASS owned live co-op: %u teams, %u observer worlds, %u owned/direct ticks, %u guards, %u renderer draws, %u cancelled opens, %u callback checks, %u retained close failures, %u local fatal stops, %u departures; exact-once owned execution, no checksum or lifecycle agreement\n",live_teams,live_worlds,live_steps,live_guards,live_draws,live_cancels,live_callbacks,live_closes,live_fatals,live_departures);return 0;
}
