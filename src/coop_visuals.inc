/* Owner-thread presentation only. No entity insertion, gameplay RNG,
 * traversal callbacks or PCM dependency. A new world owns a fresh timeline. */
#include "ssa/settings.h"
#include "ssa/geometry.h"

static int visuals_open(SsaNativeGame *g){
    SsaWeaponObject objects[SSA_SPRITE_CAPACITY];SsaSpriteDispatch sprites={0};SsaSpritePool pool={0};
    for(unsigned i=0;i<SSA_SPRITE_CAPACITY;++i)sprites.objects[i]=&objects[i];
    if(ssa_sprite_pool_init(&pool,&sprites)!=1 ||
       ssa_hud_sprites_create(&pool,1,0,g->level<16?g->level:0)!=74)return 0;
    memcpy(g->coop_visuals.hud_template,objects,sizeof g->coop_visuals.hud_template);
    if(g->player_count>4 && ssa_actor_assets_player_colors(&g->actor_assets,g->palette_effect.colors)!=1)return 0;
    for(unsigned i=0;i<g->player_count;++i)g->player_colors[i]=(uint8_t)i;
    g->coop_visuals.enabled=1;
    g->hud_suppressed=0;g->hud_style=SSA_HUD_CLASSIC;
    const SsaInventory *inv=&g->players[g->local_player].inventory;
    g->hud_health_before=inv->health;
    memcpy(g->hud_ammo_before,inv->ammo,sizeof g->hud_ammo_before);
    return 1;
}
static void visuals_emit(SsaNativeGame *g,const SsaCoopEffectSounds *batch){
    SsaCoopVisuals *v=&g->coop_visuals;
    v->dropped+=batch->dropped;
    for(unsigned i=0;i<batch->particle_count;++i){
        const SsaCoopParticleCue *cue=&batch->particles[i];
        unsigned id=cue->id;
        if(v->count>=SSA_ACTOR_EFFECT_LIMIT || id>=16){++v->dropped;continue;}
        unsigned fixed=id>=8 && id<=12;
        int sector=fixed?g->players[g->local_player].entity.sector:ssa_map_sector(&g->map,cue->point.x,cue->point.y);
        if(sector<0 || (unsigned)sector>=g->map.sector_count){++v->dropped;continue;}
        SsaCoopParticle *p=&v->particles[v->count];memset(p,0,sizeof *p);
        p->id=id;p->entity.type=g->particle_rules.type[id];p->entity.sector=(int16_t)sector;
        p->entity.body.x=cue->point.x;p->entity.body.y=cue->point.y;p->entity.body.z=cue->point.z;
        p->entity.body.flags=(uint16_t)(fixed?0x2020:0x20);
        /* Projectile bursts occur before the actor animation phase. Weapon
         * hits, muzzle flashes and post-tick respawns start on frame zero. */
        unsigned ticks=id==4 || id==7 || id>=13;
        if(ssa_actor_animation_set(&p->animation,g->particle_rules.animation[id],g->particle_rules.period[id])!=1 ||
           ssa_actor_animation_step(&p->animation,&g->actor_animations,p->entity.body.flags,ticks)!=1){
            ++v->dropped;continue;
        }
        ++v->count;
    }
}
static void visuals_tick(SsaNativeGame *g,const SsaCoopEffectSounds *batch,const SsaCoopDamageSounds *damage,
                         const SsaCoopMoveCommand *cmd,unsigned requested,uint32_t serial){
    SsaCoopVisuals *v=&g->coop_visuals;
    unsigned next=0,slot=g->local_player;
    const SsaPlayerSpawn *player=&g->players[slot];
    /* The native particle controller retires an already completed animation
     * before the next animation pass. Preserve creation order for depth ties. */
    for(unsigned i=0;i<v->count;++i){
        SsaCoopParticle *p=&v->particles[i];
        if(p->animation.done)continue;
        if(ssa_actor_animation_step(&p->animation,&g->actor_animations,p->entity.body.flags,1)!=1){++v->dropped;continue;}
        if(next!=i)v->particles[next]=*p;
        ++next;
    }
    v->count=next;visuals_emit(g,batch);
    if(v->notice_ticks)--v->notice_ticks;
    if(batch->notice && ssa_hud_notice_set(&g->hud_notice,&g->hud,batch->notice,0,batch->notice_y,0)==1)
        v->notice_ticks=120;
    if(g->hud_health_flash)--g->hud_health_flash;
    if(player->inventory.health<g->hud_health_before)g->hud_health_flash=40;
    g->hud_health_before=player->inventory.health;
    for(unsigned i=2;i<10;++i){
        if(g->hud_ammo_flash[i])--g->hud_ammo_flash[i];
        if(player->inventory.ammo[i]<g->hud_ammo_before[i])g->hud_ammo_flash[i]=40;
        g->hud_ammo_before[i]=player->inventory.ammo[i];
    }
    if(g->hud_weapon_ticks)--g->hud_weapon_ticks;
    if(g->gameplay.weapon.requested!=requested)g->hud_weapon_ticks=180;
    if((cmd[slot].controls_enabled && (cmd[slot].fire_held || cmd[slot].fire_pressed)) ||
       serial!=g->weapon.shot_serial || player->inventory.health<=0)g->hud_weapon_ticks=0;
    for(unsigned i=0;i<damage->count;++i)if(damage->cues[i].player==slot){
        uint32_t value=damage->cues[i].value;
        if(value>16)v->flash=value;
        else if(!v->flash)v->flash=9;
    }
    if(g->coop_original)(void)ssa_palette_effect_step(&g->palette_effect,&v->flash,player->motion.movement.flags);
    else (void)ssa_palette_effect_custom_step(&g->preview_effect,&g->palette_effect,&v->flash,player->motion.movement.flags);
}
