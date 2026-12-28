#include "ssa/coop_checked.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
#define CHECK(x) do { if(!(x)){fprintf(stderr,"Playtest line %d: %s\n",__LINE__,#x);exit(1);} }while(0)
static uint8_t *readfile(const char *path,size_t *length){
    FILE *f=fopen(path,"rb");CHECK(f && !fseek(f,0,SEEK_END));
    long n=ftell(f);CHECK(n>0 && n<64*1024*1024 && !fseek(f,0,SEEK_SET));
    uint8_t *v=malloc(n);CHECK(v && fread(v,1,n,f)==(size_t)n);fclose(f);*length=n;return v;
}
static const int route[3][12][2]={
    {{2,2},{4,2},{9,2},{13,2},{-1,0}},
    {{2,2},{4,2},{4,6},{7,6},{7,4},{9,4},{9,2},{11,2},{-1,0}},
    {{2,3},{4,3},{8,3},{14,3},{-1,0}}
};
/* Replay the observed commands through independent checked owners. Every
 * spectator still submits its own neutral command and votes at every exit.
 * Accelerated monotonic clock, real loopback datagrams, one process. */
static SsaCoopMoveCommand trace[3][2400];
static unsigned length[3];
static SsaCoopDigest boundary[3];
static void loopback(SsaCoopConnectionConfig config,unsigned players){
    SsaCoopChecked *peer[16]={0};
    unsigned votes[16]={0},complete=0;
    SsaCoopMoveCommand idle={0};
    idle.controls_enabled=1;
    for(unsigned i=0;i<players;i++){
        config.observer=i;
        CHECK(ssa_coop_checked_open(&peer[i],&config,i?"127.0.0.1":NULL,
                                     i?ssa_coop_checked_port(peer[0]):0,0,NULL)==1);
    }
    for(uint64_t now=1;now<=180000 && complete<players;now++){
        complete=0;
        for(unsigned i=0;i<players;i++){
            SsaCoopChecked *p=peer[i];
            SsaCoopCheckedInfo info;
            CHECK(ssa_coop_checked_poll(p,now)>=0);
            CHECK(ssa_coop_checked_info(p,&info)==1);
            unsigned m=info.current.map,t=info.current.tick,gen=info.current.generation;
            CHECK(m<3 && t<=length[m] && !info.failure);
            switch(info.state){
            case SSA_CHECKED_ADMITTING:
            case SSA_CHECKED_VERIFYING:
                break;
            case SSA_CHECKED_INPUT:
                CHECK(t<length[m]);
                if(!info.submitted)
                    CHECK(ssa_coop_checked_submit(p,gen,t,i?&idle:&trace[m][t],now)==1);
                CHECK(ssa_coop_checked_step(p,gen,t,now)>=0);
                break;
            case SSA_CHECKED_EXIT:
                if(!info.voted){
                    CHECK(t==length[m] && votes[i]==m && info.attempt==1);
                    CHECK(!memcmp(info.local.value,boundary[m].value,32));
                    CHECK(ssa_coop_checked_transition(p,gen,t,info.attempt,1,now,NULL)==1);
                    ++votes[i];
                }
                break;
            case SSA_CHECKED_COMPLETE:
                CHECK(votes[i]==3 && m==2);
                ++complete;
                break;
            default:
                fprintf(stderr,"slot %u state %u map %u tick %u\n",i,info.state,m,t);
                exit(1);
            }
        }
    }
    CHECK(complete==players);
    for(unsigned i=0;i<players;i++)CHECK(ssa_coop_checked_close(&peer[i])==1);
    printf("UDP %u %u %u\n",players,length[0]+length[1]+length[2],3*players);
}
int main(int argc,char **argv){
    CHECK(argc==3 || (argc==4 && !strcmp(argv[3],"solo")));
    size_t rn,n;
    uint8_t *rom=readfile(argv[1],&rn),*data=readfile(argv[2],&n);
    SsaCoopSession *s=NULL;
    SsaCampaignPreview *campaign=NULL;
    SsaNativeGame *single=NULL;
    if(argc==4){
        campaign=calloc(1,sizeof *campaign);single=calloc(1,sizeof *single);
        CHECK(campaign && single && ssa_campaign_preview_load(campaign,data,n)==1);
        CHECK(ssa_campaign_preview_begin(campaign,single,rom,rn)==1);
    }else{
        CHECK(ssa_coop_session_open(&s,data,n,0,0,rom,rn,NULL)==1);
        CHECK(ssa_coop_session_lifecycle_start(s,1,0)==1);
    }
    unsigned players=single?1:ssa_coop_session_game(s)->player_count;
    CHECK(players>=1 && players<=16);
    for(unsigned m=0;m<3;++m){
        const SsaNativeGame *g=single?single:ssa_coop_session_game(s);
        if(single){
            ssa_pc_input_runtime_focus(&single->input_runtime,1);
            ssa_pc_input_runtime_enable(&single->input_runtime,1);
            CHECK(ssa_pc_input_sensitivity(&single->input,1)==1);
        }
        SsaCoopMoveCommand commands[16]={0};
        for(unsigned i=0;i<g->player_count;++i)commands[i].controls_enabled=1;
        unsigned t=0,way=0,attacking=0;
        while(!(single?ssa_campaign_preview_at_exit(campaign,g):ssa_coop_session_at_exit(s)) && t<2400){
            SsaCoopMoveCommand *cmd=&commands[0];
            const SsaPlayerSpawn *p=&g->players[0];
            int x=p->motion.x/65536,y=p->motion.y/65536;
            int dx=route[m][way][0]*512+256-x,dy=route[m][way][1]*512+256-y;
            int heading=0;
            unsigned fire=0;
            cmd->keys=0x40;
            if(!g->custom.switches_on){
                if(t%8==7)cmd->keys=0x10000;
            }else{
                heading=(int)round(atan2(dx,dy)*65536/6.283185307179586);
                if(abs(dx)<40 && abs(dy)<40){
                    if(route[m][way+1][0]>=0)++way;
                    else cmd->keys=0;
                }
            }
            /* Turn and fire at close threats, then resume the marked route. */
            if(way){
                int best=900*900;
                for(unsigned j=0;j<g->custom.count;++j){
                    const SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+j];
                    if(g->custom.actors[j].type>16 || !a->owned || a->activation.health<=0)continue;
                    int u=a->entity.body.x/65536-x,v=a->entity.body.y/65536-y;
                    if(u*u+v*v>=best)continue;
                    best=u*u+v*v;
                    heading=(int)round(atan2(u,v)*65536/6.283185307179586);
                    if(best<420*420)cmd->keys=0;
                    if(t%160==0)printf("enemy%u hp%d offset%d,%d ammo%d,%d\n",g->custom.actors[j].type,
                            a->activation.health,u,v,p->inventory.ammo[2],p->inventory.ammo[4]);
                }
                fire=best<900*900 && t%100<94;
            }
            cmd->weapon=t==1?5:0;
            cmd->fire_pressed=fire && !attacking;cmd->fire_held=fire;attacking=fire;
            cmd->yaw_delta=(int16_t)(heading-p->motion.movement.heading);
            if(single){
                SsaPcInputRuntime *input=&single->input_runtime;
                CHECK(ssa_pc_input_runtime_key(input,'W',cmd->keys==0x40,0)==1);
                CHECK(ssa_pc_input_runtime_key(input,'E',cmd->keys==0x10000,0)==1);
                CHECK(ssa_pc_input_runtime_relative(input,cmd->yaw_delta,0)==1);
                CHECK(ssa_pc_input_runtime_button(input,1,fire)==1);
                if(cmd->weapon)CHECK(ssa_native_game_select_weapon(single,cmd->weapon)==1);
                CHECK(ssa_native_game_tick(single)==1);
                if(!(t%40))CHECK(ssa_native_game_draw(single)==1);
            }else{
                trace[m][t]=*cmd;
                CHECK(ssa_coop_session_step(s,2+m,t,commands,players)==1);
            }
            if(t%160==0 || !p->inventory.health)
                printf("map%u tick%u pos%d,%d hp%d switches%u events%u way%u\n",m,t,x,y,p->inventory.health,
                       (unsigned)g->custom.switches_on,(unsigned)g->custom.events_fired,way);
            CHECK(p->inventory.health>0);
            ++t;
        }
        CHECK(g->custom.switches_on && (g->custom.events_fired&3)==3);
        if(m==2)CHECK(g->custom.ankh_collected && g->custom.boss_actor && g->custom.defeated[g->custom.boss_actor-1]);
        printf("EXIT %u %u %u\n",g->player_count,m,t);
        if(single){
            SsaNativeGame *next=m==2?NULL:calloc(1,sizeof *next);
            CHECK(ssa_campaign_preview_advance(campaign,g,next)==(m==2?2:1));
            ssa_native_game_free(single);free(single);single=next;
        }else{
            length[m]=t;
            CHECK(ssa_coop_session_digest(s,2+m,t,&boundary[m])==1);
            CHECK(ssa_coop_session_advance(s,2+m,t,NULL)==(m==2?2:1));
        }
    }
    if(s){
        SsaCoopConnectionConfig config={data,n,rom,rn,0,0,0};
        CHECK(ssa_coop_session_close(&s)==1);
        loopback(config,players);
    }
    if(campaign){CHECK(campaign->complete);ssa_campaign_preview_free(campaign);free(campaign);}
    free(rom);free(data);return 0;
}
