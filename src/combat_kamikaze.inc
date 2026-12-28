/* SE1 Headman: full blast to2.75m, linear falloff to8m. Advance maps use
 * the same64-unit/metre adaptation as horizontal blast motion. Use a vertical
 * collision capsule and three wall-only sight samples instead of SE1 models. */
#include "ssa/enemy_ray.h"
typedef struct KamikazeRay {SsaEnemyRay ray;int64_t z0,z1;} KamikazeRay;
static int kamikaze_cell(void *v,SsaRayTraversal *t,int32_t x,int32_t y){
    KamikazeRay *q=v;return ssa_ray_walls_cell(&q->ray.walls,t,x,y);
}
static int kamikaze_wall(void *v,const SsaRayIntercept *hit){
    KamikazeRay *q=v;const SsaMapAssets *m=q->ray.walls.map;
    if(hit->line>=m->line_count)return -1;
    const uint8_t *line=m->data+m->lines+hit->line*40;
    unsigned flags=line[26]|(unsigned)line[27]<<8;
    if(!(flags&4) || (m->masked_portals && (flags&1)))return 0;
    if(ssa_ray_opening(m,hit->line,&q->ray.opening)<0)return -1;
    int64_t z=q->z0+(q->z1-q->z0)*hit->fraction/65536;
    return z>q->ray.opening.bottom && z<q->ray.opening.top;
}
static int kamikaze_visible(KamikazeRay *q,const SsaEntity *source,const SsaEntity *target,int64_t z){
    if(ssa_ray_walls_begin(&q->ray.walls)<0)return -1;
    q->z1=z;
    return ssa_ray_trace(&q->ray.traversal,q->ray.origin_x,q->ray.origin_y,
        source->body.x,source->body.y,target->body.x,target->body.y,kamikaze_cell,kamikaze_wall,q);
}
static int kamikaze_explode(DamageCall *c,SsaEntity *origin,uint32_t amount,int players){
    SsaCombatRuntime *r=c->runtime;SsaEntity *entities[100];CampaignBlast plan={0};
    KamikazeRay sight={0};int result=-1;
    if(r->explosion.updating || (players!=0 && players!=1) || origin->owner!=r->spawn->world ||
       (r->coop_campaign && !campaign_source(c)) || ordered(r,entities))return -1;
    if(ssa_enemy_ray_init(&sight.ray,r->spawn->level->map)<0)return -1;
    r->explosion.updating=1;
    sight.z0=(int64_t)origin->body.z+origin->body.height/2;
    plan.runtime=r;plan.players=(unsigned)players;
    for(unsigned i=0;i<r->spawn->pool.active_count;++i){SsaEntity *e=entities[i];
        if(e==origin || (e->body.flags&0x20) ||
           ((e->type<0xcd || e->type>0xd8) && (!(e->body.flags&0x10) || !players)))continue;
        SsaCombatDamageTarget target;if(project(r,e,&target)<0)goto done;
        if(*target.health<=0 || e->radius<=0 || e->body.height<=0)continue;
        int32_t radius=e->radius<e->body.height/2?e->radius:e->body.height/2;
        int64_t bottom=(int64_t)e->body.z+radius,top=(int64_t)e->body.z+e->body.height-radius;
        int64_t z=sight.z0<bottom?bottom:sight.z0>top?top:sight.z0;
        int64_t dx=((int64_t)e->body.x-origin->body.x)/256,dy=((int64_t)e->body.y-origin->body.y)/256,dz=(z-sight.z0)/256;
        int64_t distance=(int64_t)blast_sqrt((uint64_t)(dx*dx+dy*dy+dz*dz))-radius/256;
        if(distance>=512*256)continue;
        uint32_t applied=distance<=176*256?amount:(uint32_t)((uint64_t)amount*(512*256-distance)/(336*256));
        if(!applied)continue;
        /* Restore normal durability without weakening nearby chain reactions.
         * Only another kamikaze receives this bonus, after distance falloff. */
        if(r->damage->alternate_balance>=SSA_ENEMY_BALANCE_SE1_IMPACT_OLD && e->type==0xcd && !(e->body.flags&0x10))
            applied=applied>UINT32_MAX/2?UINT32_MAX:applied*2;
        int visible=kamikaze_visible(&sight,origin,e,(bottom+top)/2);
        if(!visible)visible=kamikaze_visible(&sight,origin,e,bottom);
        if(!visible)visible=kamikaze_visible(&sight,origin,e,top);
        if(visible<0)goto done;
        if(visible && plan_campaign_hit(&plan,e,applied)<0)goto done;
    }
    /* Validate and collect the entire hit list before changing any health.
     * Detonations then use the ordinary controller once, without recursive
     * explosion calls or pool mutation during this synchronous damage pass. */
    {BlastCall blast={c,origin,1,1,0};
        for(unsigned i=0;i<plan.count;++i)if(blast_damage(&blast,plan.targets[i],plan.amounts[i])<0)goto done;
    }
    result=0;
done:r->explosion.updating=0;ssa_enemy_ray_free(&sight.ray);return result;
}
