static unsigned original_u16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
int ssa_coop_original_queue(void *v,unsigned id){
    SsaNativeGame *g=v;
    if(!g || g->coop_original!=1 || g->level>=12 || !id || id>g->level_runtime.data.count[g->level] ||
       g->level_runtime.script.updating || g->coop_original_pending_count>=256)return -1;
    if(!g->coop_original_pending_count && g->level_runtime.script.count<5)
        return ssa_level_script_queue(&g->level_runtime.script,&g->level_runtime.data,g->level,id)?0:-1;
    g->coop_original_pending[g->coop_original_pending_count++]=(uint16_t)id;return 0;
}
int ssa_coop_original_valid(const SsaNativeGame *g){
    const SsaLevelRuntime *l=&g->level_runtime;const SsaLevelScript *s=&l->script;
    if(g->coop_original!=1 || !g->coop_entry || g->room_preview || g->arena_mode || g->custom.enabled ||
       g->level>=12 || l->level!=g->level || l->map!=&g->map || l->data.rom!=g->rom || l->data.size!=g->rom_size ||
       l->custom_trigger!=ssa_coop_original_queue || l->custom_context!=g || l->updating || s->updating || s->count>5 ||
       l->movers.map!=&g->map || l->movers.count>25 || l->movers.hazard_count>8 || l->movers.updating ||
       l->switches.map!=&g->map || l->switches.updating || l->switches.count>g->map.line_count ||
       (l->switches.count && !l->switches.entries) || g->coop_original_exit>1 ||
       g->combat.coop_original!=1 || g->plan.dropped_count || !g->coop_projectile_controls || !g->coop_weapon_controls ||
       g->coop_original_pending_count>256 || g->coop_original_rescue>3 ||
       (g->slave_rescue_routes>>g->player_count) || g->slave_rescue_pending>1 || g->slave_rescue_actor>100 ||
       ((!g->coop_original_rescue || g->level!=3) && (g->slave_rescue_routes || g->slave_rescue_pending || g->slave_rescue_actor)))return 0;
    for(unsigned i=0;i<g->coop_original_pending_count;++i)if(!g->coop_original_pending[i] || g->coop_original_pending[i]>l->data.count[g->level])return 0;
    for(unsigned i=0;i<s->count;++i){uint32_t pc=s->pc[i];
        if(pc<0x08000000u || (pc&3) || pc-0x08000000u>g->rom_size || g->rom_size-(pc-0x08000000u)<20)return 0;}
    for(unsigned i=0;i<l->movers.count;++i)if(original_u16(l->movers.records[i])>=g->map.sector_count)return 0;
    for(unsigned i=0;i<l->switches.count;++i)if(l->switches.entries[i].line>=g->map.line_count)return 0;
    return 1;
}
int ssa_coop_original_actors_valid(const SsaNativeGame *g){
    if(!ssa_coop_original_valid(g))return 0;
    for(unsigned slot=0;slot<100;++slot){const SsaScriptActor *a=&g->spawn.actors[slot];
        if(!a->owned)continue;
        if(!g->spawn.pool.occupied[slot] || a->entity.owner!=&g->world || a->activation.entity!=&a->entity ||
           a->activation.updating || a->entity.sector<0 || (unsigned)a->entity.sector>=g->map.sector_count ||
           a->script.type!=a->entity.type || a->group_released>1)return 0;
        if(g->projectiles.active[slot])continue; /* Full projectile validator runs separately. */
        if(a->entity.type==0xcd){if(!ssa_coop_cd_valid(g,slot))return 0;}
        else if(a->entity.type>=0xce && a->entity.type<=0xd8){if(!ssa_coop_melee_valid(g,slot))return 0;}
        else if(a->entity.type!=0xe1 && a->entity.type!=0)return 0;
        if(a->script.trigger && !(a->script.trigger&256) && a->script.trigger>255)return 0;
        SsaActorAnimation state={a->animation,a->animation_display_frame,a->animation_frame,a->animation_counter,a->animation_ticks,a->animation_flags};
        if(ssa_actor_animation_step(&state,&g->actor_animations,a->entity.body.flags,1)<0)return 0;
    }
    return 1;
}
static int original_particle(void *v,const SsaScriptSpawn *spawn,unsigned id,int32_t x,int32_t y,int32_t z){
    (void)spawn;ssa_coop_effect_particle(v,id,x,y,z);return 0;
}
static int original_scripts(SsaNativeGame *g){
    SsaScriptSpawnOps ops={original_particle,NULL,g};SsaSectorMoverOps sound={ssa_coop_mover_sound,g};
    unsigned owned[100];for(unsigned i=0;i<100;++i)owned[i]=g->spawn.actors[i].owned;
    /* Script fallback is canonical slot0, never the viewing player. */
    while(g->coop_original_pending_count && g->level_runtime.script.count<5){
        if(!ssa_level_script_queue(&g->level_runtime.script,&g->level_runtime.data,g->level,g->coop_original_pending[0]))return -1;
        --g->coop_original_pending_count;
        memmove(g->coop_original_pending,g->coop_original_pending+1,g->coop_original_pending_count*sizeof *g->coop_original_pending);
        g->coop_original_pending[g->coop_original_pending_count]=0;
    }
    if(ssa_script_spawn_scripts_step(&g->spawn,1,g->players[0].entity.body.z,&ops,&sound)<0)return -1;
    if(g->level_runtime.script.game_state==3)g->coop_original_exit=1;
    for(unsigned slot=0;slot<100;++slot){
        if(!owned[slot] && g->spawn.actors[slot].owned && g->coop_original_actor_generation[slot]!=UINT32_MAX)
            ++g->coop_original_actor_generation[slot];
        if(!g->game.owned_cd[slot].active)memset(&g->game.owned_cd[slot],0,sizeof g->game.owned_cd[slot]);
        if(!g->enemies.active[slot]){
            memset(&g->enemies.controllers[slot],0,sizeof g->enemies.controllers[slot]);
            memset(&g->enemies.navigation[slot],0,sizeof g->enemies.navigation[slot]);
            memset(&g->enemies.crowd[slot],0,sizeof g->enemies.crowd[slot]);
            memset(&g->enemies.bosses[slot],0,sizeof g->enemies.bosses[slot]);
        }
    }
    /* Native dispatcher bindings point at stable storage even for free slots.
     * Keep those bindings when scripts or weapons reuse a slot later. */
    return 0;
}
