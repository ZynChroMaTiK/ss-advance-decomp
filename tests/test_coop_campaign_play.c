/* Consecutive original co-op play through the real session owner. The driver
 * supplies movement/fire/Use/weapon/respawn requests only. No grants, actor
 * relocation, script enqueue, hazard changes or completion injection. */
#include "ssa/coop_session.h"
#include "ssa/coop_digest.h"
#include "ssa/difficulty_progress.h"
#include "ssa/multiplayer_config.h"
#include "../src/coop_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>
#include "coop_campaign_navigation.inc"
#include "coop_campaign_input.inc"

static int bot_open(CampaignBot *b,SsaNativeGame *g){
    memset(b,0,sizeof *b);b->last_x=b->last_y=INT_MAX;b->progress_score=g->score;
    route_avoid_hazards=g->level>=10;
    route_allow_jump=g->level>=9;
    route_clearance=0;route_step=g->level>=9?32:64;
    b->exit_x=g->players[0].entity.body.x/65536;b->exit_y=g->players[0].entity.body.y/65536;
    for(unsigned j=0;j<100;++j)if(g->spawn.actors[j].owned && g->spawn.actors[j].entity.type==0xe1 && g->spawn.actors[j].animation==0x3f){
        b->exit_x=g->spawn.actors[j].entity.body.x/65536;b->exit_y=g->spawn.actors[j].entity.body.y/65536;break;
    }
    ox=g->world.origin_x/65536;oy=g->world.origin_y/65536;
    width=g->world.width*(128/route_step);height=g->world.height*(128/route_step);
    prev=malloc(width*height*sizeof *prev);queue=malloc(width*height*sizeof *queue);
    planner=g->map;planner.data=malloc(g->map.size);
    if(!prev || !queue || !planner.data)return 0;
    memcpy(planner.data,g->map.data,g->map.size);
    return ssa_map_collision_init(&collision,&planner)==1 &&
        ssa_map_collision_init(&b->combat_route,&g->map)==1 &&
        ssa_weapon_aim_init(&sight,&g->world,&g->math)==1;
}
static void bot_close(CampaignBot *b){
    route_script_guard=NULL;
    ssa_weapon_aim_free(&sight);ssa_map_collision_free(&b->combat_route);
    ssa_map_collision_free(&collision);route_graph_free();
    free(planner.data);planner.data=NULL;free(prev);prev=NULL;free(queue);queue=NULL;
}
/* Later original arenas can seal their entrance when one player takes a
 * scripted pickup. Keep the input-driven team together before entering;
 * do not change triggers, doors, or the production session's movement. */
static void team_input(SsaNativeGame *g,CampaignBot *bots,SsaCoopMoveCommand *commands){
    if(g->level<7 || g->player_count<2)return;
    unsigned leader=0,waiting=0;
    while(leader<g->player_count && g->players[leader].inventory.health<=0)++leader;
    if(leader==g->player_count)return;
    SsaPlayerSpawn *lead=&g->players[leader];
    for(unsigned slot=0;slot<g->player_count;++slot){
        SsaPlayerSpawn *p=&g->players[slot];
        if(slot==leader)continue;
        if(p->inventory.health<=0){waiting=1;continue;}
        int dx=(lead->entity.body.x-p->entity.body.x)/65536,dy=(lead->entity.body.y-p->entity.body.y)/65536;
        int distance=absn(dx)+absn(dy);
        waiting|=distance>320+(int)(g->player_count-2)*32;
        if(distance<=160 || bots[slot].escape_ticks)continue;
        SsaCoopMoveCommand *c=&commands[slot];int x,y;
        bot_slot=slot;
        if(route(g,lead->entity.body.x/65536,lead->entity.body.y/65536,&x,&y)>0){
            corner_waypoint(g,&x,&y);
            uint16_t travel=travel_heading(g,x,y);
            c->yaw_delta=(int16_t)(travel-p->motion.movement.heading);
            c->keys=(c->keys&~0x3c0u)|0x40;
            c->fire_held=c->fire_pressed=0;
            c->jump_down=(unsigned)navigation_jump(g,&bots[slot].combat_route,travel,1,0,0,0);
            c->pitch_delta=bot_runtime(g)->pitch;
        }
    }
    if(waiting && !bots[leader].combat_target){
        commands[leader].keys&=~0x3c0u;commands[leader].jump_down=0;
    }
    bot_slot=0;
}
static void yield_input(SsaNativeGame *g,CampaignBot *bot,unsigned slot,SsaCoopMoveCommand *cmd,const SsaCoopMoveCommand *earlier){
    SsaPlayerSpawn *p=&g->players[slot];
    for(unsigned peer=0;peer<slot;++peer){SsaPlayerSpawn *q=&g->players[peer];
        int dx=(p->entity.body.x-q->entity.body.x)/65536,dy=(p->entity.body.y-q->entity.body.y)/65536;
        if(q->inventory.health<=0 || dx*dx+dy*dy>160*160 || !(earlier[peer].keys&0x3c0))continue;
        int forward=!!(earlier[peer].keys&0x40)-!!(earlier[peer].keys&0x80);
        int side=!!(earlier[peer].keys&0x200)-!!(earlier[peer].keys&0x100);int32_t sine,cosine;
        uint16_t heading=(uint16_t)(q->motion.movement.heading+earlier[peer].yaw_delta);
        ssa_sincos(&g->math,heading,&sine,&cosine);
        if((int64_t)dx*(forward*sine+side*cosine)+(int64_t)dy*(forward*cosine-side*sine)<=0)continue;
        int64_t best=INT64_MIN;uint16_t chosen=0;unsigned found=0;
        for(unsigned n=0;n<8;++n){uint16_t angle=(uint16_t)(heading+n*8192);int32_t sn,cs;
            ssa_sincos(&g->math,angle,&sn,&cs);
            int32_t x=p->entity.body.x+96*sn,y=p->entity.body.y+96*cs;
            if(!walk_edge_in(&bot->combat_route,p->entity.body,p->entity.radius,x,y))continue;
            int64_t score=(int64_t)dx*sn+(int64_t)dy*cs;
            if(score>best){best=score;chosen=angle;found=1;}
        }
        if(found){cmd->yaw_delta=(int16_t)(chosen-p->motion.movement.heading);cmd->keys=0x40;
            cmd->fire_held=cmd->fire_pressed=0;return;}
    }
}
static void diagnose(SsaNativeGame *g,CampaignBot *b){
    SsaLevelScript *script=&g->level_runtime.script;
    for(unsigned i=0;i<script->count;++i){
        if(script->pc[i]<0x08000000u || script->pc[i]-0x08000000u>g->rom_size ||
           g->rom_size-(script->pc[i]-0x08000000u)<20){fprintf(stderr,"SCRIPT %u invalid pc%x\n",i,script->pc[i]);continue;}
        const uint8_t *p=g->rom+script->pc[i]-0x08000000u;
        fprintf(stderr,"SCRIPT %u pc%x opcode%u arg%u state %u %u %u %u %u\n",i,script->pc[i],(unsigned)p[0],(unsigned)p[8],
            script->state[i][0],script->state[i][1],script->state[i][2],script->state[i][3],script->state[i][4]);
    }
    for(unsigned i=0;i<256;++i)if(script->alive[i])fprintf(stderr,"GROUP %u alive%u\n",i+1,script->alive[i]);
    for(unsigned i=0;i<100;++i){SsaScriptActor *a=&g->spawn.actors[i];
        if(a->owned && a->entity.type==0xe1)fprintf(stderr,"PICKUP %u xy%d,%d animation%x trigger%x released%u\n",i,
            a->entity.body.x/65536,a->entity.body.y/65536,a->animation,a->script.trigger,a->group_released);
    }
    fprintf(stderr,"PLAN waypoint%d,%d mode%d exit%d,%d\n",b->wx,b->wy,b->mode,b->exit_x,b->exit_y);
    fprintf(stderr,"VALID original%d actors%d projectiles%d pickups%d weapons%d prion%d\n",ssa_coop_original_valid(g),ssa_coop_original_actors_valid(g),ssa_coop_projectiles_valid(g,1),ssa_coop_pickups_valid(g,1),ssa_coop_weapons_valid(g,1,g->coop_weapon_attacks),ssa_coop_prion_policy_valid(g));
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerSpawn *p=&g->players[i];
        fprintf(stderr,"PLAYER %u xy%d,%d hp%d weapons%x ammo",i,p->entity.body.x/65536,p->entity.body.y/65536,p->inventory.health,p->inventory.weapons);
        for(unsigned j=0;j<10;++j)fprintf(stderr," %d",p->inventory.ammo[j]);fprintf(stderr,"\n");}
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerSpawn *p=&g->players[i];SsaPlayerGameplay *gp=i==g->local_player?&g->gameplay:&g->remote_gameplay[i];
        fprintf(stderr,"BIND %u life%d motionxy%d,%d bodyxy%d,%d flags%x/%x weaponflags%x/%x death%u pitch%d\n",i,ssa_coop_lifecycle_valid(g,i),p->motion.x,p->motion.y,p->entity.body.x,p->entity.body.y,p->motion.movement.flags,p->entity.body.flags,gp->weapon.flags,p->motion.movement.weapon_flags,gp->lifecycle.death_ticks,gp->runtime->pitch);}
    for(unsigned i=0;i<100;++i){SsaScriptActor *a=&g->spawn.actors[i];
        if(a->owned && a->entity.type>=0xcd && a->entity.type<=0xd8 && a->activation.health>0){int x=0,y=0;
            int reached=route(g,a->entity.body.x/65536,a->entity.body.y/65536,&x,&y);
            fprintf(stderr,"ENEMY %u type%x xy%d,%d z%d sector%d hp%d flags%x state%u route%d gap%d nearest%d,%d next%d,%d\n",i,a->entity.type,a->entity.body.x/65536,a->entity.body.y/65536,a->entity.body.z/65536,a->entity.sector,a->activation.health,a->entity.body.flags,a->activation.state,reached,route_goal_gap,route_nearest_x,route_nearest_y,x,y);}}
    for(unsigned i=0;i<8;++i){SsaBody body=g->players[0].entity.body;int32_t sn,cs;ssa_sincos(&g->math,(uint16_t)(i*8192),&sn,&cs);
        int moved=ssa_map_try_move(&b->combat_route,&body,g->players[0].entity.radius,body.x+8*sn,body.y+8*cs);
        fprintf(stderr,"WALK %u result%d line%d floor%d ceiling%d oldfloor%d z%d\n",i,moved,b->combat_route.blocking_line,b->combat_route.floor,b->combat_route.ceiling,g->players[0].entity.body.floor,g->players[0].entity.body.z/65536);
    }
    for(unsigned i=0;i<g->level_runtime.movers.count;++i){const uint8_t *m=g->level_runtime.movers.records[i];unsigned sector=(uint16_t)s16(m);const uint8_t *s=g->map.data+g->map.sectors+20*sector;
        fprintf(stderr,"MOVER %u sector%u floor%d ceiling%d flags%x\n",i,sector,s16(s),s16(s+2),(uint16_t)s16(m+14));}
}
static int same(SsaCoopSession **s,unsigned copies){
    SsaCoopDigest first;
    for(unsigned k=0;k<copies;++k){SsaCoopSessionInfo info;SsaCoopDigest value;
        if(ssa_coop_session_info(s[k],&info)!=1 || ssa_coop_session_digest(s[k],info.generation,info.tick,&value)!=1)return 0;
        if(k && memcmp(&first,&value,sizeof value))return 0;
        first=value;
    }
    return 1;
}
int main(int argc,char **argv){
    unsigned players=argc>1?(unsigned)atoi(argv[1]):2,last=argc>2?(unsigned)atoi(argv[2]):11;
    unsigned start=argc>3?(unsigned)atoi(argv[3]):0,ff=argc>4?(unsigned)atoi(argv[4]):0;
    unsigned alternate=argc>5,difficulty=alternate?(unsigned)atoi(argv[5]):1;
    if(argc>6 || !players || players>16 || start>last || last>11 || ff>1 || difficulty>=6)return 2;
    SsaSeriousProgress progress={0};
    FILE *file=fopen("orig/SSA.gba","rb");uint8_t *rom=malloc(0x800000),*package=NULL;size_t size=0;
    SsaCoopSession *sessions[2]={0};unsigned copies=players>1?2:1;int result=1;
    CampaignBot bots[16]={0};unsigned bot_ready=0;
    if(!file || !rom || fread(rom,1,0x800000,file)!=0x800000)goto done;
    fclose(file);file=NULL;
    if(ssa_coop_preview_original(rom,0x800000,players,&package,&size,NULL)!=1)goto done;
    SsaCoopPreview preview={0};uint8_t identity[32],*launch=NULL;size_t length=0;
    if(ssa_coop_preview_load(&preview,package,size)!=1)goto done;
    int admitted=alternate?ssa_coop_preview_launch_settings(&preview,start,7|SSA_COOP_ALTERNATE_BALANCE,difficulty,identity,&launch,&length):
        ssa_coop_preview_launch_rules(&preview,start,7,identity,&launch,&length);
    ssa_coop_preview_free(&preview);if(admitted!=1)goto done;
    free(package);package=launch;size=length;
    for(unsigned k=0;k<copies;++k){SsaCoopSessionInfo info;
        if(ssa_coop_session_open(&sessions[k],package,size,start,k?players-1:0,rom,0x800000,NULL)!=1)goto done;
        if(ssa_coop_session_info(sessions[k],&info)!=1 || ssa_coop_session_lifecycle_start(sessions[k],info.generation,0)!=1)goto done;
        if(ssa_coop_session_info(sessions[k],&info)!=1 || ssa_coop_session_friendly_fire_set(sessions[k],info.generation,0,ff)!=1)goto done;
    }
    for(unsigned level=start;level<=last;++level){
        unsigned attempt=0;
retry_level:;
        SsaNativeGame *g=ssa_coop_session_game(sessions[0]);SsaPcInput input[16]={{0}};
        unsigned ticks=0,respawns=0,fatal=0;uint16_t entry_weapons[16];
        for(unsigned slot=0;slot<players;++slot)entry_weapons[slot]=g->players[slot].inventory.weapons;
        bot_slot=0;bot_ready=1;if(!bot_open(&bots[0],g))goto done;
        for(unsigned slot=0;slot<players;++slot){
            if(slot){bots[slot]=bots[0];memset(&bots[slot].combat_route,0,sizeof bots[slot].combat_route);
                ++bot_ready;if(ssa_map_collision_init(&bots[slot].combat_route,&g->map)!=1)goto done;}
            if(ssa_pc_input_init(&input[slot],1)!=1)goto done;
            ssa_pc_input_focus(&input[slot],1);ssa_pc_input_enable(&input[slot],1);
        }
        fprintf(stderr,"BEGIN map%u players%u FF%u score%u weapons%x\n",level,players,ff,g->score,entry_weapons[0]);
        for(;ticks<30000 && !ssa_coop_session_at_exit(sessions[0]);++ticks){
            SsaCoopMoveCommand commands[16]={0};
            for(bot_slot=0;bot_slot<players;++bot_slot)if(g->players[bot_slot].inventory.health>0 &&
                campaign_input(&bots[bot_slot],g,&input[bot_slot],ticks+attempt*97,&commands[bot_slot])!=1)goto done;
            bot_slot=0;
            team_input(g,bots,commands);
            for(unsigned slot=1;slot<players;++slot)if(g->players[slot].inventory.health>0)yield_input(g,&bots[slot],slot,&commands[slot],commands);
            if((level==7 || level==11) && ticks%120==0)for(unsigned slot=0;slot<players;++slot){
                SsaPlayerSpawn *p=&g->players[slot];SsaPlayerGameplay *gp=slot==g->local_player?&g->gameplay:&g->remote_gameplay[slot];
                CampaignBot *b=&bots[slot];SsaCoopMoveCommand *c=&commands[slot];
                fprintf(stderr,"BOT map%u tick%u slot%u xy%d,%d z%d sector%d hp%d target%x mode%d waypoint%d,%d requested%u flags%x fire%u/%u pitch%d ammo%u shots%u keys%x\n",level,ticks,slot,
                    p->entity.body.x/65536,p->entity.body.y/65536,p->entity.body.z/65536,p->entity.sector,p->inventory.health,
                    b->combat_target?b->combat_target->type:0,b->mode,b->wx,b->wy,gp->weapon.requested,gp->weapon.flags,
                    c->fire_held,c->fire_pressed,c->pitch_delta,p->inventory.ammo[4],g->weapon_game.shots[4],c->keys);
            }
            int step_reference=0;
            for(unsigned k=0;k<copies;++k){SsaCoopSessionInfo info;
                if(ssa_coop_session_info(sessions[k],&info)!=1)goto done;
                int stepped=ssa_coop_session_step(sessions[k],info.generation,info.tick,commands,players);
                if(k && stepped!=step_reference){fprintf(stderr,"STEP disagreement map%u tick%u\n",level,ticks);goto done;}step_reference=stepped;
                if(stepped==SSA_COOP_TRAVERSE_FATAL){fatal=1;continue;}
                if(stepped!=1 || fatal){fprintf(stderr,"STEP map%u tick%u observer%u result%d stage%x line%u slot%u\n",level,ticks,k,stepped,g->error_stage,g->error_line,g->error_slot);diagnose(g,&bots[0]);
                    for(unsigned j=0;j<players;++j){SsaCoopMoveCommand *c=&commands[j];fprintf(stderr,"CMD %u keys%x yaw%d pitch%d free%u weapon%u fire%u/%u enabled%u jump%u\n",j,c->keys,c->yaw_delta,c->pitch_delta,c->free_aim,c->weapon,c->fire_held,c->fire_pressed,c->controls_enabled,c->jump_down);}goto done;}
            }
            if(fatal)break;
            /* Ordinary explicit R requests after death; session enforces its
             * 301-tick wait and safe destination clearance. */
            if(ticks%30==0)for(unsigned slot=0;slot<players;++slot)if(g->players[slot].inventory.health<=0){
                int reference=-2;
                for(unsigned k=0;k<copies;++k){SsaCoopSessionInfo info;ssa_coop_session_info(sessions[k],&info);
                    int r=ssa_coop_session_respawn(sessions[k],info.generation,info.tick,slot);
                    if(r<0 || (k && r!=reference))goto done;reference=r;
                }
                respawns+=reference==1;
            }
            if(ticks%60==0 && !same(sessions,copies)){fprintf(stderr,"DIVERGED map%u tick%u\n",level,ticks);goto done;}
            if(ticks%600==0)fprintf(stderr,"map%u tick%u xy%d,%d hp%d score%u scripts%u exit%u respawns%u\n",level,ticks,g->players[0].entity.body.x/65536,g->players[0].entity.body.y/65536,g->players[0].inventory.health,g->score,g->level_runtime.script.count,g->coop_original_exit,respawns);
        }
        int exited=ssa_coop_session_at_exit(sessions[0]);
        printf("{\"result\":\"%s\",\"level\":%u,\"attempt\":%u,\"players\":%u,\"friendly_fire\":%u,\"ticks\":%u,\"score\":%u,\"respawns\":%u,\"input_only\":true,\"health\":[",exited?"pass":fatal?"wipe":"fail",level,attempt,players,ff,g->frame_game.counter,g->score,respawns);
        for(unsigned slot=0;slot<players;++slot)printf("%s%d",slot?",":"",g->players[slot].inventory.health);
        printf("],\"alternate\":%u,\"difficulty\":%u}\n",alternate,difficulty);fflush(stdout);
        if(fatal && attempt<3){
            diagnose(g,&bots[0]);for(unsigned slot=1;slot<bot_ready;++slot)ssa_map_collision_free(&bots[slot].combat_route);bot_close(&bots[0]);bot_ready=0;
            for(unsigned k=0;k<copies;++k){SsaCoopSessionInfo info;
                if(ssa_coop_session_info(sessions[k],&info)!=1 || info.status!=SSA_COOP_SESSION_FATAL ||
                   ssa_coop_session_retry(sessions[k],info.generation,info.tick,NULL)!=1)goto done;
            }
            ++attempt;goto retry_level;
        }
        if(!exited || !same(sessions,copies)){diagnose(g,&bots[0]);goto done;}
        for(unsigned slot=1;slot<bot_ready;++slot)ssa_map_collision_free(&bots[slot].combat_route);bot_close(&bots[0]);bot_ready=0;
        for(unsigned k=0;k<copies;++k){SsaCoopSessionInfo info;
            if(ssa_coop_session_info(sessions[k],&info)!=1 || ssa_coop_session_at_exit(sessions[k])!=1)goto done;
            int advanced=ssa_coop_session_advance(sessions[k],info.generation,info.tick,NULL);
            if(advanced!=(level==11?2:1)){
                g=ssa_coop_session_game(sessions[k]);
                fprintf(stderr,"ADVANCE map%u observer%u result%d attacks%x passive%d active%d\n",level,k,advanced,
                    g->coop_weapon_attacks,ssa_coop_weapons_valid(g,1,0),ssa_coop_weapons_valid(g,1,g->coop_weapon_attacks));
                goto done;
            }
            if(ssa_coop_session_info(sessions[k],&info)!=1 || (level==11?info.status!=SSA_COOP_SESSION_COMPLETE:info.map!=level+1 || info.tick))goto done;
        }
        if(ssa_serious_complete(&progress,ssa_advance_progress_key,12,level,alternate?SSA_ENEMY_BALANCE_SE1:0,difficulty)<0)goto done;
    }
    if(start==0 && last==11){unsigned unlocked=ssa_serious_unlocked(&progress,ssa_advance_progress_key,12);
        if(unlocked!=(alternate && difficulty==SSA_DIFFICULTY_SERIOUS))goto done;
        printf("{\"campaign_complete\":true,\"difficulty\":%u,\"alternate\":%u,\"mental_unlocked\":%u}\n",difficulty,alternate,unlocked);}
    result=0;
done:
    if(bot_ready){for(unsigned slot=1;slot<bot_ready;++slot)ssa_map_collision_free(&bots[slot].combat_route);bot_close(&bots[0]);}
    for(unsigned k=0;k<2;++k)if(ssa_coop_session_close(&sessions[k])!=1)result=1;
    if(file)fclose(file);free(package);free(rom);return result;
}
