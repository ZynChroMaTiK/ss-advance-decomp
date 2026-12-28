#define SSA_COOP_ROCKETS_MAIN ssa_rocket_baseline_unused
#include "test_coop_rockets.c"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop cannon line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned cannon_cases,cannon_steps,cannon_shots,cannon_reuses,bounces,rolling,penetrations,policy_cases,fatal_retries;
static unsigned projectile_contacts;
static int no_effect(void *v,const SsaCombatRuntime *r,const SsaCombatDamageTarget *t,SsaCombatDamageEvent e,uint32_t a,uint32_t b){
    (void)v;(void)r;(void)t;(void)e;(void)a;(void)b;return -1;
}
static void contacts(SsaNativeGame *g,const SsaCoopPreview *c,const uint8_t *rom,size_t rn,int offset){
    for(unsigned id=6;id<=10;id+=4){
        CHECK(ssa_coop_preview_build_entry(c,0,0,g,rom,rn)==1);
        SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i){cmd[i].controls_enabled=1;place(g,i,offset+128+(int)i*128,offset+128,0);}
        cmd[0].weapon=10;cmd[1].weapon=id;unsigned tick=0;
        for(;tick<100 && live(g)<2;++tick){cmd[0].fire_held=cmd[1].fire_held=tick==40;cmd[0].fire_pressed=cmd[1].fire_pressed=tick==40;
            CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);cmd[0].weapon=cmd[1].weapon=0;park_rockets(g,offset);}
        CHECK(live(g)==2);cmd[0].fire_held=cmd[1].fire_held=cmd[0].fire_pressed=cmd[1].fire_pressed=0;
        CHECK(ssa_coop_preview_traverse(g,tick++,cmd,c->player_count)==1); /* Both controllers initialized. */
        unsigned owned[2]={100,100};for(unsigned i=0;i<100;++i)if(g->projectiles.active[i]){unsigned owner=g->projectiles.projectiles[i].owner;CHECK(owner==1 || owner==2);owned[owner-1]=i;}
        CHECK(owned[0]<100 && owned[1]<100);unsigned source=id==6?owned[0]:owned[1],target=id==6?owned[1]:owned[0];
        SsaEntity *a=&g->spawn.actors[source].entity,*b=&g->spawn.actors[target].entity;
        const SsaCombatRuntimeOps ops={no_effect,NULL};uint32_t unchanged=rocket_state(g);
        CHECK(ssa_combat_runtime_damage(&g->combat,b,&g->players[0].entity,NULL,1,&ops)==-1 && rocket_state(g)==unchanged);++guards;
        if(id==6){CHECK(ssa_combat_runtime_damage(&g->combat,a,b,&g->players[1].entity,1,&ops)==-1 && rocket_state(g)==unchanged);++guards;}
        CHECK(ssa_world_remove(&g->world,a)==1);a->body.x=b->body.x-64*65536;a->body.y=b->body.y;a->body.z=b->body.z;a->body.velocity_x=64*65536;a->body.velocity_y=a->body.velocity_z=0;CHECK(ssa_world_insert(&g->world,a)==1);
        unsigned owner=g->projectiles.projectiles[source].owner;uint32_t hits=wr(g,owner-1)->hits[9];
        CHECK(ssa_coop_preview_traverse(g,tick++,cmd,c->player_count)==1);
        CHECK(g->projectiles.active[source] && g->projectiles.active[target] && !g->spawn.actors[target].activation.health && !g->score && wr(g,owner-1)->hits[9]==hits+1);
        if(id==10){CHECK(g->projectiles.projectiles[target].health==160); /* Target already stepped this batch. */
            park_rockets(g,offset);CHECK(ssa_coop_preview_traverse(g,tick++,cmd,c->player_count)==1 && !g->projectiles.projectiles[target].health);}
        ++projectile_contacts;ssa_native_game_free(g);
    }
}
static void policy(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned count,int offset){
    for(unsigned observer=0;observer<count;++observer)for(unsigned friendly=0;friendly<2;++friendly){
        SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,0,observer,rom,rn,NULL)==1);
        CHECK(ssa_coop_session_friendly_fire_set(session,1,0,friendly)==1);SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(session,&info)==1);
        SsaNativeGame *g=ssa_coop_session_game(session);place(g,0,offset+1536,offset+256,0);place(g,1,offset+1536,offset+448,0);
        for(unsigned i=2;i<count;++i)place(g,i,offset+128+(int)(i-2)*64,offset+800,0);
        g->players[1].inventory.health=g->players[1].entity_health=10;
        SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<count;++i)cmd[i].controls_enabled=1;cmd[0].weapon=10;
        unsigned finished=0;
        for(unsigned tick=0;tick<180;++tick){cmd[0].fire_held=tick==40;cmd[0].fire_pressed=tick==40;
            unsigned before=live(g);int result=ssa_coop_session_step(session,info.generation,tick,cmd,count);cmd[0].weapon=0;
            if(friendly && result==SSA_COOP_TRAVERSE_FATAL){CHECK(!g->players[1].inventory.health && g->players[0].inventory.health==123 && live(g) && !g->score);
                CHECK(ssa_coop_session_info(session,&info)==1);uint32_t h=rocket_state(g);
                CHECK(ssa_coop_session_step(session,info.generation,info.tick,cmd,count)==-1 && rocket_state(g)==h);
                CHECK(ssa_coop_session_retry(session,info.generation,info.tick,NULL)==1);g=ssa_coop_session_game(session);
                CHECK(!g->coop_projectile_controls && !live(g) && !g->coop_weapon_attacks && g->combat.coop_friendly_fire==1);++fatal_retries;finished=1;break;
            }
            CHECK(result==1);
            if(!friendly){CHECK(g->players[1].inventory.health==10);
                if(before && !live(g)){CHECK(g->players[0].inventory.health>0 && g->players[0].inventory.health<123 && !g->score);finished=1;break;}}
        }
        CHECK(finished && ssa_coop_session_close(&session)==1);++policy_cases;
    }
}
int main(int argc,PathChar **argv){size_t rn,n;CHECK(argc==5);uint8_t *rom=readfile(argv[1],&rn);
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g)),*s=calloc(1,sizeof(*s));SsaPcRenderer renderer={0};
    CHECK(c && g && s && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);int offset=c->starts[0][0].x-128;
        for(unsigned map=0;map<2;++map){uint32_t agreed[720];
            for(unsigned observer=0;observer<c->player_count;++observer){
                CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1 && ssa_native_game_init_room(s,rom,rn,c->campaign.maps[map],c->campaign.map_sizes[map])==1);
                SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i){cmd[i].controls_enabled=1;if(i!=1)place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
                place(g,1,offset+1536,offset+256,0);place(s,0,offset+1536,offset+256,0);
                ssa_pc_input_runtime_focus(&s->input_runtime,1);ssa_pc_input_runtime_enable(&s->input_runtime,1);
                s->weapon_ops.event=quiet_weapon;s->projectiles.particle_rules=NULL;s->projectile_ops.particle=quiet_particle;
                CHECK(ssa_native_game_select_weapon(s,10)==1);unsigned reuse=0,tested=0,rendered=0;
                for(unsigned tick=0;tick<720;++tick){unsigned fire=(tick>=40 && tick<160) || (tick>=400 && tick<520);
                    cmd[1].weapon=tick?0:10;cmd[1].fire_pressed=fire && !cmd[1].fire_held;cmd[1].fire_held=fire;
                    cmd[1].keys=tick<2?0x40:0;CHECK(ssa_pc_input_runtime_key(&s->input_runtime,'W',tick<2,0)==1);CHECK(ssa_pc_input_runtime_button(&s->input_runtime,1,fire)==1);
                    lane(g,offset);lane(s,offset);g->players[1].inventory.health=g->players[1].entity_health=123;s->players[0].inventory.health=s->players[0].entity_health=123;
                    /* Original runtime accepts incoming penetration credit. The
                     * oracle supplies its single shooter's identity explicitly. */
                    s->damage.credit_player=1;s->damage.shot_hit_count=&s->weapon.hits[9];
                    if(!tested && live(g)){tested=1;unsigned slot=100;for(unsigned k=0;k<100;++k)if(g->projectiles.active[k])slot=k;CHECK(slot<100);
                        SsaProjectile *p=&g->projectiles.projectiles[slot];p->weapon=7;reject(g,cmd);p->weapon=10;
                        SsaEntity *source=p->source;p->source=NULL;reject(g,cmd);p->source=source;
                        g->projectiles.rolling_cannonballs=0;reject(g,cmd);g->projectiles.rolling_cannonballs=1;
                        unsigned cap=(unsigned)g->projectiles.bounce.ray.traversal.capacity;g->projectiles.bounce.ray.traversal.capacity=0;reject(g,cmd);g->projectiles.bounce.ray.traversal.capacity=cap;
                        unsigned pending=wr(g,1)->fire_pending_weapon;wr(g,1)->fire_pending_weapon=7;reject(g,cmd);wr(g,1)->fire_pending_weapon=pending;
                        if(!map){p->entity->body.z=p->entity->body.floor*65536;p->entity->body.velocity_z=-65536;
                            for(unsigned k=0;k<100;++k)if(s->projectiles.active[k]){s->spawn.actors[k].entity.body.z=s->spawn.actors[k].entity.body.floor*65536;s->spawn.actors[k].entity.body.velocity_z=-65536;}}
                        uint32_t h=rocket_state(g);g->frame_game.flags|=1;uint32_t paused=rocket_state(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && rocket_state(g)==paused);g->frame_game.flags&=~1u;CHECK(rocket_state(g)==h);
                    }
                    SsaBody before[100];uint8_t active[100];int16_t hp[100];memcpy(active,g->projectiles.active,sizeof active);
                    for(unsigned k=0;k<100;++k){before[k]=g->spawn.actors[k].entity.body;hp[k]=g->spawn.actors[k].activation.health;}
                    int result=ssa_coop_preview_traverse(g,tick,cmd,c->player_count);if(result!=1)fprintf(stderr,"map%u obs%u tick%u result%d error%u live%u\n",map,observer,tick,result,g->error_line,live(g));
                    CHECK(result==1 && ssa_native_game_tick(s)==1);compare_weapon_path(g,s,10);++cannon_steps;
                    for(unsigned k=0;k<100;++k)if(active[k] && g->projectiles.active[k]){SsaBody *b=&g->spawn.actors[k].entity.body;
                        if((int64_t)before[k].velocity_y*b->velocity_y<0 || (int64_t)before[k].velocity_x*b->velocity_x<0)++bounces;
                        if(b->z==b->floor*65536 && (b->x!=before[k].x || b->y!=before[k].y))++rolling;
                        if(hp[k]>g->spawn.actors[k].activation.health)++penetrations;
                    }
                    if(g->projectiles.active[g->custom.first_slot]){CHECK(g->coop_actor_retired[0]);reuse=1;}
                    uint32_t h=rocket_state(g);if(observer)CHECK(h==agreed[tick]);else agreed[tick]=h;
                    if((!rendered && tested && live(g)) || tick==719){rendered=1;CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                        renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                        CHECK(rocket_state(g)==h);}
                }
                /* With finite fuses, ordinary flight may repeatedly reuse a
                 * different freed projectile slot. Retain a subsequent volley
                 * to exercise the retired authored slot explicitly, comparing
                 * every extra step against the same single-player scheduler. */
                for(unsigned tick=720;!reuse && tick<6000;++tick){
                    CHECK(g->coop_actor_retired[0] && s->coop_actor_retired[0]==0);
                    park_rockets(g,offset);park_rockets(s,offset);
                    lane(g,offset);lane(s,offset);
                    g->players[1].inventory.health=g->players[1].entity_health=123;s->players[0].inventory.health=123;
                    g->players[1].inventory.ammo[9]=s->players[0].inventory.ammo[9]=10;
                    cmd[1].weapon=0;cmd[1].fire_held=1;cmd[1].fire_pressed=tick==720;
                    CHECK(ssa_pc_input_runtime_button(&s->input_runtime,1,1)==1);
                    s->damage.credit_player=1;s->damage.shot_hit_count=&s->weapon.hits[9];
                    CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1 && ssa_native_game_tick(s)==1);
                    compare_weapon_path(g,s,10);++cannon_steps;
                    reuse=g->projectiles.active[g->custom.first_slot]!=0;
                }
                CHECK(g->coop_projectile_controls && wr(g,1)->shot_serial && reuse && tested && rendered);cannon_reuses+=reuse;cannon_shots+=wr(g,1)->shot_serial;
                if(map)CHECK(g->custom.defeated[0] && g->score==2000 && wr(g,1)->hits[9]);else CHECK(g->custom.ankh_collected && !g->score);
                cmd[1].weapon=11;cmd[1].fire_held=1;reject(g,cmd);ssa_native_game_free(g);ssa_native_game_free(s);++cannon_cases;
            }
        }
        policy(data,n,rom,rn,c->player_count,offset);capacity_case(g,c,rom,rn,offset,10);contacts(g,c,rom,rn,offset);ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    CHECK(bounces && rolling && penetrations);ssa_pc_renderer_free(&renderer);free(s);free(g);free(c);free(rom);
    printf("PASS co-op cannon: %u observer/map cases, %u single-player baseline steps, %u shots, %u guards, %u reused slots, %u bounces, %u rolling steps, %u penetration steps, %u teammate cases, %u fatal retries, %u full pools, %u swap removals, %u projectile contacts\n",cannon_cases,cannon_steps,cannon_shots,guards,cannon_reuses,bounces,rolling,penetrations,policy_cases,fatal_retries,full_cases,swaps,projectile_contacts);return 0;
}
