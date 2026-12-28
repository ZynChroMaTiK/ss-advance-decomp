#define SSA_COOP_RANGED_MAIN commands_baseline_unused
#include "test_coop_ranged.c"
#include "ssa/coop_commands.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"command session line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned command_views,command_steps,command_guards,command_draws;
static void command_transfer(SsaCoopCommands *from,SsaCoopCommands *to,unsigned source,unsigned destination){
    uint8_t packet[SSA_COOP_COMMAND_MESSAGE];size_t n=0;
    CHECK(ssa_coop_commands_outgoing(from,destination,packet,sizeof packet,&n)==1);
    CHECK(ssa_coop_commands_sent(from,destination)==1 && ssa_coop_commands_receive(to,source,packet,n)==1);
}
static void command_view(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned map,unsigned observer,unsigned ff,SsaPcRenderer *renderer,SsaVulkanRenderer *vk){
    SsaCoopSession *a=NULL,*b=NULL;SsaCoopCommands *sequencer[16];SsaCoopSessionInfo info;
    CHECK(ssa_coop_session_open(&a,data,n,map,observer,rom,rn,NULL)==1 && ssa_coop_session_open(&b,data,n,map,observer,rom,rn,NULL)==1);
    CHECK(ssa_coop_session_lifecycle_start(a,1,0)==1 && ssa_coop_session_lifecycle_start(b,1,0)==1);
    CHECK(ssa_coop_session_friendly_fire_set(a,2,0,ff)==1 && ssa_coop_session_friendly_fire_set(b,2,0,ff)==1);
    CHECK(ssa_coop_session_info(a,&info)==1);SsaNativeGame *g=ssa_coop_session_game(a),*baseline=ssa_coop_session_game(b);CHECK(g && baseline);
    unsigned players=info.players;for(unsigned i=0;i<players;++i){sequencer[i]=ssa_coop_commands_open(players,i,info.generation,0);CHECK(sequencer[i]);}
    CHECK(ranged_state(g)==ranged_state(baseline));
    for(unsigned tick=0;tick<96;++tick){SsaCoopMoveCommand input[16]={0},decoded[16],chosen[16];
        for(unsigned i=0;i<players;++i){unsigned v=tick+i;input[i].keys=(v&1)?0x10:0x100;input[i].yaw_delta=v%16==0?-32768:v%16==1?32767:(int32_t)(v%65)-32;
            input[i].jump_down=v%19==0;input[i].controls_enabled=v%13!=0;input[i].weapon=v%11;input[i].fire_held=v%17==0;input[i].fire_pressed=v%23==0;
            CHECK(ssa_coop_commands_submit(sequencer[i],&input[i])==1);}
        uint32_t hash=ranged_state(g);
        for(unsigned i=players-1;i;--i)command_transfer(sequencer[i],sequencer[0],i,0);
        CHECK(ssa_coop_commands_take(sequencer[0],decoded,players)==0 && ranged_state(g)==hash);
        for(unsigned i=players-1;i;--i)command_transfer(sequencer[0],sequencer[i],0,i);
        for(unsigned i=0;i<players;++i){CHECK(ssa_coop_commands_take(sequencer[i],decoded,players)==1);
            for(unsigned j=0;j<players;++j){CHECK(decoded[j].keys==input[j].keys && decoded[j].yaw_delta==input[j].yaw_delta && decoded[j].jump_down==input[j].jump_down &&
                decoded[j].controls_enabled==input[j].controls_enabled && decoded[j].weapon==input[j].weapon && decoded[j].fire_held==input[j].fire_held && decoded[j].fire_pressed==input[j].fire_pressed);}
            if(i==observer)memcpy(chosen,decoded,players*sizeof *chosen);}
        if(tick==5){g->frame_game.flags|=1;uint32_t paused=ranged_state(g);
            CHECK(ssa_coop_session_step(a,info.generation,tick,chosen,players)==0 && ranged_state(g)==paused && ssa_coop_commands_info(sequencer[observer]).state==SSA_COOP_COMMAND_TAKEN);
            g->frame_game.flags&=~1u;CHECK(ranged_state(g)==hash);++command_guards;}
        if(tick==6){CHECK(ssa_coop_session_step(a,info.generation+1,tick,chosen,players)==-1 && ranged_state(g)==hash && ssa_coop_commands_info(sequencer[observer]).tick==tick);++command_guards;}
        CHECK(ssa_coop_session_step(a,info.generation,tick,chosen,players)==1);
        CHECK(ssa_coop_session_step(b,info.generation,tick,input,players)==1 && ranged_state(g)==ranged_state(baseline));
        for(unsigned i=0;i<players;++i)CHECK(ssa_coop_commands_commit(sequencer[i],info.generation,tick)==1);
        ++command_steps;
    }
    uint32_t hash=ranged_state(g);CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(renderer,g)==1);
    renderer->hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(renderer,g)==1);renderer->hardware=NULL;
    CHECK(ranged_state(g)==hash && hash==ranged_state(baseline));command_draws+=3;
    for(unsigned i=0;i<players;++i)ssa_coop_commands_close(sequencer[i]);
    CHECK(ssa_coop_session_close(&a)==1 && ssa_coop_session_close(&b)==1);++command_views;
}
int main(int argc,PathChar **argv){CHECK(argc==11);size_t rn;uint8_t *rom=readfile(argv[1],&rn);
    SsaPcRenderer renderer={0};CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
    for(unsigned file=2;file<11;++file){size_t n;uint8_t *data=readfile(argv[file],&n);unsigned players=(file-2)%3==0?2:(file-2)%3==1?4:16;
        for(unsigned map=0;map<2;++map)for(unsigned ff=0;ff<2;++ff)for(unsigned observer=0;observer<players;++observer)command_view(data,n,rom,rn,map,observer,ff,&renderer,vk);
        free(data);}
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);ssa_pc_renderer_free(&renderer);free(rom);
    printf("PASS native command rounds: %u observer cases, %u decoded/direct tick comparisons, %u pause/rejection guards, %u renderer draws; in-memory messages, no live network binding or production checksum\n",command_views,command_steps,command_guards,command_draws);return 0;
}
