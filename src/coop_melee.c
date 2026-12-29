#include "coop_internal.h"

/* Original generic controllers with bounded authored boss phase bindings. */
int ssa_coop_melee_valid(const SsaNativeGame *g,unsigned slot){
    const SsaScriptActor *a=&g->spawn.actors[slot];
    const SsaEnemyControlRuntime *r=&g->enemies;
    const SsaEnemyControl *v=&r->controllers[slot];
    const SsaEnemyNavigation *n=&r->navigation[slot];
    unsigned i=slot-g->custom.first_slot,type=g->coop_original?a->entity.type:g->definitions.thing[g->custom.actors[i].type].type;
    unsigned corpse=ssa_coop_enemy_corpse(type);
    if((type<0xce || type>0xd8) || (!g->coop_original && ((type>=0xd7 && g->custom.boss_actor!=i+1) || g->custom.actors[i].reserved)) ||
       r->combat!=&g->combat || r->projectiles!=&g->projectiles || r->queries!=&g->queries ||
       r->math!=&g->math || r->walk_count!=&g->entities.dispatch.walk_count || r->updating ||
       r->crowd_slide>1 || r->converted_combat!=g->coop_prion_controls || r->game.activation!=&g->spawn.game ||
       r->aim.updating || r->aim.world!=&g->world || r->aim.math!=&g->math ||
       g->projectiles.updating || g->projectiles.combat!=&g->combat ||
       g->queries.updating || g->queries.ray.updating || g->queries.spawn!=&g->spawn ||
       g->queries.math!=&g->math || g->queries.ops.context!=&g->queries ||
       !g->queries.ops.visibility || !g->queries.ops.nearest || !g->queries.ops.path ||
       g->combat.explosion.updating || g->damage.arena_mode || g->combat.score!=&g->score ||
       g->level_runtime.script.updating || g->entities.enemies[slot] || g->game.owned_cd[slot].active ||
       v->updating || n->updating || a->activation.updating || a->activation.state>corpse)return 0;
    if(type>=0xd7 && ((!ssa_balance_boss_prion(g->damage.alternate_balance) &&
       ((a->entity.body.flags&0x400) || a->parameter34 || a->parameter36)) ||
       a->activation.boss_ticks>5 || r->bosses[slot].summon_cycles>1 || r->bosses[slot].prion_wait>1 ||
       (r->bosses[slot].prion_wait && (!ssa_balance_boss_prion_active(g->damage.alternate_balance) || !(a->entity.body.flags&0x400))) ||
       (r->active[slot] && r->bosses[slot].control!=v)))return 0;
    if(!a->owned)return g->custom.activated[i] && !g->spawn.pool.occupied[slot] &&
        !r->active[slot] && v->destroy_requested;
    if(!g->spawn.pool.occupied[slot] || a->entity.owner!=&g->world || a->script.type!=type ||
       (!g->coop_original && a->script.trigger) || a->activation.entity!=&a->entity ||
       a->entity.type!=((g->coop_original || g->custom.activated[i])?type:0) || a->group_released>1 ||
       !ssa_coop_conversion_valid(g,a) || (a->entity.body.flags&0x10) ||
       (a->activation.state==corpse)!=!!a->group_released)return 0;
    if(r->active[slot]){
        if(r->active[slot]!=1 || v->activation!=&a->activation || v->navigation!=n ||
           n->entity!=&a->entity || v->destroy_requested)return 0;
    }else if(a->activation.state || v->destroy_requested)return 0;
    SsaActorAnimation state={a->animation,a->animation_display_frame,a->animation_frame,a->animation_counter,a->animation_ticks,a->animation_flags};
    return ssa_actor_animation_step(&state,&g->actor_animations,a->entity.body.flags,1)>=0;
}
static int presentation(void *ctx,const SsaEnemyControl *v,const SsaEnemyControlEvent *e){
    SsaNativeGame *g=ctx;
    if(e->kind==SSA_ENEMY_CONTROL_NOTICE && g->coop_effect_sounds){
        g->coop_effect_sounds->notice=(unsigned)e->args[0];
        g->coop_effect_sounds->notice_y=(unsigned)e->args[2];
    }
    if(e->kind==SSA_ENEMY_CONTROL_MUSIC && v->activation->entity->type>=0xd7 &&
       g->coop_enemy_sounds && (e->args[0]==19 || e->args[0]==20))
        g->coop_enemy_sounds->music=(unsigned)e->args[0];
    if(e->kind==SSA_ENEMY_CONTROL_SOUND || e->kind==SSA_ENEMY_CONTROL_STOP_SOUND)
        ssa_coop_enemy_sound(ctx,v->activation->entity,(unsigned)e->args[0],e->kind==SSA_ENEMY_CONTROL_STOP_SOUND);
    return e->kind==SSA_ENEMY_CONTROL_ANIMATION || e->kind==SSA_ENEMY_CONTROL_SOUND ||
        e->kind==SSA_ENEMY_CONTROL_STOP_SOUND || (v->activation->entity->type>=0xd7 &&
        (e->kind==SSA_ENEMY_CONTROL_MUSIC || e->kind==SSA_ENEMY_CONTROL_NOTICE))?0:-1;
}
static int damage_event(void *ctx,const SsaCombatRuntime *r,const SsaCombatDamageTarget *t,enum SsaCombatDamageEvent e,uint32_t a,uint32_t b){
    (void)ctx;(void)r;(void)t;(void)e;(void)a;(void)b;return -1;
}
int ssa_coop_melee_step(SsaNativeGame *g,unsigned slot,SsaEntity *p,const SsaEnemyCdFrame *frame){
    SsaEnemyControlRuntime *r=&g->enemies;
    const SsaCombatRuntimeOps combat={damage_event,NULL};
    const SsaEnemyControlRuntimeOps ops={&combat,presentation,g};
    SsaEntity *previous=r->game.player;int32_t x=r->game.player_x,y=r->game.player_y;
    uint32_t *walk=r->walk_count;
    r->game.player=p;r->game.player_x=p->body.x;r->game.player_y=p->body.y;
    r->walk_count=&g->game.walk_count; /* Shared with CD in authored order. */
    int result=ssa_enemy_control_runtime_step(r,slot,frame,&ops);
    r->game.player=previous;r->game.player_x=x;r->game.player_y=y;r->walk_count=walk;
    return result;
}
