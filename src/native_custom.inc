/* Custom content uses the original actor pool, controllers and pickup contacts.
 * Dormant encounters reserve stable slots and have no collision/render/dispatch. */
static unsigned custom_u16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static void custom_put16(uint8_t *p,unsigned n){p[0]=(uint8_t)n;p[1]=(uint8_t)(n>>8);}
static int custom_trigger(void *context,unsigned id){SsaNativeGame *g=context;SsaCustomLevel *c=&g->custom;
    if(id>=c->switch_count)return -1;
    c->switches_on|=1u<<id;c->unlocked_movers|=c->switches[id].movers;return 0;
}
static int custom_switches_init(SsaNativeGame *g){unsigned i;SsaCustomLevel *c=&g->custom;SsaSwitches *s=&g->level_runtime.switches;
    if(!c->switch_count)return 1;
    s->entries=calloc(c->switch_count,sizeof(*s->entries));if(!s->entries)return 0;s->count=c->switch_count;
    for(i=0;i<c->switch_count;++i){const SsaCustomSwitch *v=&c->switches[i];SsaSwitchEntry *e=&s->entries[i];
        uint8_t *line=g->map.data+g->map.lines+40*v->line;
        e->line=v->line;e->off_texture=(uint8_t)v->off_texture;e->on_texture=(uint8_t)v->on_texture;e->type=2;e->trigger=(uint16_t)i;
        if(custom_u16(line+26)==4)e->flags|=SSA_SWITCH_LOWER_WALL;
        custom_put16(line+36,2);custom_put16(line+38,i);c->controlled_movers|=v->movers;
    }
    g->level_runtime.custom_trigger=custom_trigger;g->level_runtime.custom_context=g;return 1;
}
static void custom_movers_init(SsaNativeGame *g){unsigned i;SsaCustomLevel *c=&g->custom;
    g->level_runtime.movers.count=c->mover_count;
    for(i=0;i<c->event_count;++i)c->controlled_movers|=c->events[i].movers;
    for(i=0;i<c->mover_count;++i){const SsaCustomMover *v=&c->movers[i];uint8_t *r=g->level_runtime.movers.records[i];
        uint8_t *s=g->map.data+g->map.sectors+20*v->sector;
        custom_put16(r,v->sector);custom_put16(r+8,(unsigned)v->lower);custom_put16(r+10,(unsigned)v->upper);
        custom_put16(r+14,v->kind?256:0);c->mover_wait[i]=v->wait;
        if(!v->kind)custom_put16(s+2,(unsigned)v->lower);
    }
}
static void custom_movers_tick(SsaNativeGame *g){unsigned i,k;SsaCustomLevel *c=&g->custom;
    for(i=0;i<c->mover_count;++i){const SsaCustomMover *v=&c->movers[i];uint8_t *r=g->level_runtime.movers.records[i];
        const uint8_t *s=g->map.data+g->map.sectors+20*v->sector;unsigned flags=custom_u16(r+14),open=flags&1;
        int height=(int16_t)custom_u16(s+(v->kind?0:2));unsigned want=open;
        /* Original horizontal physics skips stationary bodies. Refresh custom
         * mover contacts explicitly so a standing passenger rides both ways. */
        for(k=0;k<g->spawn.pool.active_count;++k){unsigned slot=g->spawn.pool.active_slots[k];SsaEntity *e=g->entities.entities[slot];
            if(!e || e->sector!=v->sector)continue;
            if(v->kind){
                if(e->body.z==(int32_t)e->body.floor*65536 && e->body.velocity_z<=0 && !e->body.hover_offset &&
                   ((e->type>=0xc9 && e->type<=0xd8) || e->type==0xe1)){
                    e->body.z=height*65536;
                    for(unsigned player=0;player<(g->coop_entry?g->player_count:1);++player)
                        if(e==&g->players[player].entity)g->players[player].motion.z=e->body.z;
                }
                e->body.floor=(int16_t)height;
            }else e->body.ceiling=(int16_t)height;
        }
        if(v->kind)for(k=0;k<g->static_prop_count;++k){SsaBody *b=&g->static_props[k].entity.body;
            if(g->static_props[k].entity.sector!=v->sector)continue;
            b->z+=(height-b->floor)*65536;b->floor=(int16_t)height;
        }
        if((c->controlled_movers&(1u<<i)) && !(c->unlocked_movers&(1u<<i))){
            want=0;
        }else if(!v->kind && (c->controlled_movers&(1u<<i))){
            want=1; /* A switch-unlocked door stays open; no proximity relock. */
        }else if(v->kind){
            if(height==(open?v->upper:v->lower)){
                if(c->mover_wait[i])--c->mover_wait[i];else{want=!open;c->mover_wait[i]=v->wait;}
            }
        }else{unsigned near=0;
            for(k=0;k<g->spawn.pool.active_count;++k){unsigned slot=g->spawn.pool.active_slots[k];const SsaEntity *e=g->entities.entities[slot];
                int64_t dx,dy;if(!e || !((e->type>=0xc9 && e->type<=0xd8)) || (e->body.flags&0x20) ||
                    (e->type>=0xcd && !(e->body.flags&2)))continue;
                dx=e->body.x/65536-v->x;dy=e->body.y/65536-v->y;
                if(e->sector==v->sector || dx*dx+dy*dy<=(int64_t)v->radius*v->radius){near=1;break;}}
            if(near){want=1;c->mover_wait[i]=v->wait;}
            else if(c->mover_wait[i])--c->mover_wait[i];else want=0;
        }
        if(g->map.sector_tree && !v->kind && open)want=1; /* Imported cells: opened doors stay open. */
        if(want!=open)(void)ssa_sector_movers_command(&g->level_runtime.movers,i,want?SSA_SECTOR_MOVER_OPEN:SSA_SECTOR_MOVER_CLOSE,NULL);
        custom_put16(r+12,v->speed);
    }
}
static int custom_plan(SsaNativeGame *g){
    SsaCustomLevel *c=&g->custom;unsigned i;size_t n=g->plan.object_count;
    SsaSpawnObject *objects;
    if(n+c->count>80)return 0;
    objects=realloc(g->plan.objects,(n+c->count+1)*sizeof(*objects));if(!objects)return 0;
    g->plan.objects=objects;c->first_slot=(unsigned)n;
    for(i=0;i<c->count;++i){const SsaCustomActor *a=&c->actors[i];const SsaSpawnDefinition *d=&g->definitions.thing[a->type];
        SsaSpawnObject *o=&objects[n+i];memset(o,0,sizeof(*o));
        o->entity.body.x=(int32_t)a->x*65536;o->entity.body.y=(int32_t)a->y*65536;
        o->entity.type=d->type;o->variant=(uint8_t)d->variant;o->facing=(uint8_t)((a->heading>>8)+128);
        o->animation=d->animation;o->animation_ticks=(uint8_t)d->animation_ticks;
        o->entity.leaf=o->entity.sector=-1;o->entity.cell=SIZE_MAX;
    }
    g->plan.object_count=n+c->count;return 1;
}
static void custom_hide(SsaNativeGame *g){unsigned i;
    for(i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];
        /* Bit20 suppresses contacts, not drawing (static props also use it).
         * Keep the original render-hide bit80 until the encounter is armed.
         * Type0 prevents the original timer from clearing bit80 prematurely. */
        a->entity.type=0;a->entity.body.flags=0xa0;a->script.flags=0xa0;}
}
static int custom_loadout(SsaNativeGame *g){unsigned i,player;SsaCustomLevel *c=&g->custom;
    for(i=2;i<10;++i)if(c->ammo[i]>(unsigned)g->inventory_rules.ammo_capacity[i])return 0;
    for(player=0;player<g->player_count;++player){SsaInventory *v=&g->players[player].inventory;
    v->weapons=c->weapons;v->health=(int16_t)c->health;v->stat_c4=(int16_t)c->armor;v->stat_c6=0;
    for(i=0;i<10;++i)v->ammo[i]=(int16_t)c->ammo[i];
    v->pending_count=0;if(g->coop_entry)g->players[player].entity_health=v->health;}return 1;
}
static void custom_teleports_tick(SsaNativeGame *g){
    SsaCustomLevel *c=&g->custom;SsaPlayerSpawn *p=&g->players[0];unsigned i;
    if(c->teleport_cooldown){--c->teleport_cooldown;return;}
    for(i=0;i<c->teleport_count;++i){const SsaCustomTeleport *t=&c->teleports[i];int sector,floor;SsaBody before;
        if(p->entity.sector!=t->sector)continue;
        sector=ssa_map_sector(&g->map,t->x*65536,t->y*65536);if(sector<0)return;
        floor=(int16_t)custom_u16(g->map.data+g->map.sectors+20*sector);
        before=p->entity.body;
        if(ssa_world_remove(&g->world,&p->entity)!=1)return;
        p->entity.body.x=t->x*65536;p->entity.body.y=t->y*65536;p->entity.body.z=floor*65536;
        p->entity.body.floor=(int16_t)floor;p->entity.body.ceiling=(int16_t)custom_u16(g->map.data+g->map.sectors+20*sector+2);
        p->entity.body.velocity_z=0;
        if(ssa_world_insert(&g->world,&p->entity)!=1){p->entity.body=before;(void)ssa_world_insert(&g->world,&p->entity);return;}
        p->motion.x=p->entity.body.x;p->motion.y=p->entity.body.y;p->motion.z=p->entity.body.z;
        p->motion.velocity_z=p->motion.movement.velocity_x=p->motion.movement.velocity_y=0;
        p->motion.movement.heading=t->heading;p->motion.facing=(uint8_t)(t->heading>>8);
        c->teleport_cooldown=30;return;
    }
}
static int custom_region_entered(const SsaNativeGame *g,const SsaCustomEvent *v){
    unsigned count=g->coop_entry?g->player_count:1;
    for(unsigned i=0;i<count;++i){const SsaPlayerSpawn *p=&g->players[i];
        int x=p->entity.body.x/65536,y=p->entity.body.y/65536;
        if(g->coop_entry && (!p->active || p->inventory.health<=0 || p->entity.owner!=&g->world))continue;
        if(x>=v->min_x && x<=v->max_x && y>=v->min_y && y<=v->max_y)return 1;
    }
    return 0;
}
static void custom_events_tick(SsaNativeGame *g){
    SsaCustomLevel *c=&g->custom;unsigned i;
    for(i=0;i<c->event_count;++i){const SsaCustomEvent *v=&c->events[i];uint64_t bit=UINT64_C(1)<<i;
        if(c->events_fired&bit)continue;
        if(!c->event_armed[i]){
            if((c->switches_on&v->switches)!=v->switches || (c->events_fired&v->all_events)!=v->all_events ||
               (v->any_events && !(c->events_fired&v->any_events)) ||
               (v->region && !custom_region_entered(g,v)))continue;
            c->event_armed[i]=c->ticks;
        }
        if(c->ticks-c->event_armed[i]>=v->delay){c->events_fired|=bit;c->unlocked_movers|=v->movers;}
    }
}
/* The ordinary single-player teleport above retains its original policy. Team
 * arrivals additionally require a free destination; no telefrag or actor damage
 * is introduced. Query and explicit player cylinders precede unlinking. */
static int coop_teleport(SsaNativeGame *g,unsigned slot,const SsaCustomTeleport *t){
    SsaPlayerSpawn *p=&g->players[slot];SsaEntity probe=p->entity;SsaBody before;
    int x=t->x*65536,y=t->y*65536,sector=ssa_map_sector(&g->map,x,y),floor,clear;
    if(sector<0)return -1;
    floor=(int16_t)custom_u16(g->map.data+g->map.sectors+20*sector);
    probe.body.x=x;probe.body.y=y;probe.body.z=floor*65536;
    probe.body.floor=(int16_t)floor;probe.body.ceiling=(int16_t)custom_u16(g->map.data+g->map.sectors+20*sector+2);
    for(unsigned i=0;i<g->player_count;++i)if(i!=slot){const SsaEntity *e=&g->players[i].entity;
        int64_t dx=(int64_t)x-e->body.x,dy=(int64_t)y-e->body.y,r=(int64_t)p->entity.radius+e->radius;
        if(e->owner==&g->world && !(e->body.flags&0x20) &&
           probe.body.z<(int64_t)e->body.z+e->body.height && (int64_t)probe.body.z+probe.body.height>e->body.z &&
           dx>-r && dx<r && dy>-r && dy<r && dx*dx+dy*dy<r*r)return 0;
    }
    clear=ssa_world_query(&g->world,&probe,x,y);if(clear!=1)return clear;
    before=p->entity.body;
    if(ssa_world_remove(&g->world,&p->entity)!=1)return -1;
    p->entity.body.x=x;p->entity.body.y=y;p->entity.body.z=probe.body.z;
    p->entity.body.floor=(int16_t)floor;p->entity.body.ceiling=(int16_t)custom_u16(g->map.data+g->map.sectors+20*sector+2);
    p->entity.body.velocity_z=0;
    if(ssa_world_insert(&g->world,&p->entity)!=1){p->entity.body=before;(void)ssa_world_insert(&g->world,&p->entity);return -1;}
    p->motion.x=x;p->motion.y=y;p->motion.z=probe.body.z;
    p->motion.velocity_z=p->motion.movement.velocity_x=p->motion.movement.velocity_y=0;
    p->motion.movement.heading=t->heading;p->motion.facing=(uint8_t)(t->heading>>8);
    g->coop_teleport_cooldowns[slot]=30;return 1;
}
static int custom_boss_summon(void *context,unsigned slot,unsigned script){
    SsaNativeGame *g=context;SsaCustomLevel *c=&g->custom;
    if(!c->boss_actor || c->boss_actor>c->count || slot!=c->first_slot+c->boss_actor-1 ||
       g->spawn.game.boss_phase>1)return -1;
    unsigned type=g->definitions.thing[c->actors[c->boss_actor-1].type].type;
    if(type<0xd7 || type>0xd8 || script!=g->enemies.boss_rules.scripts[type-0xd7][g->spawn.game.boss_phase])return -1;
    c->boss_armed|=1u<<g->spawn.game.boss_phase;return 0;
}
static unsigned custom_boss_remaining(const SsaCustomLevel *c,unsigned phase){
    unsigned count=0;
    for(unsigned i=0;i<c->count;++i)if((c->boss_members[phase]&(UINT64_C(1)<<i)) && !c->defeated[i])++count;
    return count;
}
static void custom_boss_refresh(SsaNativeGame *g){
    SsaCustomLevel *c=&g->custom;if(!c->boss_actor)return;
    unsigned kind=g->definitions.thing[c->actors[c->boss_actor-1].type].type-0xd7;
    for(unsigned phase=0;phase<2;++phase)
        g->level_runtime.script.alive[g->enemies.boss_rules.groups[kind][phase]]=(uint8_t)custom_boss_remaining(c,phase);
}
static int custom_boss_allowed(const SsaCustomLevel *c,unsigned actor){
    for(unsigned phase=0;phase<2;++phase)
        if((c->boss_members[phase]&(UINT64_C(1)<<actor)) && !(c->boss_armed&(1u<<phase)))return 0;
    return 1;
}
int ssa_coop_boss_valid(const SsaNativeGame *g){
    const SsaCustomLevel *c=&g->custom;
    if(!c->boss_actor)return !c->boss_members[0] && !c->boss_members[1] && !c->boss_armed &&
        !g->enemies.boss_script && !g->enemies.boss_context;
    uint64_t members=c->boss_members[0]|c->boss_members[1];unsigned bosses=0;
    if(c->count>64 || c->boss_actor>c->count || !c->boss_members[0] || !c->boss_members[1] ||
       (c->boss_members[0]&c->boss_members[1]) || (c->count<64 && (members>>c->count)) || c->boss_armed>3 ||
       g->enemies.boss_rules.loaded!=1 || g->spawn.game.boss_phase>1 || g->combat.boss_projectile_immunity!=1 ||
       g->enemies.boss_script!=custom_boss_summon || g->enemies.boss_context!=g)return 0;
    for(unsigned i=0;i<c->count;++i){unsigned type=c->actors[i].type;
        if(type==14 || type==15){++bosses;if(c->boss_actor!=i+1)return 0;}
        if((members&(UINT64_C(1)<<i)) && (type<5 || type>16 || type==14 || type==15 ||
           ((!custom_boss_allowed(c,i)) && (c->activated[i] || c->armed_at[i]))))return 0;
    }
    if(bosses!=1)return 0;
    unsigned kind=c->actors[c->boss_actor-1].type==15?0:1;
    if(g->enemies.boss_rules.groups[kind][0]==g->enemies.boss_rules.groups[kind][1])return 0;
    for(unsigned phase=0;phase<2;++phase)
        if(g->level_runtime.script.alive[g->enemies.boss_rules.groups[kind][phase]]!=custom_boss_remaining(c,phase))return 0;
    if(g->coop_actor_retired[c->boss_actor-1])return !g->spawn.game.boss;
    const SsaScriptActor *a=&g->spawn.actors[c->first_slot+c->boss_actor-1];
    if(g->spawn.game.boss && (g->spawn.game.boss!=&a->entity || !a->owned || !c->activated[c->boss_actor-1]))return 0;
    if(a->owned && a->activation.state && a->activation.state<7 && g->spawn.game.boss!=&a->entity)return 0;
    return 1;
}
int ssa_coop_controls_tick(SsaNativeGame *g){
    SsaCustomLevel *c=&g->custom;
    if(!g->coop_entry || !g->game.updating || (g->frame_game.flags&1))return -1;
    ++c->ticks;
    for(unsigned slot=0;slot<g->player_count;++slot){
        if(g->coop_player_lifecycle && g->players[slot].inventory.health<=0)continue;
        if(g->coop_teleport_cooldowns[slot]){--g->coop_teleport_cooldowns[slot];continue;}
        for(unsigned i=0;i<c->teleport_count;++i)if(g->players[slot].entity.sector==c->teleports[i].sector){
            if(coop_teleport(g,slot,&c->teleports[i])<0)return -1;
            break;
        }
    }
    custom_events_tick(g);custom_movers_tick(g);
    /* Match native campaign encounter progress, independent of player credit.
     * Observe deaths at the start of this phase, once per authored slot; a death
     * later in this tick can arm dependants on the next active tick. */
    unsigned kills=0;
    for(unsigned i=0;i<c->count;++i)if(c->actors[i].type<=16 && c->activated[i]){
        const SsaScriptActor *a=&g->spawn.actors[c->first_slot+i];
        if(!a->owned || a->entity.type!=g->definitions.thing[c->actors[i].type].type ||
           (a->activation.state && a->activation.health<=0))c->defeated[i]=1;
        kills+=c->defeated[i];
    }
    custom_boss_refresh(g);
    /* Existing kill/event/switch/delay semantics apply; any living teammate may
     * arm a sector. This is a shared encounter count, not a new reward rule. */
    for(unsigned i=0;i<c->count;++i){SsaCustomActor *v=&c->actors[i];
        if(c->activated[i]){
            /* Native Ankh completion is observed at the next control phase,
             * after actual shared pickup removal, never merely proximity. */
            if(v->type==48 && (g->coop_actor_retired[i] || !g->spawn.actors[c->first_slot+i].owned))c->ankh_collected=1;
            continue;
        }
        if(!custom_boss_allowed(c,i))continue;
        unsigned sector=v->sector==65535;
        for(unsigned j=0;!sector && j<g->player_count;++j)
            sector=g->players[j].active && g->players[j].inventory.health>0 && g->players[j].entity.sector==v->sector;
        if(!c->armed_at[i] && kills>=v->kills && sector && (!c->actor_event[i] || (c->events_fired&(UINT64_C(1)<<(c->actor_event[i]-1)))) &&
           (!c->actor_switch[i] || (c->switches_on&(1u<<(c->actor_switch[i]-1)))))c->armed_at[i]=c->ticks;
        if(!c->armed_at[i] || c->ticks-c->armed_at[i]<v->delay)continue;
        SsaScriptActor *a=&g->spawn.actors[c->first_slot+i];
        /* Preserve the existing campaign enemy spawn-clearance rule for every
         * living teammate. Waiting retains the already-armed delay. */
        if(v->type<=16){unsigned blocked=0;
            for(unsigned j=0;j<g->player_count && !blocked;++j){const SsaPlayerSpawn *p=&g->players[j];
                if(!p->active || p->inventory.health<=0)continue;
                int64_t dx=(int64_t)a->entity.body.x-p->entity.body.x,dy=(int64_t)a->entity.body.y-p->entity.body.y;
                blocked=dx> -128*65536 && dx<128*65536 && dy> -128*65536 && dy<128*65536 &&
                    dx*dx+dy*dy<INT64_C(128)*128*65536*65536;
            }
            if(blocked)continue;
        }
        a->entity.type=a->script.type;a->entity.body.flags=a->script.flags=0;c->activated[i]=1;
    }
    return 0;
}
static void custom_tick(SsaNativeGame *g){
    SsaCustomLevel *c=&g->custom;unsigned i,kills=0;
    /* POLL runs even while paused; custom delays and movers use active ticks. */
    if((g->frame_game.flags&1u) || g->finished || g->players[0].inventory.health<=0)return;
    ++c->ticks;
    custom_teleports_tick(g);
    custom_events_tick(g);
    custom_movers_tick(g);
    /* Encounter progress counts defeated authored enemies, including Prion
     * infighting/suicides. Credit statistics must not lock a campaign exit. */
    for(i=0;i<c->count;++i)if(c->actors[i].type<=16 && c->activated[i]){
        SsaScriptActor *a=&g->spawn.actors[c->first_slot+i];
        if(!a->owned || a->entity.type!=g->definitions.thing[c->actors[i].type].type ||
           (a->activation.state && a->activation.health<=0))c->defeated[i]=1;
        kills+=c->defeated[i];
    }
    custom_boss_refresh(g);
    for(i=0;i<c->count;++i){SsaCustomActor *source=&c->actors[i];unsigned slot=c->first_slot+i;SsaScriptActor *a=&g->spawn.actors[slot];
        if(!c->activated[i]){
            if(!custom_boss_allowed(c,i))continue;
            if(!c->armed_at[i] && (!c->actor_event[i] || (c->events_fired&(UINT64_C(1)<<(c->actor_event[i]-1)))) && (!c->actor_switch[i] || (c->switches_on&(1u<<(c->actor_switch[i]-1)))) &&
               kills>=source->kills && (source->sector==65535 || source->sector==g->players[0].entity.sector))c->armed_at[i]=c->ticks;
            if(!c->armed_at[i] || c->ticks-c->armed_at[i]<source->delay)continue;
            if(source->type<=16){int64_t dx=(int64_t)a->entity.body.x-g->players[0].entity.body.x;
                int64_t dy=(int64_t)a->entity.body.y-g->players[0].entity.body.y;
                if(dx> -128*65536 && dx<128*65536 && dy> -128*65536 && dy<128*65536 &&
                   dx*dx+dy*dy<INT64_C(128)*128*65536*65536)continue;}
            a->entity.type=a->script.type;a->entity.body.flags=a->script.flags=0;
            c->activated[i]=1;
        }else if(source->type==48 && (!a->owned || a->entity.type!=0xe1 || a->animation!=0x3f))c->ankh_collected=1;
    }
}
