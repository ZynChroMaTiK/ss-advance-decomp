/* Shared deterministic level repair, independent of local achievement state. */
#include "slave_ledge_route.h"
static unsigned rescue_u16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static int rescue_enabled(const SsaNativeGame *g){
    return g->loaded && g->level==3 && !g->arena_mode && !g->room_preview &&
        !g->custom.enabled && (!g->coop_entry || (g->coop_original && g->coop_original_rescue));
}
void ssa_native_ledge_capture(const SsaNativeGame *g,SsaLedgeBefore *out){
    out->enabled=rescue_enabled(g);out->tick=g->frame_game.counter;
    if(!out->enabled)return;
    for(unsigned i=0;i<g->player_count;++i){const SsaPlayerSpawn *p=&g->players[i];
        out->players[i]=(SsaLedgePosition){p->entity.body.x,p->entity.body.y,p->entity.sector,
            p->inventory.health>0 && p->active && p->entity.owner==&g->world};
    }
}
static int rescue_door(unsigned sector){return sector==86 || sector==4 || sector==8 || sector==20 || sector==25;}
static int rescue_arrival(const SsaNativeGame *g){return !g->coop_entry || g->coop_original_rescue>=3;}
static unsigned rescue_closed(const SsaNativeGame *g){unsigned count=0;
    for(unsigned i=0;i<g->level_runtime.movers.count;++i){const uint8_t *r=g->level_runtime.movers.records[i];
        count+=rescue_door(rescue_u16(r)) && !(rescue_u16(r+14)&1);}
    return count;
}
static int rescue_close(SsaNativeGame *g,const SsaSectorMoverOps *sound){
    /* COR14 retains the previous encounter; new hosts bind the fight door. */
    if(g->coop_entry && g->coop_original_rescue<2)return 0;
    SsaSectorMovers *m=&g->level_runtime.movers;unsigned found=0;
    for(unsigned i=0;i<m->count;++i){const uint8_t *r=m->records[i];
        unsigned sector=rescue_u16(r);
        if(sector!=86 && !(rescue_arrival(g) && sector==89))continue;
        /* Do not restart an already closing door or duplicate its hazard. */
        if((rescue_u16(r+14)&1) && !ssa_sector_movers_command(m,i,SSA_SECTOR_MOVER_CLOSE,sound))return -1;
        if(!ssa_sector_movers_command(m,i,SSA_SECTOR_MOVER_LOCK,NULL))return -1;
        ++found;
    }
    return found==(rescue_arrival(g)?2u:1u)?0:-1;
}
static int rescue_open(SsaNativeGame *g,const SsaSectorMoverOps *sound){
    SsaSectorMovers *m=&g->level_runtime.movers;
    for(unsigned i=0;i<m->count;++i){const uint8_t *r=m->records[i];
        if(!rescue_door(rescue_u16(r)) || (rescue_u16(r+14)&1))continue;
        if(!ssa_sector_movers_command(m,i,SSA_SECTOR_MOVER_UNLOCK,NULL) ||
           !ssa_sector_movers_command(m,i,SSA_SECTOR_MOVER_OPEN,sound))return -1;
    }
    return 0;
}
static int rescue_clear(SsaNativeGame *g,int x,int y){
    int32_t fx=x*65536,fy=y*65536;
    if(ssa_map_sector(&g->map,fx,fy)!=47)return 0;
    SsaBody body={0};body.x=fx;body.y=fy;body.height=138*65536;
    const uint8_t *s=g->map.data+g->map.sectors+47*20;
    body.floor=(int16_t)rescue_u16(s);body.ceiling=(int16_t)rescue_u16(s+2);body.z=body.floor*65536;
    int clear=ssa_map_try_move(&g->world.collision,&body,90*65536,fx,fy);
    if(clear!=1)return clear;
    /* Inspect stable world lists without invoking pickup/contact callbacks. */
    for(unsigned sector=0;sector<g->map.sector_count;++sector)
    for(const SsaEntity *e=g->world.sectors[sector];e;e=e->sector_next){
        if(e->body.flags&0x20)continue;
        int64_t dx=(int64_t)e->body.x-fx,dy=(int64_t)e->body.y-fy;
        int64_t radius=90*65536+(int64_t)(e->radius>0?e->radius:32*65536);
        if(dx> -radius && dx<radius && dy> -radius && dy<radius)return 0;
    }
    return 1;
}
int ssa_native_ledge_step(SsaNativeGame *g,const SsaLedgeBefore *before,const SsaSectorMoverOps *sound,const SsaScriptSpawnOps *effects){
    if(!before->enabled || !rescue_enabled(g) || g->frame_game.counter==before->tick)return 0;
    for(unsigned i=0;i<g->player_count;++i){const SsaLedgePosition *p=&before->players[i];
        const SsaPlayerSpawn *now=&g->players[i];const SsaEntity *e=&now->entity;
        unsigned route=(g->slave_rescue_routes>>i)&1;
        int64_t dx=(int64_t)e->body.x-p->x,dy=(int64_t)e->body.y-p->y;
        if(g->frame_game.counter-before->tick!=1 || !p->alive || now->inventory.health<=0 ||
           e->owner!=&g->world || p->sector<0 || e->sector<0 ||
           dx>64*65536 || dx< -64*65536 || dy>64*65536 || dy< -64*65536)route=0;
        else if(ssa_slave_ledge_route(&route,p->sector,e->sector) && !g->slave_rescue_actor && rescue_closed(g))
            g->slave_rescue_pending=1;
        g->slave_rescue_routes=(g->slave_rescue_routes&~(1u<<i))|(route<<i);
    }
    if(g->slave_rescue_actor){unsigned slot=g->slave_rescue_actor-1;
        if(slot>=SSA_ENTITY_POOL_CAPACITY)return -1;
        const SsaScriptActor *a=&g->spawn.actors[slot];
        if(a->owned && a->entity.type==0xd6 && a->script.trigger==0x1fe){
            if(!a->group_released && (!a->activation.state || a->activation.health>0))return 0;
            if(rescue_open(g,sound)<0)return -1;
            g->slave_rescue_actor=0;g->slave_rescue_pending=0;return 0;
        }
        /* Unexpected removal is not a kill. Retry instead of opening doors
         * for an unrelated actor that may now occupy the same pool slot. */
        g->slave_rescue_actor=0;g->slave_rescue_pending=1;
    }
    if(!g->slave_rescue_pending)return 0;
    if(!rescue_closed(g)){g->slave_rescue_pending=0;return 0;}
    const SsaSpawnDefinition *definition=NULL;
    for(unsigned i=0;i<64;++i)if(g->definitions.thing[i].type==0xd6 && !g->definitions.thing[i].variant){definition=&g->definitions.thing[i];break;}
    if(!definition)return -1;
    /* Same trapped side of door86; alternatives avoid spawning inside a peer. */
    static const int points[][2]={{768,256},{768,64},{768,448},{960,256},{960,64},{960,448}};
    for(unsigned i=0;i<sizeof points/sizeof *points;++i){
        int clear=rescue_clear(g,points[i][0],points[i][1]);if(clear<0)return -1;if(!clear)continue;
        unsigned slot;int result=ssa_script_spawn_enemy(&g->spawn,definition,points[i][0]*65536,points[i][1]*65536,64,0x1fe,&slot);
        if(result<0)return -1;if(!result)return 0; /* Retry normally when capacity becomes available. */
        g->slave_rescue_actor=slot+1;g->slave_rescue_pending=0;
        if(g->coop_original && g->coop_original_actor_generation[slot]!=UINT32_MAX)++g->coop_original_actor_generation[slot];
        if(rescue_close(g,sound)<0)return -1;
        if(rescue_arrival(g)){
            const SsaEntity *e=&g->spawn.actors[slot].entity;
            /* Match the script VM's enemy-spawn particle at the admitted floor.
             * Co-op supplies its normal detached presentation callback. */
            if(!effects || !effects->particle || effects->particle(effects->context,&g->spawn,5,
                e->body.x,e->body.y,e->body.z)<0)return -1;
        }
        return 0;
    }
    return 0;
}
