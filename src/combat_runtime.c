#include "ssa/player_limits.h"
#include "ssa/combat_runtime.h"
#include "ssa/enemy_balance.h"
#include "ssa/enemy_ranged.h"
#include "combat_runtime_internal.h"
#include <string.h>

static int ready(const SsaCombatRuntime *r) {
    const SsaScriptSpawn *s=r ? r->spawn : NULL;
    unsigned i;
    if (!r || r->updating || r->explosion.updating || !s || !s->world || !s->level ||
        !s->level->map || s->updating || !s->world->cells || !s->world->sectors ||
        s->world->query_active || s->level->updating || s->level->script.updating ||
        s->level->movers.updating || s->level->switches.updating ||
        s->world->collision.map!=s->level->map || r->reserved_count!=s->reserved ||
        s->reserved>100 || !r->damage || r->damage->updating || !r->score ||
        !r->player_count || r->player_count>SSA_MAX_PLAYERS || r->damage->player_count!=r->player_count ||
        r->coop_campaign>1 || r->coop_friendly_fire>1 || (!r->coop_campaign && r->coop_friendly_fire) ||
        (r->coop_campaign && (r->player_count<1 || r->arena_authority || r->damage->arena_mode)) ||
        r->damage->local_player>=r->player_count) return 0;
    for (i=0;i<r->player_count;++i) {
        const SsaPlayerRuntime *p=r->players[i];
        if (!p || p->updating || !p->player || !p->player->active ||
            p->world!=s->world || p->player->entity.owner!=s->world ||
            p->player->entity.player_index!=i || !(p->player->entity.body.flags&0x10)) return 0;
    }
    return 1;
}
static int ordered(SsaCombatRuntime *r,SsaEntity **out) {
    SsaScriptSpawn *s=r->spawn;
    unsigned i,j,slot,n=s->pool.active_count;
    if (n>100 || n+s->scenery_count!=s->world->entity_count) return -1;
    for (i=0;i<n;++i) {
        slot=s->pool.active_slots[i];
        if (slot>=100 || !s->pool.occupied[slot] || s->pool.positions[slot]!=i) return -1;
        out[i]=ssa_script_spawn_entity(s,r->reserved,slot);
        if (!out[i] || out[i]->owner!=s->world) return -1;
        for (j=0;j<i;++j) if (out[j]==out[i]) return -1;
    }
    return 0;
}
static int project_with_state(SsaCombatRuntime *r,SsaEntity *e,SsaCombatDamageTarget *v,unsigned *state) {
    unsigned i;
    if (!e || e->owner!=r->spawn->world) return -1;
    if(state)*state=0;
    for (i=0;i<r->player_count;++i) {
        SsaPlayerRuntime *p=r->players[i];
        if (e==&p->player->entity) {
            *v=(SsaCombatDamageTarget){e,&p->player->inventory.health,&p->frame.timer,&p->player->inventory};
            return 0;
        }
    }
    for (i=0;i<100;++i) {
        SsaScriptActor *a=&r->spawn->actors[i];
        if (e==&a->entity && a->owned && r->spawn->pool.occupied[i] && !(e->body.flags&0x10)) {
            *v=(SsaCombatDamageTarget){e,&a->activation.health,&a->activation.timer,NULL};
            if(state)*state=a->activation.state;
            return 0;
        }
    }
    return -1;
}
static int project(SsaCombatRuntime *r,SsaEntity *e,SsaCombatDamageTarget *v) {
    return project_with_state(r,e,v,NULL);
}
static void synchronize(SsaCombatRuntime *r) {
    unsigned i;
    for (i=0;i<r->player_count;++i)
        r->players[i]->player->entity_health=r->players[i]->player->inventory.health;
    for (i=0;i<100;++i) if (r->spawn->actors[i].owned) {
        SsaScriptActor *a=&r->spawn->actors[i];
        a->script.flags=a->entity.body.flags; a->script.timer=a->activation.timer;
    }
}
static void lock(SsaCombatRuntime *r) {
    unsigned i; r->updating=1;
    for (i=0;i<r->player_count;++i) r->players[i]->updating=1;
}
static void unlock(SsaCombatRuntime *r) {
    unsigned i; synchronize(r);
    for (i=0;i<r->player_count;++i) r->players[i]->updating=0;
    r->updating=0;
}
typedef struct DamageCall {
    SsaCombatRuntime *runtime;
    const SsaCombatRuntimeOps *ops;
    const SsaEntity *source,*owner;
    unsigned weapon; /* Explicit hitscan weapon; zero for other sources. */
} DamageCall;
static int effect(void *context,const SsaCombatDamageTarget *v,SsaCombatDamageEvent kind,
                    uint32_t a,uint32_t b) {
    DamageCall *c=context;
    synchronize(c->runtime);
    if (kind==SSA_COMBAT_DAMAGE_REWARD) return ssa_combat_reward(v->entity->type,c->runtime->score);
    return c->ops->event(c->ops->context,c->runtime,v,kind,a,b);
}
/* Private campaign projection, independent of the render observer. Do not
 * change the shared runtime's player count to trick its binding validation. */
static int registered(SsaCombatRuntime *r,const SsaEntity *e){
    if(!e || e->owner!=r->spawn->world)return 0;
    for(unsigned i=0;i<r->player_count;++i)if(e==&r->players[i]->player->entity)return 1;
    for(unsigned i=0;i<100;++i)if(r->spawn->pool.occupied[i] &&
        e==ssa_script_spawn_entity(r->spawn,r->reserved,i))return 1;
    return 0;
}
static int player_source(SsaCombatRuntime *r,const SsaEntity *source,const SsaEntity *owner){
    for(unsigned i=0;i<r->player_count;++i)
        if(source==&r->players[i]->player->entity || owner==&r->players[i]->player->entity)return (int)i+1;
    return 0;
}
static int campaign_effect(void *context,const SsaCombatDamageTarget *v,SsaCombatDamageEvent kind,uint32_t a,uint32_t b){
    SsaCombatRuntime *r=context;(void)b;
    if(kind==SSA_COMBAT_DAMAGE_REWARD)return ssa_combat_reward(v->entity->type,r->score);
    if(kind==SSA_COMBAT_DAMAGE_SOUND && r->coop_damage_cue){const SsaEntity *e=v->entity;
        r->coop_damage_cue(r->coop_damage_context,e->player_index,a,e->body.x,e->body.y,e->body.z);}
    return kind==SSA_COMBAT_DAMAGE_SOUND?0:-1;
}
static unsigned strike_caster(SsaCombatRuntime *r,const SsaEntity *source){
    if(!source || source->type!=0xe3 || (source->body.flags&0x10))return 0;
    for(unsigned i=0;i<100;++i)if(source==&r->spawn->actors[i].entity){
        unsigned caster=r->coop_strike_casters[i];return caster<=r->player_count?caster:0;
    }return 0;
}
static int enemy_origin(SsaCombatRuntime *r,const SsaEntity *source){
    for(unsigned i=0;i<100;++i)if(source==&r->spawn->actors[i].entity){
        unsigned origin=r->coop_enemy_sources[i];
        if(!origin)return 0;
        return origin<=100 && !(source->body.flags&0x10) &&
            (source->type==0x66 || source->type==0x67 || source->type==0x6a || source->type==0x6b)?(int)origin:-1;
    }return 0;
}
static int campaign_source(DamageCall *c){
    SsaCombatRuntime *r=c->runtime;
    if(!registered(r,c->source))return 0;
    int origin=enemy_origin(r,c->source);
    if(origin)return origin>0 && c->owner==&r->spawn->actors[origin-1].entity;
    if(c->source->type==0xe3){
        if(!strike_caster(r,c->source))return 0;
        /* Original attachment is a stable actor address, including after that
         * actor is removed/reused. It is not the casting player's identity. */
        for(unsigned i=0;i<100;++i)if(c->owner==&r->spawn->actors[i].entity)return 1;
        return 0;
    }
    if(c->owner && !registered(r,c->owner))return 0;
    unsigned projectile=c->source->type>=0x65 && c->source->type<=0x69;
    unsigned direct=player_source(r,c->source,NULL) || (c->source->type>=0xcd && c->source->type<=0xd8);
    if((projectile && (!c->owner || !(player_source(r,c->owner,NULL) ||
        (c->owner->type>=0xcd && c->owner->type<=0xd8)))) || (!projectile && (!direct || c->owner)))return 0;
    return 1;
}
static int campaign_damage(DamageCall *c,SsaCombatDamageTarget *v,uint32_t amount){
    SsaCombatRuntime *r=c->runtime;SsaCombatDamage *shared=r->damage;
    SsaEntity *target=v->entity;unsigned player=(target->body.flags&0x10)!=0;
    /* Original cannon contacts also reduce owned projectile health. They earn
     * no enemy rewards; activation health remains canonical until its next step.
     * Keep every other source/unsupported-target pairing rejected. */
    unsigned cannon_target=c->source && c->source->type==0x67 && !(c->source->body.flags&0x10) &&
        player_source(r,NULL,c->owner) && (target->type==0x65 || target->type==0x66 || target->type==0x67 || target->type==0x69 || target->type==0x6b);
    if(!campaign_source(c) || (!player && !cannon_target && (target->type<0xcd || target->type>0xd8)))return -1;
    if(target==c->owner && ssa_combat_boss_projectile(r,c->source,c->owner))return 0;
    unsigned caster=strike_caster(r,c->source);
    unsigned credit=caster?0:(unsigned)player_source(r,c->source,c->owner);
    unsigned policy=caster?caster:credit;
    if(player && policy && target!=&r->players[policy-1]->player->entity && !r->coop_friendly_fire)return 0;
    SsaCombatDamage local=*shared;SsaCombatDamageOps ops={campaign_effect,r};
    local.player_count=1;local.arena_mode=0;local.winner=0;local.credited_kills=NULL;
    local.source=c->source;local.source_owner=c->owner;local.credit_player=credit;
    /* Alternate damage follows the admitted shooter type even after its slot
     * is retired/reused. This borrowed projection never changes attribution. */
    SsaEntity original_owner={0};
    if(local.alternate_balance && player && enemy_origin(r,c->source)>0){
        for(unsigned i=0;i<100;++i)if(c->source==&r->spawn->actors[i].entity){
            original_owner.type=r->coop_enemy_types[i];local.source_owner=&original_owner;break;}
    }
    if(caster)local.shot_hit_count=NULL; /* Original E3 grants no player hit/kill credit. */
    /* Copy eligible hurt candidates; the private consumer owns presentation
     * cooldowns. Original timer/body immunity and all damage stay unchanged. */
    local.hurt_flash=0;
    if(player){local.local_player=target->player_index;
        local.local_flags=r->players[target->player_index]->player->motion.movement.flags;}
    int result=ssa_combat_damage(&local,v,amount,&ops);
    memcpy(shared->enemy_hits,local.enemy_hits,sizeof shared->enemy_hits);
    memcpy(shared->enemy_kills,local.enemy_kills,sizeof shared->enemy_kills);
    synchronize(r);return result;
}
static void killed(DamageCall *c,const SsaEntity *e,int16_t before,int16_t after,unsigned hit_state){
    SsaCombatRuntime *r=c->runtime;
    if(!e || before<=0 || after>0 || (e->body.flags&0x10) || e->type<0xcd || e->type>0xd8)return;
    unsigned player=(unsigned)player_source(r,c->source,c->owner),prion=0,strike=0;
    for(unsigned i=0;i<100;++i){const SsaScriptActor *a=&r->spawn->actors[i];
        if(a->owned && c->source==&a->entity){
            prion=a->achievement_prion_owner;strike=a->achievement_strike_owner;break;}}
    if(player && player<=r->player_count){SsaCombatMilestones *m=&r->milestones[player-1];
        if(c->weapon==1 && e->type>=0xd7)++m->chainsaw_bosses;
        if(e->type==0xd5 && hit_state==SSA_CRAB_HIDDEN && c->source && c->source->type==0x65 &&
           c->owner==&r->players[player-1]->player->entity)++m->rocket_crabs;
        if(c->source && c->source->type==0x67 && e->type==0xd6)++m->cannon_gunrillas;}
    if(prion && prion<=r->player_count && e!=c->source && e!=c->owner){
        ++r->milestones[prion-1].prion_kills;if(!player)player=prion;}
    if(strike && strike<=r->player_count && c->source->type==0xe3 && !player)player=strike;
    if(player && player<=r->player_count)++r->milestones[player-1].enemy_kills[e->type-0xcd];
}
static int damage(void *context,SsaEntity *e,uint32_t amount) {
    DamageCall *c=context;
    SsaCombatRuntime *r=c->runtime;
    SsaCombatDamage *g=r->damage;
    SsaCombatDamageTarget v={0};
    SsaCombatDamageOps ops={effect,c};
    const SsaEntity *old_source=g->source,*old_owner=g->source_owner;
    uint16_t old_flags=g->local_flags,old_local=g->local_player;
    uint32_t old_flash=g->hurt_flash;
    int result,remote_hurt=0;
    /* Sample at impact, before the crab can surface or enter its death state. */
    unsigned hit_state=0;
    if (e && project_with_state(r,e,&v,&hit_state)) return -1;
    int16_t before=e?*v.health:0;
    if(r->coop_campaign){
        result=e?campaign_damage(c,&v,amount):0;
        if(result>=0 && e){killed(c,e,before,*v.health,hit_state);ssa_combat_stop_dying_kamikaze(r,e,*v.health);}
        return result;
    }
    if (e==c->owner && ssa_combat_boss_projectile(r,c->source,c->owner)) return 0;
    g->source=c->source; g->source_owner=c->owner;
    /* The original serial-link path emits a damage packet. Ordered PC arena
     * simulation has already agreed on the input, so take its received-hit
     * branch exactly once on every peer, retaining shooter/frag credit. */
    if(r->arena_authority && e && (e->body.flags&0x10)){
        g->source=NULL;
        /* Received arena hits use the original hurt gate for each victim.
         * Borrow the victim's audio cooldown while preserving the observer's
         * palette flash and display-local index. world_sound routes the cue
         * from the actual target, independently of this temporary index. */
        if(e->player_index!=old_local){
            remote_hurt=1;g->local_player=e->player_index;
            g->hurt_flash=r->arena_hurt_flash[e->player_index];
        }
    }
    g->local_flags=r->players[g->local_player]->player->motion.movement.flags;
    result=ssa_combat_damage(g,e ? &v : NULL,amount,&ops);
    if(result>=0 && e){killed(c,e,before,*v.health,hit_state);ssa_combat_stop_dying_kamikaze(r,e,*v.health);}
    if(remote_hurt){
        r->arena_hurt_flash[g->local_player]=g->hurt_flash;
        g->hurt_flash=old_flash;g->local_player=old_local;
    }
    g->source=old_source; g->source_owner=old_owner; g->local_flags=old_flags;
    synchronize(r); return result;
}
static int melee(DamageCall *c,SsaEntity *target,uint32_t amount);

typedef struct CampaignBlast {
    SsaCombatRuntime *runtime;
    SsaEntity *targets[100];uint32_t amounts[100];unsigned count,players;
} CampaignBlast;
typedef struct BlastCall {DamageCall *call;const SsaEntity *origin;unsigned radial,chain,kick;} BlastCall;
static uint64_t blast_sqrt(uint64_t value){
    uint64_t root=0,bit=UINT64_C(1)<<62;
    while(bit>value)bit>>=2;
    while(bit){if(value>=root+bit){value-=root+bit;root=(root>>1)+bit;}else root>>=1;bit>>=2;}
    return root;
}
static int32_t blast_clamp(int64_t value,int32_t limit){return value>limit?limit:value< -limit?-limit:(int32_t)value;}
/* Shared inverse collision-size mass: reference enemy100, player80. */
static int32_t body_size_speed(const SsaEntity *e,uint64_t numerator,unsigned denominator){
    if(e->radius<=0 || e->body.height<=0)return 0;
    unsigned player=!!(e->body.flags&0x10);
    uint64_t radius=(uint32_t)e->radius>>8,height=(uint32_t)e->body.height>>8;
    if(!radius || !height)return 0;
    uint64_t speed=numerator*(player?5u*32*100:4u*32*120)*65536/(radius*height*denominator*4);
    return speed>SSA_WORLD_BLAST_MAX_SPEED?SSA_WORLD_BLAST_MAX_SPEED:(int32_t)speed;
}
static int32_t blast_size_speed(const SsaEntity *e,uint32_t amount){
    uint64_t root=blast_sqrt((uint64_t)(amount>5000?5000:amount)*3*(UINT64_C(1)<<31));
    /* Algebraically unchanged: player8/3, enemy16/5, times inverse size. */
    return body_size_speed(e,root*((e->body.flags&0x10)?32u:16u),(e->body.flags&0x10)?15u:5u);
}
/* SE1 Werebull::LiveEntityTouched + KickEntity, horizontal projection.
 * Circle contact normal replaces the model collision plane. SE1 adds10m/s
 * along that normal and15m/s to the corresponding local side, then100/mass.
 * Keep64 world units/metre,60Hz and omit the15m/s vertical launch. */
static int werebull_velocity(DamageCall *c,const SsaEntity *target,int32_t *vx,int32_t *vy){
    SsaCombatRuntime *r=c->runtime;const SsaScriptActor *a=NULL;
    *vx=*vy=0;
    for(unsigned i=0;i<100;++i)if(r->spawn->actors[i].owned &&
        &r->spawn->actors[i].entity==c->source){a=&r->spawn->actors[i];break;}
    if(!a || !r->players[0]->tables)return -1;
    int64_t x=((int64_t)target->body.x-c->source->body.x)/256;
    int64_t y=((int64_t)target->body.y-c->source->body.y)/256;
    uint64_t length=blast_sqrt((uint64_t)(x*x+y*y));if(!length)return 0;
    int32_t forward_x,forward_y;
    ssa_sincos(r->players[0]->tables,(uint16_t)(((unsigned)a->activation.facing+128u)<<8),&forward_x,&forward_y);
    if(x*forward_x+y*forward_y<=0)return 0;
    int64_t nx=x*65536/(int64_t)length,ny=y*65536/(int64_t)length;
    int side=nx*forward_y-ny*forward_x<-(INT64_C(65536)*65536/100)?-1:1;
    int64_t dx=(nx*10+(int64_t)side*forward_y*15)*64/60;
    int64_t dy=(ny*10-(int64_t)side*forward_x*15)*64/60;
    /* User tuning: twice the SE1-derived horizontal kick, retaining its
     * direction and size scaling. Apply before the shared component cap. */
    if(r->damage->alternate_balance>=SSA_ENEMY_BALANCE_SE1_IMPACT_OLD){dx*=2;dy*=2;}
    *vx=body_size_speed(target,(uint64_t)(dx<0?-dx:dx),1)*(dx<0?-1:1);
    *vy=body_size_speed(target,(uint64_t)(dy<0?-dy:dy),1)*(dy<0?-1:1);
    return 0;
}
static int blast_damage(void *context,SsaEntity *e,uint32_t amount){
    BlastCall *b=context;DamageCall *c=b->call;SsaCombatRuntime *r=c->runtime;
    SsaCombatDamageTarget target={0};unsigned push=0;
    /* SE1 does not give living kamikazes a pain-animation immunity window.
     * Keep the pending death gate: a chain must never count a kill twice. */
    if(b->chain && e && e->type==0xcd && !(e->body.flags&0x10)){
        if(project(r,e,&target)<0)return -1;
        if(*target.health<=0 || (e->body.flags&0x20))return 0;
        e->body.flags&=UINT16_C(0xfffe);
    }
    unsigned revision=r->damage->alternate_balance;
    /* The Crabuloid's timer is free between spawn and death (no ranged
     * cooldown). Only an accepted player rocket hit starts the wake window.
     * Preserve the normal damage gate and the independent blast impulse. */
    unsigned crab_rocket=e && e->type==0xd5 && !(e->body.flags&(1|0x10|0x20)) &&
        b->radial && amount && ssa_balance_crab_rockets(revision) && !r->arena_authority &&
        c->source && c->source==b->origin && c->source->type==0x65 && player_source(r,NULL,c->owner);
    int16_t before=0;
    if(crab_rocket){
        if(project(r,e,&target)<0)return -1;
        before=*target.health;
    }
    if(b->radial && amount && ssa_balance_blast(revision) && !r->arena_authority &&
       e && !(e->body.flags&(1|0x20)) &&
       ((e->body.flags&0x10) || (e->type>=0xcd && e->type<=0xd6 && e->radius>0 &&
        (ssa_balance_sized_blast(revision) || e->radius<=50*65536)))){
        if(!target.health && project(r,e,&target)<0)return -1;
        push=*target.health>0;
        unsigned shooter=(unsigned)player_source(r,c->source,c->owner);
        if(r->coop_campaign && (e->body.flags&0x10) && shooter &&
           e!=&r->players[shooter-1]->player->entity && !r->coop_friendly_fire)push=0;
    }
    int32_t limit=ssa_balance_sized_blast(revision)?SSA_WORLD_BLAST_MAX_SPEED:16*65536;
    int32_t speed=push?(ssa_balance_sized_blast(revision)?blast_size_speed(e,amount):
        (amount>=128?16*65536:(int32_t)amount*8192)):0;
    int32_t kick_x=0,kick_y=0;
    if(push && b->kick && werebull_velocity(c,e,&kick_x,&kick_y)<0)return -1;
    int result=damage(c,e,amount);
    if(result>=0 && crab_rocket && before>0 && *target.health<before)*target.timer=SSA_CRAB_EXPOSE_TICKS;
    if(result<0 || !push)return result;
    if(ssa_combat_stop_dying_kamikaze(r,e,*target.health))return result;
    if(b->kick){
        /* KickEntity replaces external velocity; repeated hits do not stack.
         * Snapshot before damage preserves the same kick for a death sprite. */
        if(kick_x || kick_y){e->blast_x=kick_x;e->blast_y=kick_y;}
        return result;
    }
    /* Capture eligibility before damage: lethal hits must carry the same
     * momentum into the death animation. Integer8.8 direction avoids overflow
     * on wide maps and is independent of cameras, renderers and local slots. */
    int64_t x=((int64_t)e->body.x-b->origin->body.x)/256,y=((int64_t)e->body.y-b->origin->body.y)/256;
    uint64_t distance=blast_sqrt((uint64_t)(x*x+y*y));
    if(distance){
        e->blast_x=blast_clamp((int64_t)e->blast_x+x*speed/(int64_t)distance,limit);
        e->blast_y=blast_clamp((int64_t)e->blast_y+y*speed/(int64_t)distance,limit);}
    return result;
}
static int melee(DamageCall *c,SsaEntity *target,uint32_t amount) {
    const SsaEntity *source=c->source;
    /* Healthy enemies cannot melee a Prion-converted enemy. Keep ranged
     * damage, player combat and converted attackers on the original path,
     * including their normal pain/death reactions. */
    if(source && target && source->type>=0xcd && source->type<=0xd8 &&
       target->type>=0xcd && target->type<=0xd8 &&
       !((source->body.flags|target->body.flags)&0x10) &&
       !(source->body.flags&0x400) && (target->body.flags&0x400))return 0;
    if(source && source->type==0xce && !(source->body.flags&0x10) &&
       ssa_balance_werebull(c->runtime->damage->alternate_balance) && !c->runtime->arena_authority){
        BlastCall hit={c,source,1,0,1};
        return blast_damage(&hit,target,amount);
    }
    return damage(c,target,amount);
}
static int plan_campaign_hit(void *context,SsaEntity *target,uint32_t amount){
    CampaignBlast *plan=context;SsaCombatDamageTarget projected;
    if(plan->count>=100 || project(plan->runtime,target,&projected))return -1;
    if(projected.inventory && !plan->players)return -1;
    plan->targets[plan->count]=target;plan->amounts[plan->count++]=amount;return 0;
}
#include "combat_kamikaze.inc"
static int explode(DamageCall *c,SsaEntity *origin,uint32_t radius,uint32_t amount,int players) {
    SsaEntity *entities[100];
    SsaCombatRuntime *r=c->runtime;
    if(ssa_balance_kamikaze(r->damage->alternate_balance) && !r->arena_authority &&
       radius && origin && origin==c->source && origin->type==0xcd && !(origin->body.flags&0x10))
        return kamikaze_explode(c,origin,amount,players);
    BlastCall blast={c,origin,radius!=0,0,0};
    SsaCombatExplosionOps ops={blast_damage,&blast};
    if(r->coop_campaign){
        CampaignBlast plan={0};plan.runtime=r;
        SsaCombatExplosionOps planning={plan_campaign_hit,&plan};
        if((players!=0 && players!=1) || origin!=c->source || !campaign_source(c) || ordered(r,entities))return -1;
        plan.players=(unsigned)players;
        /* Build/validate every hit before modifying health, counters or score.
         * No allocations or external callbacks occur during plan/application. */
        if(ssa_combat_explode_coop(&r->explosion,r->spawn->level->map,origin,entities,
            r->spawn->pool.active_count,radius,amount,players,&planning)<0)return -1;
        for(unsigned i=0;i<plan.count;++i)if(blast_damage(&blast,plan.targets[i],plan.amounts[i])<0)return -1;
        return 0;
    }
    if (!origin || origin->owner!=r->spawn->world || ordered(r,entities)) return -1;
    return ssa_combat_explode(&r->explosion,r->spawn->level->map,origin,entities,
        r->spawn->pool.active_count,(uint8_t)(r->arena_authority && r->player_count==1?2:r->player_count),radius,amount,players,&ops);
}
int ssa_combat_runtime_init(SsaCombatRuntime *r,SsaScriptSpawn *s,
    SsaEntity *const *reserved,size_t count,SsaPlayerRuntime *const *players,
    unsigned player_count,SsaCombatDamage *g,uint32_t *score) {
    SsaEntity *entities[100];
    unsigned i,j;
    if (!r || r->spawn || r->updating || r->explosion.updating || !s || count>100 ||
        count!=s->reserved || (count && !reserved) || !players || !player_count || player_count>SSA_MAX_PLAYERS) return -1;
    memset(r,0,sizeof(*r));r->spawn=s;r->damage=g;r->score=score;
    r->reserved_count=(unsigned)count;r->player_count=player_count;
    for (i=0;i<count;++i) r->reserved[i]=reserved[i];
    for (i=0;i<player_count;++i) r->players[i]=players[i];
    if (!ready(r) || ordered(r,entities)) goto fail;
    for (i=0;i<player_count;++i) {
        for (j=0;j<count && reserved[j]!=&players[i]->player->entity;++j) {}
        if (j==count) goto fail;
    }
    return 0;
fail:
    memset(r,0,sizeof(*r));return -1;
}
int ssa_combat_runtime_free(SsaCombatRuntime *r) {
    if (!r || (r->spawn && !ready(r)) || r->updating) return -1;
    memset(r,0,sizeof(*r));return 0;
}
int ssa_combat_runtime_hurt_step(SsaCombatRuntime *r,unsigned palette_counter) {
    unsigned i;
    if(!ready(r) || palette_counter>255)return -1;
    if(r->arena_authority)for(i=0;i<r->player_count;++i){
        uint32_t *flash=&r->arena_hurt_flash[i];
        /* Normal hurt requests count9..1: alternate frames reduce9..2;
         * the final1 restores the base palette on the very next update. */
        if(*flash && (*flash==1 || (palette_counter&1)))--*flash;
    }
    return 0;
}
int ssa_combat_runtime_damage(SsaCombatRuntime *r,SsaEntity *target,
    const SsaEntity *source,const SsaEntity *owner,uint32_t amount,const SsaCombatRuntimeOps *ops) {
    DamageCall c={r,ops,source,owner};
    int result;
    if (!ready(r) || !ops || !ops->event) return -1;
    lock(r);r->spawn->updating=1;
    result=damage(&c,target,amount);
    r->spawn->updating=0;unlock(r);return result;
}
int ssa_combat_runtime_explode(SsaCombatRuntime *r,SsaEntity *origin,
    const SsaEntity *source,const SsaEntity *owner,uint32_t radius,uint32_t amount,int players,
    const SsaCombatRuntimeOps *ops) {
    DamageCall c={r,ops,source,owner};
    int result;
    if (!ready(r) || !ops || !ops->event) return -1;
    lock(r);r->spawn->updating=1;
    result=explode(&c,origin,radius,amount,players);
    r->spawn->updating=0;unlock(r);return result;
}
typedef struct CdCall { SsaCombatRuntime *runtime; const SsaCombatCdOps *ops; } CdCall;
static int cd_event(void *context,const SsaEnemyCd *cd,SsaEnemyCdEvent kind,SsaEntity *other,
                    int32_t a,int32_t b,int32_t d) {
    CdCall *c=context;
    SsaEntity *source=cd->activation->entity;
    ssa_combat_stop_dying_kamikaze(c->runtime,source,cd->activation->health);
    DamageCall hit={c->runtime,c->ops->combat,source,NULL};
    if (kind==SSA_ENEMY_CD_CONTACT_DAMAGE) return melee(&hit,other,(uint32_t)a);
    if (kind==SSA_ENEMY_CD_EXPLOSION) return explode(&hit,source,(uint32_t)a,(uint32_t)b,d);
    return c->ops->presentation(c->ops->context,cd,kind,other,a,b,d);
}
int ssa_combat_cd_step(SsaCombatRuntime *r,SsaEnemyCdRuntime *cd,const SsaEnemyCdFrame *frame,
    const SsaEnemyNavigationOps *queries,const SsaCombatCdOps *ops) {
    CdCall c={r,ops};
    SsaEnemyCdRuntimeOps bridge={queries,cd_event,&c};
    SsaEnemyCdFrame adjusted;
    int result;
    if (!ready(r) || !cd || cd->spawn!=r->spawn || !ops || !ops->combat ||
        !ops->combat->event || !ops->presentation) return -1;
    lock(r);
    if(frame && r->damage->alternate_balance){adjusted=*frame;
        adjusted.movement_percent=ssa_enemy_balance(r->damage->alternate_balance,ssa_combat_difficulty(r->damage)).movement;
        adjusted.turn_percent=ssa_balance_classic(r->damage->alternate_balance)?adjusted.movement_percent:0;frame=&adjusted;}
    if(r->prion_balance && frame && cd->navigation.entity && (cd->navigation.entity->body.flags&0x400) &&
       cd->navigation.target && cd->navigation.target->type>=0xcd && cd->navigation.target->type<=0xd8 &&
       !(cd->navigation.target->body.flags&(0x10|0x20))) {
        adjusted=*frame;adjusted.speed_factor/=2;frame=&adjusted;
    }
    unsigned dormant=cd->controller.activation && cd->controller.activation->state==0;
    result=ssa_enemy_cd_runtime_step(cd,frame,&bridge);
    /* Revisions5/6 used20 HP. Current Classic restores original30 HP.
     * Do this only on activation, never while adopting a hurt/dead actor. */
    if(result>=0 && dormant && ssa_balance_kamikaze(r->damage->alternate_balance) &&
       !r->arena_authority && cd->controller.activation->state==1)
        cd->controller.activation->health=(int16_t)ssa_balance_kamikaze_health(r->damage->alternate_balance);
    unlock(r);return result;
}

struct SsaCombatScope { SsaCombatRuntime *runtime; const SsaCombatRuntimeOps *ops; };
int ssa_combat_scope_run(SsaCombatRuntime *r,const SsaCombatRuntimeOps *ops,
    int (*run)(void *,SsaCombatScope *),void *context) {
    SsaCombatScope scope={r,ops};int result;
    if(!ready(r) || !ops || !ops->event || !run) return -1;
    lock(r);r->spawn->updating=1;
    result=run(context,&scope);
    r->spawn->updating=0;unlock(r);return result;
}
static int scope_ready(const SsaCombatScope *s) {
    return s && s->runtime && s->runtime->updating && s->runtime->spawn->updating &&
        !s->runtime->spawn->world->query_active && !s->runtime->damage->updating &&
        !s->runtime->explosion.updating;
}
int ssa_combat_scope_health(SsaCombatScope *s,SsaEntity *e,int16_t *health) {
    SsaCombatDamageTarget v;
    if(!scope_ready(s) || !health || project(s->runtime,e,&v)) return -1;
    *health=*v.health;return 0;
}
int ssa_combat_scope_damage(SsaCombatScope *s,SsaEntity *e,const SsaEntity *source,
    const SsaEntity *owner,uint32_t amount) {
    DamageCall c;
    if(!scope_ready(s)) return -1;
    c=(DamageCall){s->runtime,s->ops,source,owner};return damage(&c,e,amount);
}
int ssa_combat_scope_hitscan(SsaCombatScope *s,SsaEntity *e,const SsaEntity *source,unsigned weapon,uint32_t amount) {
    if(!scope_ready(s))return -1;
    SsaCombatRuntime *r=s->runtime;SsaCombatDamageTarget target={0};int16_t before=0;
    unsigned push=weapon==3 && amount && r->damage->alternate_balance>=SSA_ENEMY_BALANCE_SE1_SHOTGUN_OLD &&
        !r->arena_authority && !r->damage->arena_mode && player_source(r,source,NULL) &&
        e && !(e->body.flags&(0x10|0x20|1)) && e->type>=0xcd && e->type<=0xd6;
    unsigned tuned=r->damage->alternate_balance>=SSA_ENEMY_BALANCE_SE1_TUNED_OLD;
    /* Reuse the original small-enemy radius cutoff; cosmetic sprite changes
     * never affect eligibility. Larger bodies still take normal shot damage. */
    if(push && tuned && e->radius>50*65536)push=0;
    if(push){if(project(r,e,&target)<0)return -1;before=*target.health;}
    DamageCall c={r,s->ops,source,NULL,weapon};int result=damage(&c,e,amount);
    if(result<0 || !push || before<=0 || *target.health>=before)return result;
    if(ssa_combat_stop_dying_kamikaze(r,e,*target.health))return result;
    /* Current shotgun force is one-third of the previous policy, with no
     * amplification for bodies smaller than the 32x120 reference. Retain
     * inverse-size reduction above it, accepted-hit/lethal semantics and the
     * shared horizontal movement/cap. Other impulse sources are unchanged. */
    uint64_t impulse=(uint64_t)(amount>160?160:amount)*65536;
    int32_t speed=body_size_speed(e,impulse*(tuned?1:3),5);
    if(tuned && speed>(int32_t)(impulse/5))speed=(int32_t)(impulse/5);
    int64_t x=((int64_t)e->body.x-source->body.x)/256,y=((int64_t)e->body.y-source->body.y)/256;
    uint64_t length=blast_sqrt((uint64_t)(x*x+y*y));
    if(length){
        e->blast_x=blast_clamp((int64_t)e->blast_x+x*speed/(int64_t)length,SSA_WORLD_BLAST_MAX_SPEED);
        e->blast_y=blast_clamp((int64_t)e->blast_y+y*speed/(int64_t)length,SSA_WORLD_BLAST_MAX_SPEED);
    }
    return result;
}
int ssa_combat_scope_melee(SsaCombatScope *s,SsaEntity *e,const SsaEntity *source,uint32_t amount) {
    DamageCall c;
    if(!scope_ready(s))return -1;
    c=(DamageCall){s->runtime,s->ops,source,NULL};return melee(&c,e,amount);
}
int ssa_combat_scope_explode(SsaCombatScope *s,SsaEntity *e,const SsaEntity *source,
    const SsaEntity *owner,uint32_t radius,uint32_t amount,int players) {
    DamageCall c;
    if(!scope_ready(s)) return -1;
    c=(DamageCall){s->runtime,s->ops,source,owner};return explode(&c,e,radius,amount,players);
}
