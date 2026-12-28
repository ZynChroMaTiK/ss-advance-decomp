#include "net_test_relay.h"
#define SSA_COOP_RANGED_MAIN relay_native_baseline_unused
#include "test_coop_ranged.c"
#include "ssa/coop_relay.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"relay session line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned relay_teams,relay_worlds,relay_steps,relay_guards,relay_draws,relay_ahead;
static SsaCoopMoveCommand native_input(unsigned slot,unsigned tick){SsaCoopMoveCommand c={0};unsigned v=slot+tick;
    c.keys=(v&1)?0x10:0x100;c.yaw_delta=v%16==0?-32768:v%16==1?32767:(int32_t)(v%65)-32;
    c.jump_down=v%19==0;c.controls_enabled=v%13!=0;c.weapon=v%11;c.fire_held=v%17==0;c.fire_pressed=v%23==0;return c;}
static void native_team(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned players,unsigned map,unsigned ff,SsaPcRenderer *renderer,SsaVulkanRenderer *vk){
    SsaCoopSession *s[16]={0},*reference[16]={0};SsaCoopRelay *net[16]={0};SsaNativeGame *world[16],*baseline[16];SsaCoopAgreementDescriptor d[16];Relay wire[15];
    for(unsigned slot=0;slot<players;++slot){
        CHECK(ssa_coop_session_open(&s[slot],data,n,map,slot,rom,rn,NULL)==1 && ssa_coop_session_open(&reference[slot],data,n,map,slot,rom,rn,NULL)==1);
        CHECK(ssa_coop_session_lifecycle_start(s[slot],1,0)==1 && ssa_coop_session_lifecycle_start(reference[slot],1,0)==1);
        CHECK(ssa_coop_session_friendly_fire_set(s[slot],2,0,ff)==1 && ssa_coop_session_friendly_fire_set(reference[slot],2,0,ff)==1);
        CHECK(ssa_coop_agreement_describe(s[slot],&d[slot])==1);world[slot]=ssa_coop_session_game(s[slot]);baseline[slot]=ssa_coop_session_game(reference[slot]);CHECK(world[slot] && baseline[slot]);
    }
    net[0]=ssa_coop_relay_host(0,&d[0],0);CHECK(net[0]);
    for(unsigned slot=players-1;slot;--slot){uint16_t p=relay_open(&wire[slot-1],ssa_coop_relay_port(net[0]));net[slot]=ssa_coop_relay_join("127.0.0.1",p,&d[slot],slot,0);CHECK(net[slot]);}
    memset(d,0,sizeof d);uint64_t now,started=0,hold=0;unsigned loss=0;
    for(now=0;now<28000;now+=5){unsigned done=0;
        for(unsigned i=1;i<players;++i)relay_pump(&wire[i-1]);
        for(unsigned reverse=players;reverse;--reverse){unsigned slot=reverse-1;uint32_t hash=ranged_state(world[slot]);
            CHECK(ssa_coop_relay_poll(net[slot],now)==0 && ranged_state(world[slot])==hash);
            SsaCoopRelayInfo info=ssa_coop_relay_info(net[slot]);unsigned tick=info.commands.tick;
            CHECK(world[slot]->frame_game.counter==tick && ssa_coop_session_game(s[slot])==world[slot]);
            if(info.agreement.state!=SSA_COOP_AGREEMENT_AGREED){CHECK(!tick);continue;}
            if(!started){started=now;hold=now+200;}
            if(tick>=96){++done;continue;}
            SsaCoopMoveCommand local=native_input(slot,tick),batch[16],direct[16];CHECK(ssa_coop_relay_submit(net[slot],2+ff,tick,&local)>=0);
            if(!slot && now<hold)continue;
            int ready=ssa_coop_relay_take(net[slot],batch,players);CHECK(ready>=0);if(!ready)continue;
            for(unsigned i=0;i<players;++i){direct[i]=native_input(i,tick);CHECK(batch[i].keys==direct[i].keys && batch[i].yaw_delta==direct[i].yaw_delta &&
                batch[i].jump_down==direct[i].jump_down && batch[i].controls_enabled==direct[i].controls_enabled && batch[i].weapon==direct[i].weapon &&
                batch[i].fire_held==direct[i].fire_held && batch[i].fire_pressed==direct[i].fire_pressed);}
            if(tick==5){world[slot]->frame_game.flags|=1;uint32_t paused=ranged_state(world[slot]);
                CHECK(ssa_coop_session_step(s[slot],2+ff,tick,batch,players)==0 && ranged_state(world[slot])==paused && ssa_coop_relay_info(net[slot]).commands.state==SSA_COOP_COMMAND_TAKEN);
                world[slot]->frame_game.flags&=~1u;CHECK(ranged_state(world[slot])==hash);++relay_guards;}
            if(tick==6){CHECK(ssa_coop_session_step(s[slot],3+ff,tick,batch,players)==-1 && ranged_state(world[slot])==hash);++relay_guards;}
            CHECK(ssa_coop_session_step(s[slot],2+ff,tick,batch,players)==1 && ssa_coop_session_step(reference[slot],2+ff,tick,direct,players)==1);
            CHECK(ranged_state(world[slot])==ranged_state(baseline[slot]) && ssa_coop_relay_commit(net[slot],2+ff,tick)==1);++relay_steps;
            if(slot && world[0]->frame_game.counter<tick+1)++relay_ahead;
        }
        if(!loss && world[0]->frame_game.counter>=16){for(unsigned i=1;i<players;++i)wire[i-1].dropped&=~((1u<<4)|(1u<<5));loss=1;hold=now+200;}
        if(done==players)break;
    }CHECK(now<28000 && started && loss);
    for(unsigned i=0;i<players;++i){uint32_t hash=ranged_state(world[i]);CHECK(ssa_native_game_draw(world[i])==1 && ssa_pc_scene_draw(renderer,world[i])==1);
        renderer->hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(renderer,world[i])==1);renderer->hardware=NULL;
        CHECK(ranged_state(world[i])==hash && hash==ranged_state(baseline[i]));relay_draws+=3;++relay_worlds;
        ssa_coop_relay_close(net[i]);CHECK(ssa_coop_session_close(&s[i])==1 && ssa_coop_session_close(&reference[i])==1);}
    for(unsigned i=1;i<players;++i){CHECK(wire[i-1].duplicates && (wire[i-1].dropped&0x3e)==0x3e);CLOSE(wire[i-1].socket);}++relay_teams;
}
int main(int argc,PathChar **argv){CHECK(argc==11);size_t rn;uint8_t *rom=readfile(argv[1],&rn);
    SsaPcRenderer renderer={0};CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
    for(unsigned file=2;file<11;++file){size_t n;uint8_t *data=readfile(argv[file],&n);unsigned players=(file-2)%3==0?2:(file-2)%3==1?4:16;
        for(unsigned map=0;map<2;++map)for(unsigned ff=0;ff<2;++ff)native_team(data,n,rom,rn,players,map,ff,&renderer,vk);free(data);}
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);ssa_pc_renderer_free(&renderer);free(rom);
    printf("PASS native UDP relay: %u teams, %u observer worlds, %u relayed/direct tick comparisons, %u pause/rejection guards, %u renderer draws, %u guest-ahead observations; caller-owned worlds, no production checksum or lifecycle integration\n",relay_teams,relay_worlds,relay_steps,relay_guards,relay_draws,relay_ahead);return 0;
}
