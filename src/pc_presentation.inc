/* Detached presentation snapshots. Pool slots are stable even when active
 * list ordering changes. Artwork/animation and fixed-screen effects remain
 * current; only camera and live world-body positions are interpolated. */
typedef struct PresentationBody {
    const SsaEntity *identity;
    SsaEntity entity;
    uint64_t lifetime;
    unsigned projectile,age;
} PresentationBody;
typedef struct SsaPcPresentation {
    const SsaNativeGame *game;
    const void *map;
    uint64_t epoch;
    unsigned frame,level,observer,third_person,fov,valid,history,active;
    SsaRenderCamera previous,current,camera;
    int32_t previous_pitch,current_pitch,pitch;
    PresentationBody old_bodies[100],bodies[100];
    SsaEntity display[100];
    SsaActorSource sources[SSA_ACTOR_SOURCE_LIMIT];
    const SsaEntity *local;
} SsaPcPresentation;
static int32_t presentation_lerp(int32_t a,int32_t b,double alpha)
{return (int32_t)((double)a+((double)b-a)*alpha);}
static int presentation_near(int32_t a,int32_t b,int units)
{int64_t delta=(int64_t)a-b;return delta>=-(int64_t)units*65536 && delta<=(int64_t)units*65536;}
int ssa_pc_renderer_interpolate(SsaPcRenderer *r,const SsaNativeGame *g,double alpha,uint64_t epoch)
{
    if(!r || r->updating || !(alpha>=0 && alpha<=1))return -1;
    if(!g){if(r->presentation)r->presentation->valid=r->presentation->active=0;return 1;}
    unsigned count=g->spawn.pool.active_count,total=count+g->static_prop_count+g->corpse_count+g->coop_visuals.count;
    if(!g->loaded || g->game.updating || g->local_player>=SSA_MAX_PLAYERS || count>100 ||
       g->static_prop_count>SSA_ACTOR_STATIC_LIMIT || g->corpse_count>SSA_ACTOR_CORPSE_LIMIT ||
       g->coop_visuals.count>SSA_ACTOR_EFFECT_LIMIT || total>SSA_ACTOR_SOURCE_LIMIT)return -1;
    for(unsigned i=0;i<count;++i)if(g->spawn.pool.active_slots[i]>=100)return -1;
    if(!r->presentation){r->presentation=calloc(1,sizeof(*r->presentation));if(!r->presentation)return -1;}
    SsaPcPresentation *p=r->presentation;
    unsigned live=!(g->frame_game.flags&1) && !g->finished && g->players[g->local_player].inventory.health>0;
    unsigned reset=!p->valid || !live || p->game!=g || p->map!=g->map.data || p->level!=g->level ||
        p->observer!=g->local_player || p->third_person!=g->player.pose.third_person || p->fov!=g->fov_offset || p->epoch!=epoch;
    if(reset || p->frame!=g->frame_game.counter){
        p->history=!reset && p->frame!=UINT_MAX && g->frame_game.counter==p->frame+1;
        p->previous=p->current;p->previous_pitch=p->current_pitch;
        memcpy(p->old_bodies,p->bodies,sizeof p->bodies);memset(p->bodies,0,sizeof p->bodies);
        p->current=g->pc_camera;p->current_pitch=g->render_pitch;
        p->frame=g->frame_game.counter;p->game=g;p->map=g->map.data;p->level=g->level;p->epoch=epoch;
        p->observer=g->local_player;p->third_person=g->player.pose.third_person;p->fov=g->fov_offset;
        int yaw=(int16_t)(p->current.heading-p->previous.heading);
        if(!presentation_near(p->previous.x,p->current.x,96) || !presentation_near(p->previous.y,p->current.y,96) ||
           !presentation_near(p->previous.z,p->current.z,96) || yaw>16384 || yaw< -16384)p->history=0;
        for(unsigned i=0;i<count;++i){unsigned slot=g->spawn.pool.active_slots[i];
            if(slot>=100)return -1;
            if(g->sources[i].entity)p->bodies[slot]=(PresentationBody){g->sources[i].entity,*g->sources[i].entity,
                g->audio_entity_sources[slot],g->projectiles.active[slot],g->projectiles.projectiles[slot].timer};}
    }
    p->valid=live;p->active=1;p->camera=g->pc_camera;p->pitch=g->render_pitch;
    if(p->history){
        p->camera.x=presentation_lerp(p->previous.x,p->current.x,alpha);
        p->camera.y=presentation_lerp(p->previous.y,p->current.y,alpha);
        p->camera.z=presentation_lerp(p->previous.z,p->current.z,alpha);
        p->camera.heading=(uint16_t)(p->previous.heading+(int)((int16_t)(p->current.heading-p->previous.heading)*alpha));
        p->pitch=presentation_lerp(p->previous_pitch,p->current_pitch,alpha);
        int sector=ssa_map_sector(&g->map,p->camera.x,p->camera.y);
        if(sector<0 || sector>32767){p->camera=g->pc_camera;p->pitch=g->render_pitch;p->history=0;}
        else p->camera.sector=(int16_t)sector;
    }
    memcpy(p->sources,g->sources,total*sizeof(*p->sources));p->local=&g->players[g->local_player].entity;
    for(unsigned i=0;i<count;++i){unsigned slot=g->spawn.pool.active_slots[i];
        const PresentationBody *old=&p->old_bodies[slot],*cur=&p->bodies[slot];
        if(!g->sources[i].entity || (g->sources[i].flags&0x2000))continue;
        SsaEntity *e=&p->display[i];*e=*g->sources[i].entity;
        /* A freed slot can immediately hold another actor of the same type.
         * Enemy source IDs survive for one lifetime; projectile ages restart.
         * A first-tick shot must appear at its own muzzle, never an old shot. */
        int same_life=old->lifetime==cur->lifetime && old->projectile==cur->projectile &&
            (!cur->projectile || (cur->age>1 && cur->age>old->age));
        if(p->history && same_life && old->identity==cur->identity && cur->identity==g->sources[i].entity && old->entity.type==e->type &&
           presentation_near(old->entity.body.x,e->body.x,256) && presentation_near(old->entity.body.y,e->body.y,256) && presentation_near(old->entity.body.z,e->body.z,256)){
            e->body.x=presentation_lerp(old->entity.body.x,cur->entity.body.x,alpha);
            e->body.y=presentation_lerp(old->entity.body.y,cur->entity.body.y,alpha);
            e->body.z=presentation_lerp(old->entity.body.z,cur->entity.body.z,alpha);
            if(old->entity.sector!=e->sector){int sector=ssa_map_sector(&g->map,e->body.x,e->body.y);
                if(sector>=0 && sector<=32767)e->sector=(int16_t)sector;else *e=*g->sources[i].entity;}
        }
        p->sources[i].entity=e;
        if(g->sources[i].entity==&g->players[g->local_player].entity)p->local=e;
    }
    return 1;
}
