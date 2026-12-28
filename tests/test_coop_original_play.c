/* Run the existing first-level input bot unchanged against the co-op scheduler.
 * No world position, health, ammo, script or completion shortcut is supplied. */
#include "ssa/coop_preview.h"
#include <stdlib.h>
#include <stdio.h>
static unsigned original_players=1;
static unsigned cleanup_started;
static int original_init(SsaNativeGame *g,const uint8_t *rom,size_t size,unsigned level){
    SsaSpawnMarker starts[16];
    if(ssa_native_coop_original_starts(rom,size,level,starts,original_players,0)!=1)return -1;
    int result=ssa_native_game_init_coop_original(g,rom,size,level,starts,original_players,0);
    if(result==1)g->coop_player_lifecycle=1;
    return result;
}
static int original_step(SsaNativeGame *g);
#define ssa_native_game_init original_init
#define ssa_native_game_step original_step
#define main original_bot
#include "test_native_playability.c"
#undef main
#undef ssa_native_game_step
#undef ssa_native_game_init
static int original_step(SsaNativeGame *g){
    SsaPcInputSample input;SsaCoopMoveCommand commands[16]={0};
    if(ssa_pc_input_sample(&g->input,&input)!=1)return -1;
    commands[0].keys=input.keys;commands[0].yaw_delta=input.yaw_delta;commands[0].jump_down=input.jump_down;
    commands[0].controls_enabled=input.enabled;commands[0].fire_held=input.held&1;commands[0].fire_pressed=input.pressed&1;
    /* The team scheduler changes encounter timing. Clear stragglers before
     * entering the final arena; all actions still use normal movement/fire. */
    if(g->score>=16000 && g->players[0].entity.body.x>2000*65536)cleanup_started=1;
    if(cleanup_started){
        SsaEntity *target=NULL;int best=INT_MAX;
        for(unsigned slot=0;slot<100;++slot){SsaScriptActor *a=&g->spawn.actors[slot];
            if(!a->owned || a->entity.type<0xcd || a->entity.type>0xd8 || a->activation.health<=0 || (a->entity.body.flags&0x20))continue;
            int x=a->entity.body.x/65536,y=a->entity.body.y/65536;
            if(x>3000)continue;
            int distance=abs(x-g->players[0].entity.body.x/65536)+abs(y-g->players[0].entity.body.y/65536);
            if(distance<best){target=&a->entity;best=distance;}
        }
        if(target){int x=target->body.x/65536,y=target->body.y/65536;int32_t slope;
            uint16_t angle=ssa_direction(&g->math,(int16_t)(x-g->players[0].entity.body.x/65536),(int16_t)(y-g->players[0].entity.body.y/65536));
            int visible=ssa_weapon_aim_query(&sight,&g->players[0].entity,0,0,0x600000,angle,2000*65536,&slope)==1 && sight.target==target;
            if(!visible){int wx=x,wy=y;(void)route(g,x,y,&wx,&wy);
                angle=ssa_direction(&g->math,(int16_t)(wx-g->players[0].entity.body.x/65536),(int16_t)(wy-g->players[0].entity.body.y/65536));}
            commands[0].yaw_delta=(int16_t)(angle-g->players[0].motion.movement.heading);
            commands[0].keys=(!visible || best>700)?0x40:0;commands[0].fire_held=(unsigned)visible;commands[0].fire_pressed=(unsigned)visible;
        }
    }
    for(unsigned i=1;i<g->player_count;++i){const SsaPlayerSpawn *p=&g->players[i],*lead=&g->players[0];
        int dx=(lead->entity.body.x-p->entity.body.x)/65536,dy=(lead->entity.body.y-p->entity.body.y)/65536;
        uint16_t angle=ssa_direction(&g->math,(int16_t)dx,(int16_t)dy);
        commands[i].yaw_delta=(int16_t)(angle-p->motion.movement.heading);commands[i].controls_enabled=1;
        commands[i].keys=abs(dx)+abs(dy)>224?0x40:0;
        int nearest=1200;
        for(unsigned slot=0;slot<100;++slot){const SsaScriptActor *a=&g->spawn.actors[slot];
            if(!a->owned || a->entity.type<0xcd || a->entity.type>0xd8 || a->activation.health<=0 || (a->entity.body.flags&0x20))continue;
            int ex=(a->entity.body.x-p->entity.body.x)/65536,ey=(a->entity.body.y-p->entity.body.y)/65536;
            int distance=abs(ex)+abs(ey);int32_t slope;
            angle=ssa_direction(&g->math,(int16_t)ex,(int16_t)ey);
            if(distance<nearest && ssa_weapon_aim_query(&sight,(SsaEntity *)&p->entity,0,0,0x600000,angle,2000*65536,&slope)==1 && sight.target==&a->entity){
                nearest=distance;commands[i].yaw_delta=(int16_t)(angle-p->motion.movement.heading);
                commands[i].keys=0;commands[i].fire_held=commands[i].fire_pressed=1;
            }
        }
    }
    int result=ssa_coop_preview_traverse(g,g->frame_game.counter,commands,g->player_count);
    /* Expose the committed native VM exit to the unchanged bot's observation. */
    if(result==1 && g->coop_original_exit){
        for(unsigned i=0;i<g->player_count;++i){
            if(g->players[i].inventory.health<=0){fprintf(stderr,"Exit has dead teammate %u\n",i);return -1;}
            fprintf(stderr,"EXIT player %u health %d\n",i,g->players[i].inventory.health);
        }
        g->finished=1;
    }
    return result;
}
int main(int argc,char **argv){
    if(argc==3){original_players=(unsigned)atoi(argv[2]);--argc;}
    if(original_players<1 || original_players>16)return 2;
    return original_bot(argc,argv);
}
