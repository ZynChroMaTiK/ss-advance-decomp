#define SSA_COOP_SELECTION_MAIN ssa_selection_baseline_unused
#include "test_coop_selection.c"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop rockets line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned cases,steps,shots,guards,reused,teams,retries,self_hits,full_cases,swaps,reuse_steps;
static SsaWeaponRuntime *wr(SsaNativeGame *g,unsigned i){return i==g->local_player?&g->weapon:&g->remote_weapons[i];}
static unsigned live(SsaNativeGame *g){unsigned n=0;for(unsigned i=0;i<100;++i)n+=g->projectiles.active[i];return n;}
static uint32_t rocket_state(SsaNativeGame *g){uint32_t h=state(g);
    bytes(&h,&g->coop_projectile_controls,sizeof g->coop_projectile_controls);bytes(&h,g->coop_actor_retired,sizeof g->coop_actor_retired);
    bytes(&h,&g->spawn.pool,sizeof g->spawn.pool);bytes(&h,g->projectiles.active,sizeof g->projectiles.active);
    bytes(&h,g->damage.enemy_hits,sizeof g->damage.enemy_hits);bytes(&h,g->damage.enemy_kills,sizeof g->damage.enemy_kills);
    bytes(&h,&g->score,sizeof g->score);bytes(&h,g->weapon_game.shots,sizeof g->weapon_game.shots);
    for(unsigned i=0;i<100;++i)if(g->projectiles.active[i]){SsaProjectile *p=&g->projectiles.projectiles[i];SsaScriptActor *a=&g->spawn.actors[i];
        bytes(&h,&a->entity.body,sizeof a->entity.body);bytes(&h,&p->speed,sizeof p->speed);bytes(&h,&p->timer,sizeof p->timer);
        bytes(&h,&p->owner,sizeof p->owner);bytes(&h,&p->state,sizeof p->state);bytes(&h,&a->animation_display_frame,sizeof a->animation_display_frame);
        bytes(&h,&p->health,sizeof p->health);bytes(&h,&a->activation.health,sizeof a->activation.health);
    }return h;
}
static void reject(SsaNativeGame *g,SsaCoopMoveCommand *cmd){uint32_t h=rocket_state(g);
    CHECK(ssa_coop_preview_traverse(g,g->frame_game.counter,cmd,g->player_count)==-1 && !g->error_line && h==rocket_state(g));++guards;}
/* Independent full single-player scheduler; presentation alone is quiet, so
 * particles cannot alter the shared pool ordering being compared. */
static int quiet_weapon(void *v,const SsaWeaponRuntime *r,SsaWeaponEvent *e){
    (void)v;(void)r;CHECK(e->kind==SSA_WEAPON_PARTICLE || e->kind==SSA_WEAPON_SOUND_PLAY || e->kind==SSA_WEAPON_SOUND_STOP);e->result=0;return 0;}
static int quiet_particle(void *v,const SsaProjectileRuntime *r,unsigned id,int32_t x,int32_t y,int32_t z){
    (void)v;(void)r;(void)x;(void)y;(void)z;CHECK(id==4);return 0;}
static void lane(SsaNativeGame *g,int offset){
    if(g->custom.actors[0].type!=7)return;
    SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];
    if(a->owned && a->entity.type==0xd0 && a->activation.state && a->activation.health>0){
        CHECK(ssa_world_remove(&g->world,&a->entity)==1);a->entity.body.x=(offset+1536)*65536;a->entity.body.y=(offset+640)*65536;CHECK(ssa_world_insert(&g->world,&a->entity)==1);}
}
static void compare_weapon_path(SsaNativeGame *g,SsaNativeGame *s,unsigned weapon_id){
    SsaWeaponRuntime *a=wr(g,1),*b=&s->weapon;
    CHECK(!memcmp(&g->players[1].inventory,&s->players[0].inventory,sizeof(SsaInventory)));
    CHECK(a->shot_serial==b->shot_serial && !memcmp(a->hits,b->hits,sizeof a->hits));
    CHECK(a->player->weapon.current==b->player->weapon.current && a->player->weapon.requested==b->player->weapon.requested);
    CHECK((a->player->weapon.flags&~0x20000u)==(b->player->weapon.flags&~0x20000u));
    CHECK(a->object.animation==b->object.animation && a->object.frame_index==b->object.frame_index && a->object.elapsed==b->object.elapsed && a->object.done==b->object.done);
    CHECK(g->score==s->score && !memcmp(g->weapon_game.shots,s->weapon_game.shots,sizeof g->weapon_game.shots));
    CHECK(!memcmp(g->damage.enemy_hits,s->damage.enemy_hits,sizeof g->damage.enemy_hits) && !memcmp(g->damage.enemy_kills,s->damage.enemy_kills,sizeof g->damage.enemy_kills));
    CHECK(live(g)==live(s));
    unsigned j=0;for(unsigned i=0;i<g->spawn.pool.active_count;++i){unsigned slot=g->spawn.pool.active_slots[i];if(!g->projectiles.active[slot])continue;
        while(j<s->spawn.pool.active_count && !s->projectiles.active[s->spawn.pool.active_slots[j]])++j;
        CHECK(j<s->spawn.pool.active_count);
        unsigned other=s->spawn.pool.active_slots[j++];SsaProjectile *p=&g->projectiles.projectiles[slot],*q=&s->projectiles.projectiles[other];
        if(memcmp(&p->entity->body,&q->entity->body,sizeof(SsaBody)) || p->state!=q->state || p->timer!=q->timer || p->speed!=q->speed)
            fprintf(stderr,"frame%u id%u slot%u/%u xy%d,%d/%d,%d z%d/%d vx%d/%d vy%d/%d vz%d/%d timer%u/%u hp%d/%d flags%x/%x\n",g->frame_game.counter,weapon_id,slot,other,p->entity->body.x,p->entity->body.y,q->entity->body.x,q->entity->body.y,p->entity->body.z,q->entity->body.z,p->entity->body.velocity_x,q->entity->body.velocity_x,p->entity->body.velocity_y,q->entity->body.velocity_y,p->entity->body.velocity_z,q->entity->body.velocity_z,p->timer,q->timer,p->health,q->health,p->entity->body.flags,q->entity->body.flags);
        CHECK(!memcmp(&p->entity->body,&q->entity->body,sizeof(SsaBody)) && p->state==q->state && p->timer==q->timer && p->speed==q->speed);
        if(weapon_id==9){CHECK(!p->owner && !q->owner && p->weapon==9 && q->weapon==9 && g->combat.coop_strike_casters[slot]==2);
            unsigned target=0;for(unsigned k=0;k<g->custom.count;++k)
                if(p->source==&g->spawn.actors[g->custom.first_slot+k].entity && q->source==&s->spawn.actors[s->custom.first_slot+k].entity)target=1;
            CHECK(target && g->projectiles.time_strike_phase[slot]==s->projectiles.time_strike_phase[other] && g->projectiles.time_strike_tick_phase[slot]==s->projectiles.time_strike_tick_phase[other]);
        }else if(weapon_id==7){
            CHECK(!p->weapon && !q->weapon && p->entity->type==q->entity->type && !g->combat.coop_strike_casters[slot]);
            if(p->entity->type==0x69)CHECK(p->owner==2 && q->owner==1 && p->source==&g->players[1].entity && q->source==&s->players[0].entity);
            else{unsigned target=0;CHECK(p->entity->type==0xe2 && !p->owner && !q->owner);
                for(unsigned k=0;k<g->custom.count;++k)if(p->source==&g->spawn.actors[g->custom.first_slot+k].entity && q->source==&s->spawn.actors[s->custom.first_slot+k].entity)target=1;
                CHECK(target);}
        }else CHECK(p->owner==2 && p->source==&g->players[1].entity && p->weapon==weapon_id && q->owner==1);
        CHECK(g->spawn.actors[slot].animation_display_frame==s->spawn.actors[other].animation_display_frame);
    }
    CHECK(g->custom.defeated[0]==s->custom.defeated[0] && g->custom.ankh_collected==s->custom.ankh_collected);
    CHECK(!g->error_line && !g->sound_serial);
}
static void teammate_cases(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned count,int offset){
    for(unsigned observer=0;observer<count;++observer)for(unsigned friendly=0;friendly<2;++friendly){
        SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,0,observer,rom,rn,NULL)==1);
        CHECK(ssa_coop_session_friendly_fire_set(session,1,0,friendly)==1);
        SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(session,&info)==1);SsaNativeGame *g=ssa_coop_session_game(session);
        place(g,0,offset+1536,offset+256,0);place(g,1,offset+1536,offset+448,0);
        for(unsigned i=2;i<count;++i)place(g,i,offset+128+(int)(i-2)*128,offset+800,0);
        g->players[1].inventory.health=g->players[1].entity_health=10;
        SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<count;++i)cmd[i].controls_enabled=1;cmd[0].weapon=6;
        unsigned exploded=0;
        for(unsigned tick=0;tick<150;++tick){cmd[0].fire_held=tick==40;cmd[0].fire_pressed=tick==40;
            unsigned before=live(g);int result=ssa_coop_session_step(session,info.generation,tick,cmd,count);cmd[0].weapon=0;
            if(before && !live(g)){
                CHECK(g->players[0].inventory.health>0 && g->players[0].inventory.health<123 && !g->score);++self_hits;
                CHECK(result==(friendly?SSA_COOP_TRAVERSE_FATAL:1));
                CHECK(g->players[1].inventory.health==(friendly?0:10));exploded=1;
                if(friendly){CHECK(ssa_coop_session_info(session,&info)==1);uint32_t h=rocket_state(g);
                    CHECK(ssa_coop_session_step(session,info.generation,info.tick,cmd,count)==-1 && rocket_state(g)==h);
                    CHECK(ssa_coop_session_retry(session,info.generation,info.tick,NULL)==1);g=ssa_coop_session_game(session);
                    CHECK(!g->coop_projectile_controls && !g->coop_weapon_attacks && !live(g) && !g->coop_actor_retired[0] && !wr(g,0)->shot_serial && g->combat.coop_friendly_fire==1);++retries;
                }break;
            }CHECK(result==1);
        }
        CHECK(exploded && ssa_coop_session_close(&session)==1);++teams;
    }
}
/* Capacity stress uses real firing. Freeze/relocate projectile bodies after
 * each tick; hold cannon fuses here only to reach100 simultaneous live shots.
 * Natural cannon expiry is tested separately by test_weapon_fixes.c. */
static void park_rockets(SsaNativeGame *g,int offset){
    unsigned rank=0;
    for(unsigned i=0;i<g->spawn.pool.active_count;++i){unsigned slot=g->spawn.pool.active_slots[i];
        if(!g->projectiles.active[slot])continue;
        SsaEntity *e=&g->spawn.actors[slot].entity;
        /* Sized rockets have68-unit diameter; keep parked rows disjoint. */
        CHECK(ssa_world_remove(&g->world,e)==1);e->body.x=(offset+2304+(int)(rank%10)*128)*65536;e->body.y=(offset+64+(int)(rank/10)*80)*65536;++rank;
        e->body.z=256*65536;e->body.velocity_x=e->body.velocity_y=e->body.velocity_z=0;CHECK(ssa_world_insert(&g->world,e)==1);
        if(e->type==0x67){
            g->projectiles.projectiles[slot].timer=0;
            g->spawn.actors[slot].activation.timer=g->spawn.actors[slot].script.timer=0;
        }
    }
}
static void capacity_case(SsaNativeGame *g,const SsaCoopPreview *c,const uint8_t *rom,size_t rn,int offset,unsigned weapon_id){
    CHECK(ssa_coop_preview_build_entry(c,0,0,g,rom,rn)==1);g->damage.god_mode=1;
    SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i){
        place(g,i,offset+128+(int)i*128,offset+128,0);cmd[i].controls_enabled=1;cmd[i].weapon=weapon_id;
    }
    unsigned tick=0;
    for(;tick<3000 && g->spawn.pool.active_count<100;++tick){
        for(unsigned i=0;i<c->player_count;++i){g->players[i].inventory.ammo[weapon_id-1]=10;cmd[i].fire_held=tick>=40;cmd[i].fire_pressed=tick==40;}
        int result=ssa_coop_preview_traverse(g,tick,cmd,c->player_count);if(result!=1)fprintf(stderr,"capacity tick%u error%u count%u\n",tick,g->error_line,g->spawn.pool.active_count);CHECK(result==1);
        for(unsigned i=0;i<c->player_count;++i)cmd[i].weapon=0;
        park_rockets(g,offset);
    }
    CHECK(g->spawn.pool.active_count==100);uint32_t total=g->weapon_game.shots[weapon_id-1];int16_t ammo[16];
    for(unsigned i=0;i<c->player_count;++i)ammo[i]=g->players[i].inventory.ammo[weapon_id-1];
    for(unsigned j=0;j<90;++j,++tick){CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1 && g->spawn.pool.active_count==100 && g->weapon_game.shots[weapon_id-1]==total);
        for(unsigned i=0;i<c->player_count;++i)CHECK(g->players[i].inventory.ammo[weapon_id-1]==ammo[i]);
        park_rockets(g,offset);
    }
    /* Native swap-last removal skips that swapped-in projectile this tick. */
    unsigned first=100,last=g->spawn.pool.active_slots[99];for(unsigned i=0;i<100;++i)if(g->projectiles.active[g->spawn.pool.active_slots[i]]){first=g->spawn.pool.active_slots[i];break;}
    CHECK(first<100 && first!=last && g->projectiles.active[last]);
    for(unsigned i=0;i<c->player_count;++i)cmd[i].fire_held=0;
    g->projectiles.projectiles[first].speed=0;g->spawn.actors[last].entity.body.velocity_x=65536;
    int32_t x=g->spawn.actors[last].entity.body.x;CHECK(ssa_coop_preview_traverse(g,tick++,cmd,c->player_count)==1);
    CHECK(g->spawn.actors[last].entity.body.x==x);CHECK(ssa_coop_preview_traverse(g,tick++,cmd,c->player_count)==1);
    CHECK(g->spawn.actors[last].entity.body.x==x+65536);++swaps;
    /* Released capacity admits a new genuine shot without poisoning entry. */
    unsigned resumed=0;for(unsigned j=0;j<100 && !resumed;++j,++tick){
        for(unsigned i=0;i<c->player_count;++i){cmd[i].fire_held=1;cmd[i].fire_pressed=j==0;}
        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);park_rockets(g,offset);resumed=g->weapon_game.shots[weapon_id-1]>total;
    }CHECK(resumed);++full_cases;ssa_native_game_free(g);
}
#ifndef SSA_COOP_ROCKETS_MAIN
#define SSA_COOP_ROCKETS_MAIN main
#endif
int SSA_COOP_ROCKETS_MAIN(int argc,PathChar **argv){size_t rn,n;CHECK(argc==5);uint8_t *rom=readfile(argv[1],&rn);
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g)),*s=calloc(1,sizeof(*s));SsaPcRenderer renderer={0};
    CHECK(c && g && s && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);int offset=c->starts[0][0].x-128;
        for(unsigned map=0;map<2;++map){uint32_t agreed[720];
            for(unsigned observer=0;observer<c->player_count;++observer){
                CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1 && ssa_native_game_init_room(s,rom,rn,c->campaign.maps[map],c->campaign.map_sizes[map])==1);
                SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
                place(g,1,offset+1536,offset+256,0);place(s,0,offset+1536,offset+256,0);
                ssa_pc_input_runtime_focus(&s->input_runtime,1);ssa_pc_input_runtime_enable(&s->input_runtime,1);
                s->weapon_ops.event=quiet_weapon;s->projectiles.particle_rules=NULL;s->projectile_ops.particle=quiet_particle;
                CHECK(ssa_native_game_select_weapon(s,6)==1);
                unsigned reuse=0,tested=0,rendered=0;
                for(unsigned tick=0;tick<720;++tick){unsigned fire=tick>=40 && tick<600;
                    cmd[1].weapon=tick?0:6;cmd[1].fire_pressed=fire && !cmd[1].fire_held;cmd[1].fire_held=fire;
                    cmd[1].keys=tick<2?0x40:0;CHECK(ssa_pc_input_runtime_key(&s->input_runtime,'W',tick<2,0)==1);
                    CHECK(ssa_pc_input_runtime_button(&s->input_runtime,1,fire)==1);
                    lane(g,offset);lane(s,offset);
                    g->players[1].inventory.health=g->players[1].entity_health=123;s->players[0].inventory.health=s->players[0].entity_health=123;
                    if(tick==40){CHECK(!g->coop_projectile_controls);g->frame_game.flags|=1;uint32_t h=rocket_state(g);
                        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && rocket_state(g)==h && !g->coop_projectile_controls);g->frame_game.flags&=~1u;}
                    if(!tested && live(g)){tested=1;unsigned slot=100;for(unsigned k=0;k<100;++k)if(g->projectiles.active[k])slot=k;CHECK(slot<100);
                        SsaProjectile *p=&g->projectiles.projectiles[slot];uint8_t owner=p->owner;p->owner=0;reject(g,cmd);p->owner=owner;
                        p->weapon=7;reject(g,cmd);p->weapon=6;
                        SsaEntity *source=p->source;p->source=NULL;reject(g,cmd);p->source=source;
                        g->coop_projectile_controls=2;reject(g,cmd);g->coop_projectile_controls=1;
                        uint32_t *hits=g->projectiles.hit_counts[c->player_count-1];g->projectiles.hit_counts[c->player_count-1]=NULL;reject(g,cmd);g->projectiles.hit_counts[c->player_count-1]=hits;
                        uint16_t pos=g->spawn.pool.positions[slot];g->spawn.pool.positions[slot]=100;reject(g,cmd);g->spawn.pool.positions[slot]=pos;
                        g->projectiles.active[slot]=2;reject(g,cmd);g->projectiles.active[slot]=1;
                        g->spawn.actors[slot].entity.type=0x67;reject(g,cmd);g->spawn.actors[slot].entity.type=0x65;
                        cmd[c->player_count-1].fire_pressed=2;reject(g,cmd);cmd[c->player_count-1].fire_pressed=0;
                        uint32_t h=rocket_state(g);g->frame_game.flags|=1;uint32_t paused=rocket_state(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && rocket_state(g)==paused);g->frame_game.flags&=~1u;CHECK(rocket_state(g)==h);
                    }
                    int result=ssa_coop_preview_traverse(g,tick,cmd,c->player_count);if(result!=1)fprintf(stderr,"map%u observer%u tick%u result%d error%u live%u\n",map,observer,tick,result,g->error_line,live(g));
                    CHECK(result==1 && ssa_native_game_tick(s)==1);compare_weapon_path(g,s,6);++steps;
                    if(g->projectiles.active[g->custom.first_slot]){CHECK(g->coop_actor_retired[0]);reuse=1;}
                    uint32_t h=rocket_state(g);if(observer)CHECK(h==agreed[tick]);else agreed[tick]=h;
                    if((!rendered && live(g)) || tick==719){rendered=1;CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                        renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                        CHECK(rocket_state(g)==h);}
                }
                if(!(g->coop_projectile_controls && wr(g,1)->shot_serial && !live(g) && tested && rendered))
                    fprintf(stderr,"rocket completion players%u map%u observer%u controls%u shots%u live%u reuse%u tested%u rendered%u\n",c->player_count,map,observer,g->coop_projectile_controls,wr(g,1)->shot_serial,live(g),reuse,tested,rendered);
                CHECK(g->coop_projectile_controls && wr(g,1)->shot_serial && !live(g) && tested && rendered);
                if(map)CHECK(g->custom.defeated[0] && g->score==2000 && wr(g,1)->hits[5]);else CHECK(g->custom.ankh_collected && !g->score);
                /* Larger sprites can impact early enough to keep reusing the
                 * same free slot. Preserve the720-tick flight/completion checks
                 * above, then test authored-slot reuse with a separately parked
                 * volley, as in the cannon capacity fixture. Compare every
                 * additional step with the independent solo scheduler. */
                for(unsigned tick=720;!reuse && tick<6000;++tick){
                    CHECK(g->coop_actor_retired[0]);park_rockets(g,offset);park_rockets(s,offset);
                    g->players[1].inventory.health=g->players[1].entity_health=123;
                    s->players[0].inventory.health=s->players[0].entity_health=123;
                    g->players[1].inventory.ammo[5]=s->players[0].inventory.ammo[5]=25;
                    cmd[1].weapon=0;cmd[1].fire_held=1;cmd[1].fire_pressed=tick==720;
                    CHECK(ssa_pc_input_runtime_button(&s->input_runtime,1,1)==1);
                    CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1 && ssa_native_game_tick(s)==1);
                    compare_weapon_path(g,s,6);++reuse_steps;
                    reuse=g->projectiles.active[g->custom.first_slot]!=0;
                }
                CHECK(reuse);reused+=reuse;shots+=wr(g,1)->shot_serial;
                cmd[1].weapon=11;cmd[1].fire_held=1;reject(g,cmd);
                ssa_native_game_free(g);ssa_native_game_free(s);++cases;
            }
        }
        teammate_cases(data,n,rom,rn,c->player_count,offset);capacity_case(g,c,rom,rn,offset,6);
        ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(s);free(g);free(c);free(rom);
    printf("PASS co-op rockets: %u observer/map cases, %u single-player baseline steps, %u shots, %u guards, %u authored-slot reuse cases, %u teammate cases, %u self hits, %u fatal retries, %u full pools, %u swap removals; original65 flight/impact, shared kills/Ankh, Original/Software/Vulkan\n",cases,steps,shots,guards,reused,teams,self_hits,retries,full_cases,swaps);return 0;
}
