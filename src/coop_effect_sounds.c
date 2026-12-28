#include "coop_internal.h"

void ssa_coop_effect_sound(SsaNativeGame *g,unsigned song,int32_t x,int32_t y,int32_t z){
    SsaCoopEffectSounds *b=g?g->coop_effect_sounds:NULL;
    if(!b || b->error)return;
    if((song!=0x1e && (song<0x22 || song>0x27) && song!=0x64) || b->count>=SSA_COOP_EFFECT_SOUND_CAPACITY){b->error=1;return;}
    b->cues[b->count++]=(SsaCoopEffectCue){song,{x,y,z}};
}
typedef struct EffectParticle {SsaNativeGame *game;SsaProjectile projectile;SsaEntity entity;} EffectParticle;
static int allocate(void *v,SsaProjectile **out){
    EffectParticle *c=v;SsaEntityPool pool=c->game->spawn.pool;unsigned slot;
    int result=ssa_entity_pool_allocate(&pool,&slot);
    *out=result==1?&c->projectile:NULL;return result<0?-1:0;
}
static int accept(void *v,SsaProjectile *p){(void)v;(void)p;return 0;}
static int sound(void *v,SsaProjectile *p,unsigned song){
    EffectParticle *c=v;const SsaBody *b=&p->entity->body;
    ssa_coop_effect_sound(c->game,song,b->x,b->y,b->z);return 0;
}
void ssa_coop_effect_particle(SsaNativeGame *g,unsigned id,int32_t x,int32_t y,int32_t z){
    SsaCoopEffectSounds *b=g?g->coop_effect_sounds:NULL;if(!b || b->error)return;
    /* A full gameplay pool suppresses this callback. A successful creation
     * leaves a value snapshot for the session to animate after commit. */
    EffectParticle c={0};c.game=g;c.projectile.entity=&c.entity;
    SsaProjectileCreator creator={0};SsaProjectile *out=NULL;
    const SsaParticleCreateOps ops={allocate,accept,accept,sound,&c};
    if(ssa_particle_create(&creator,&g->particle_rules,id,x,y,z,&ops,&out)<0){b->error=1;return;}
    if(out && g->coop_visuals.enabled){
        if(b->particle_count>=SSA_ACTOR_EFFECT_LIMIT){++b->dropped;return;}
        b->particles[b->particle_count++]=(SsaCoopParticleCue){id,{x,y,z}};
    }
}
static int impact_particle(void *v,unsigned id,int32_t x,int32_t y,int32_t z){
    ssa_coop_effect_particle(v,id,x,y,z);return 0;
}
void ssa_coop_effect_impact(SsaNativeGame *g,const SsaWeaponRuntime *w,const SsaWeaponHit *h){
    SsaCoopEffectSounds *b=g?g->coop_effect_sounds:NULL;if(!b || b->error)return;
    if(!w || !h || !w->player || !w->controller.source){b->error=1;return;}
    const SsaWeaponImpactOps ops={impact_particle,g};
    if(ssa_weapon_impact(&b->impact,w->controller.source,w->controller.source->player_index,
       (uint16_t)w->player->weapon.current,h->target!=NULL,h->x,h->y,h->z,&ops)<0)b->error=1;
}
