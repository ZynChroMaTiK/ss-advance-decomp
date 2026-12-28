/* Respawn preserves current weapons/ammo, never shared world or entry snapshots. */
int ssa_coop_session_lifecycle_start(SsaCoopSession *s,uint32_t generation,uint32_t tick){
    if(!idle(s) || s->status!=SSA_COOP_SESSION_ACTIVE || s->game->error_line ||
       generation!=s->generation || tick!=s->game->frame_game.counter || tick)return -1;
    if(s->player_lifecycle)return 1;
    if(generation==UINT32_MAX || !entry_ready(s->game) || !ssa_coop_weapons_valid(s->game,1,s->game->coop_weapon_attacks))return -1;
    for(unsigned i=0;i<s->game->player_count;++i)if(!ssa_coop_lifecycle_valid(s->game,i))return -1;
    s->player_lifecycle=s->game->coop_player_lifecycle=1;++s->generation;return 1;
}
typedef struct RespawnContext {SsaNativeGame *game;SsaSpawnMarker marker;} RespawnContext;
static int respawn_marker(void *v,SsaPlayerLifecycle *l,SsaPlayerLifecycleGame *g,SsaSpawnMarker *out)
{RespawnContext *c=v;(void)l;(void)g;*out=c->marker;return 0;}
static int respawn_event(void *v,SsaPlayerLifecycle *l,SsaPlayerLifecycleGame *rules,enum SsaPlayerLifecycleEvent kind,
                          int32_t a,int32_t b,int32_t c,int32_t d){
    SsaNativeGame *g=((RespawnContext *)v)->game;unsigned i=l->player->entity.player_index;(void)rules;(void)c;(void)d;
    if(kind==SSA_LIFECYCLE_UNLINK)return ssa_world_remove(&g->world,&l->player->entity)==1?0:-1;
    if(kind==SSA_LIFECYCLE_INSERT)return ssa_world_insert(&g->world,&l->player->entity)==1?0:-1;
    if(kind==SSA_LIFECYCLE_EFFECT){if(a!=5)return -1;ssa_coop_effect_particle(g,(unsigned)a,b,c,d);return 0;}
    if(kind==SSA_LIFECYCLE_ANIMATION){l->player->animation=(uint16_t)a;l->player->animation_ticks=(uint8_t)b;
        return ssa_actor_animation_set(ssa_native_player_animation(g,i),(uint16_t)a,(uint16_t)b)==1?0:-1;}
    if(kind==SSA_LIFECYCLE_WEAPON_ANIMATION)return ssa_weapon_runtime_respawn(ssa_native_player_weapon(g,i),(uint16_t)a,(uint16_t)b);
    return -1;
}
static int respawn_clear(SsaNativeGame *g,unsigned slot,const SsaSpawnMarker *m,int *floor_out){
    int32_t x=(int32_t)m->x*65536,y=(int32_t)m->y*65536;int sector=ssa_map_sector(&g->map,x,y);
    if(sector<0 || (unsigned)sector>=g->map.sector_count)return -1;
    const uint8_t *p=g->map.data+g->map.sectors+20*sector;
    int floor=(int16_t)(p[0]|(unsigned)p[1]<<8),ceiling=(int16_t)(p[2]|(unsigned)p[3]<<8);
    if(ceiling-floor<100)return 0;
    SsaEntity probe=g->players[slot].entity;probe.body.x=x;probe.body.y=y;probe.body.z=floor*65536;
    probe.body.floor=(int16_t)floor;probe.body.ceiling=(int16_t)ceiling;probe.body.height=100*65536;probe.radius=32*65536;probe.body.flags=0x18;
    for(unsigned i=0;i<g->player_count;++i)if(i!=slot && g->players[i].inventory.health>0){const SsaEntity *e=&g->players[i].entity;
        int64_t dx=(int64_t)x-e->body.x,dy=(int64_t)y-e->body.y,r=(int64_t)probe.radius+e->radius;
        if(probe.body.z<(int64_t)e->body.z+e->body.height && (int64_t)probe.body.z+probe.body.height>e->body.z &&
           dx>-r && dx<r && dy>-r && dy<r && dx*dx+dy*dy<r*r)return 0;}
    /* Query destination only. The native query can execute item contacts; disable
     * both callbacks while inspecting a value-only probe, then restore them. */
    SsaWorld *w=&g->world;int (*execute)(void *,const SsaEntity *,SsaEntity *)=w->execute_special;
    void (*observe)(void *,const SsaEntity *,const SsaEntity *)=w->observe_special;
    w->execute_special=NULL;w->observe_special=NULL;int clear=ssa_world_query(w,&probe,x,y);
    w->execute_special=execute;w->observe_special=observe;*floor_out=floor;return clear;
}
#include "coop_original_respawn.inc"
int ssa_coop_session_respawn(SsaCoopSession *s,uint32_t generation,uint32_t tick,unsigned slot){
    if(!idle(s) || !s->player_lifecycle || s->status!=SSA_COOP_SESSION_ACTIVE ||
       generation!=s->generation || generation==UINT32_MAX || tick!=s->game->frame_game.counter || slot>=s->game->player_count || s->game->error_line)return -1;
    SsaNativeGame *g=s->game;SsaPlayerGameplay *gp=ssa_native_player_gameplay(g,slot);SsaPlayerRuntime *r=ssa_native_player_runtime(g,slot);SsaPlayerSpawn *p=&g->players[slot];
    if(p->inventory.health>0)return -1;
    if((g->frame_game.flags&1) || gp->lifecycle.death_ticks<301)return 0;
    unsigned living=0;for(unsigned i=0;i<g->player_count;++i)living+=g->players[i].inventory.health>0;
    if(!living)return 0;
    SsaCoopMoveCommand commands[SSA_MAX_PLAYERS]={0};uint16_t flags=g->frame_game.flags;g->frame_game.flags|=1;
    int ready=ssa_coop_preview_traverse(g,tick,commands,g->player_count);g->frame_game.flags=flags;
    if(ready!=0 || !ssa_coop_weapons_valid(g,1,g->coop_weapon_attacks))return -1;
    SsaInventory inventory=p->inventory;unsigned selected=gp->weapon.requested;
    if(!(inventory.weapons&1) || (inventory.weapons&~1023u) || inventory.pending_count>10)return -1;
    for(unsigned j=0;j<10;++j)if(inventory.ammo[j]<0)return -1;
    if(selected<1 || selected>10 || !(inventory.weapons&(1u<<(selected-1))) || inventory.ammo[selected-1]<=0){
        selected=1;for(unsigned j=1;j<=10;++j)if((inventory.weapons&(1u<<(j-1))) && inventory.ammo[j-1]>0)selected=j;}
    if(!(inventory.weapons&(1u<<(selected-1))) || inventory.ammo[selected-1]<=0)return -1;
    SsaWeaponControl settled={0};settled.current=settled.requested=(uint16_t)selected;
    unsigned pending=inventory.pending_count;
    for(unsigned j=0;j<pending;++j){settled.flags=0;if(ssa_weapon_update_pc(&inventory,&settled,&g->inventory_rules,1)<0)return -1;}
    selected=settled.requested;if(selected<1 || selected>10 || !(inventory.weapons&(1u<<(selected-1))) || inventory.ammo[selected-1]<=0)return -1;
    inventory.health=(int16_t)ssa_balance_health(g->damage.alternate_balance,ssa_combat_difficulty(&g->damage));inventory.stat_c4=inventory.stat_c6=0;inventory.pending_count=0;memset(inventory.pending_weapons,0,sizeof inventory.pending_weapons);
    RespawnContext context={g,s->preview.starts[s->map][slot]};int floor;
    s->busy=1;int clear=g->coop_original?original_respawn_select(g,slot,&context.marker,&floor):respawn_clear(g,slot,&context.marker,&floor);
    if(clear!=1){s->busy=0;return clear;}
    SsaCoopEffectSounds effects={0};effects.impact=s->effect_impact;g->coop_effect_sounds=&effects;
    SsaPlayerLifecycleGame rules={0};rules.ticks=1;rules.player_count=(uint8_t)g->player_count;rules.local_player=(uint8_t)slot;
    SsaPlayerLifecycleOps ops={respawn_event,respawn_marker,&context};p->entity.body.floor=(int16_t)floor;
    if(ssa_player_respawn(&gp->lifecycle,&rules,&ops)<0)goto failed;
    p->inventory=inventory;p->entity_health=p->inventory.health;g->balance_regen[slot]=0;
    SsaWeaponRuntime *w=ssa_native_player_weapon(g,slot);SsaWeaponProgress saved={0};
    saved.current=selected;saved.requested=(uint16_t)selected;saved.weapons=inventory.weapons;memcpy(saved.ammo,inventory.ammo,sizeof saved.ammo);
    if(ssa_weapon_progress_restore(&p->inventory,&gp->weapon,&w->object,&saved)!=1)goto failed;
    /* The previous life's final fire sample is not an input for the new life.
     * Clear it with the attack-admission bit below, before passive validation. */
    w->controller.held=w->controller.pressed=0;
    p->motion.movement.weapon_flags=gp->weapon.flags;r->frame.animation_state=0;r->contact_impulse=0;
    memset(&r->camera_frame,0,sizeof r->camera_frame);r->camera.eye_z=p->entity.body.z+p->vertical.eye_offset;r->frame.eye_z=r->camera.eye_z;
    r->jump.was_down=1;r->pitch=0;r->free_aim=0;g->coop_teleport_cooldowns[slot]=0;
    g->coop_weapon_attacks&=~(1u<<slot);g->coop_weapon_controls=1;g->death_facing[slot]=p->motion.facing;
    if(slot==g->local_player)g->player_death_facing=p->motion.facing;
    if(!ssa_view_pose_pitch(&r->view,&p->entity.body,&r->camera,p->motion.movement.heading,0,&g->math,&r->view_collision,&r->pose))goto failed;
    g->coop_effect_sounds=NULL;++s->generation;
    visuals_emit(g,&effects);
    if(slot==g->local_player){
        g->hud_health_before=p->inventory.health;g->hud_health_flash=0;
        g->coop_visuals.notice_ticks=0;
    }
    effect_sounds_tick(s,&effects);s->busy=0;return 1;
failed:g->coop_effect_sounds=NULL;g->error_line=__LINE__;s->status=SSA_COOP_SESSION_FAILED;s->busy=0;return -1;
}
