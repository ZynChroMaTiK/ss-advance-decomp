#include "native_player_access.h"
#include "coop_internal.h"

int ssa_coop_lifecycle_valid(const SsaNativeGame *g,unsigned i){
    const SsaPlayerGameplay *p=ssa_native_player_gameplay_const(g,i);
    const SsaPlayerRuntime *r=p->runtime;const SsaPlayerLifecycle *l=&p->lifecycle;
    if(!r || l->updating || l->player!=&g->players[i] || l->frame!=&r->frame || l->camera!=&r->camera ||
       l->weapon!=&p->weapon || l->weapon_view!=&p->weapon_view || l->death_ticks>301 ||
       p->weapon.flags!=g->players[i].motion.movement.weapon_flags || g->players[i].inventory.health<0)return 0;
    unsigned dead=!!(g->players[i].motion.movement.flags&0x10);
    if(g->players[i].inventory.health>0)return !dead && !l->death_ticks && !(g->players[i].entity.body.flags&0x20);
    return dead?l->death_ticks && (g->players[i].entity.body.flags&0x20):!l->death_ticks;
}
static int never_spawn(void *v,SsaPlayerLifecycle *l,SsaPlayerLifecycleGame *g,SsaSpawnMarker *s)
{(void)v;(void)l;(void)g;(void)s;return -1;}
static int death_event(void *v,SsaPlayerLifecycle *l,SsaPlayerLifecycleGame *rules,enum SsaPlayerLifecycleEvent kind,
                       int32_t a,int32_t b,int32_t c,int32_t d){
    SsaNativeGame *g=v;unsigned i=l->player->entity.player_index;(void)rules;(void)c;(void)d;
    if(kind==SSA_LIFECYCLE_SOUND){ssa_coop_player_sound(g,i,(unsigned)a,0);return 0;}
    if(kind==SSA_LIFECYCLE_NOTICE)return 0;
    if(kind!=SSA_LIFECYCLE_ANIMATION || a!=0x68 || b!=8)return -1;
    g->death_facing[i]=l->player->motion.facing;if(i==g->local_player)g->player_death_facing=g->death_facing[i];
    l->player->animation=(uint16_t)a;l->player->animation_ticks=(uint8_t)b;
    return ssa_actor_animation_set(ssa_native_player_animation(g,i),(uint16_t)a,(uint16_t)b)==1?0:-1;
}
int ssa_coop_death_tick(SsaNativeGame *g,unsigned i){
    SsaPlayerGameplay *p=ssa_native_player_gameplay(g,i);SsaPlayerLifecycleGame rules={0};
    SsaPlayerLifecycleOps ops={death_event,never_spawn,g};
    rules.ticks=1;rules.player_count=(uint8_t)g->player_count;rules.local_player=(uint8_t)i;
    p->weapon.flags=g->players[i].motion.movement.weapon_flags;
    return ssa_player_death_wait(&p->lifecycle,&rules,&ops);
}
