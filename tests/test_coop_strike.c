#define SSA_COOP_ROCKETS_MAIN ssa_rocket_baseline_unused
#include "test_coop_rockets.c"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop strike line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned strike_cases,strike_steps,strike_shots,falls,landings,empty_cases,policy_cases,fatal_retries;
static unsigned simultaneous_cases,strike_full;
static unsigned live_retries,retry_cancels;
typedef struct StrikeCancel {unsigned calls,stop;} StrikeCancel;
static int cancel_strike(void *v){StrikeCancel *c=v;return ++c->calls!=c->stop;}
static int strike_event(void *v,const SsaWeaponRuntime *r,SsaWeaponEvent *e){
    if(e->kind==SSA_WEAPON_REQUEST){CHECK((uint32_t)e->args[0]==0x40000009u);e->result=0;return 0;}
    return quiet_weapon(v,r,e);
}
static int strike_particle(void *v,const SsaProjectileRuntime *r,unsigned id,int32_t x,int32_t y,int32_t z){
    (void)v;(void)r;(void)x;(void)y;(void)z;CHECK(id==7);return 0;
}
static void targets(SsaNativeGame *g){
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];
        if(a->owned && a->entity.type>=0xcd && a->entity.type<=0xd8 && a->activation.health>0){
            CHECK(ssa_world_remove(&g->world,&a->entity)==1);a->entity.body.x=g->custom.actors[i].x*65536;a->entity.body.y=g->custom.actors[i].y*65536;
            CHECK(ssa_world_insert(&g->world,&a->entity)==1);
        }
    }
}
static uint32_t strike_state(SsaNativeGame *g){uint32_t h=rocket_state(g);
    bytes(&h,g->combat.coop_strike_casters,sizeof g->combat.coop_strike_casters);
    bytes(&h,g->projectiles.time_strike_phase,sizeof g->projectiles.time_strike_phase);
    bytes(&h,g->projectiles.time_strike_tick_phase,sizeof g->projectiles.time_strike_tick_phase);return h;
}
static void deny(SsaNativeGame *g,SsaCoopMoveCommand *cmd){uint32_t h=strike_state(g);reject(g,cmd);CHECK(h==strike_state(g));}
static void simultaneous(SsaNativeGame *g,const SsaCoopPreview *c,const uint8_t *rom,size_t rn,int offset){
    CHECK(ssa_coop_preview_build_entry(c,1,0,g,rom,rn)==1);g->damage.god_mode=1;
    SsaCoopMoveCommand cmd[16]={0};unsigned seen=0;
    for(unsigned tick=0;tick<240;++tick){targets(g);
        for(unsigned i=0;i<c->player_count;++i){unsigned heading=i*65536/c->player_count;int32_t sine,cosine;ssa_sincos(&g->math,(uint16_t)heading,&sine,&cosine);
            place(g,i,offset+1536-(int)((int64_t)sine*340/65536),offset+640-(int)((int64_t)cosine*340/65536),heading);
            cmd[i].controls_enabled=1;cmd[i].weapon=tick?0:9;cmd[i].fire_held=cmd[i].fire_pressed=tick==40;}
        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);
        if(live(g)==c->player_count){unsigned mask=0;for(unsigned i=0;i<100;++i)if(g->projectiles.active[i]){
            CHECK(g->projectiles.projectiles[i].entity->type==0xe3 && !g->projectiles.projectiles[i].owner);
            unsigned caster=g->combat.coop_strike_casters[i];CHECK(caster && caster<=c->player_count);mask|=1u<<(caster-1);
        }CHECK(mask==(1u<<c->player_count)-1);seen=1;}
    }
    if(!seen || live(g) || g->weapon_game.shots[8]!=c->player_count || g->score || !g->custom.defeated[0])fprintf(stderr,"sim count%u seen%u live%u shots%u score%u defeated%u\n",c->player_count,seen,live(g),g->weapon_game.shots[8],g->score,g->custom.defeated[0]);
    CHECK(seen && !live(g) && g->weapon_game.shots[8]==c->player_count && !g->score && g->custom.defeated[0]);
    for(unsigned i=0;i<c->player_count;++i)CHECK(!wr(g,i)->hits[8] && g->players[i].inventory.ammo[8]==9);
    for(unsigned i=0;i<100;++i)CHECK(!g->combat.coop_strike_casters[i]);
    ++simultaneous_cases;ssa_native_game_free(g);
}
static void live_retry(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned count,int offset){
    SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,1,0,rom,rn,NULL)==1);
    SsaNativeGame *g=ssa_coop_session_game(session);SsaCoopMoveCommand cmd[16]={0};unsigned tick=0;
    for(unsigned i=0;i<count;++i){cmd[i].controls_enabled=1;place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
    place(g,0,offset+1536,offset+256,0);cmd[0].weapon=9;
    for(;tick<100 && !live(g);++tick){targets(g);cmd[0].fire_held=cmd[0].fire_pressed=tick==40;
        CHECK(ssa_coop_session_step(session,1,tick,cmd,count)==1);cmd[0].weapon=0;}
    CHECK(live(g)==1);cmd[0].fire_held=cmd[0].fire_pressed=0;
    place(g,0,offset+128,offset+128,0);g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;
    CHECK(ssa_coop_session_step(session,1,tick,cmd,count)==SSA_COOP_TRAVERSE_FATAL && live(g)==1);
    SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(session,&info)==1);uint32_t h=strike_state(g);
    for(unsigned stop=1;stop<=2;++stop){StrikeCancel c={0,stop};SsaLoadControl control={cancel_strike,&c};
        CHECK(ssa_coop_session_retry(session,info.generation,info.tick,&control)==-1 && c.calls==stop && ssa_coop_session_game(session)==g && strike_state(g)==h);++retry_cancels;}
    CHECK(ssa_coop_session_retry(session,info.generation,info.tick,NULL)==1);g=ssa_coop_session_game(session);
    CHECK(!live(g) && !g->coop_projectile_controls && !g->coop_weapon_attacks && g->players[0].inventory.ammo[8]==10);
    for(unsigned i=0;i<100;++i)CHECK(!g->combat.coop_strike_casters[i] && !g->projectiles.time_strike_phase[i] && !g->projectiles.time_strike_tick_phase[i]);
    CHECK(ssa_coop_session_step(session,info.generation,info.tick,cmd,count)==-1 && ssa_coop_session_close(&session)==1);++live_retries;
}
static void park_full(SsaNativeGame *g,int offset){
    for(unsigned slot=0;slot<100;++slot)if(g->projectiles.active[slot]){SsaEntity *e=&g->spawn.actors[slot].entity;
        CHECK(e->type==0x65 && ssa_world_remove(&g->world,e)==1);
        e->body.x=(offset+128+(int)(slot%10)*128)*65536;e->body.y=(offset+64+(int)(slot/10)*64)*65536;
        e->body.z=256*65536;e->body.velocity_x=e->body.velocity_y=e->body.velocity_z=0;CHECK(ssa_world_insert(&g->world,e)==1);
    }
}
static void full_pool(SsaNativeGame *g,const SsaCoopPreview *c,const uint8_t *rom,size_t rn,int offset){
    CHECK(ssa_coop_preview_build_entry(c,1,0,g,rom,rn)==1);g->damage.god_mode=1;
    SsaCoopMoveCommand cmd[16]={0};unsigned tick=0;
    for(;tick<3000 && g->spawn.pool.active_count<100;++tick){targets(g);
        for(unsigned i=0;i<c->player_count;++i){place(g,i,offset+3456+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);
            g->players[i].inventory.ammo[5]=25;cmd[i].controls_enabled=1;cmd[i].weapon=tick?0:6;cmd[i].fire_held=tick>=40;cmd[i].fire_pressed=tick==40;}
        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);park_full(g,offset);
    }
    if(g->spawn.pool.active_count!=100 || g->spawn.actors[g->custom.first_slot].activation.health<=0)fprintf(stderr,"full players%u tick%u pool%u target%d shots%u live%u\n",c->player_count,tick,g->spawn.pool.active_count,g->spawn.actors[g->custom.first_slot].activation.health,g->weapon_game.shots[5],live(g));
    CHECK(g->spawn.pool.active_count==100 && g->spawn.actors[g->custom.first_slot].activation.health>0);
    unsigned started=tick,old_live=live(g);uint32_t score=g->score;
    for(unsigned j=0;j<100;++j,++tick){targets(g);place(g,0,offset+1536,offset+256,0);
        for(unsigned i=0;i<c->player_count;++i){cmd[i].fire_held=cmd[i].fire_pressed=0;cmd[i].weapon=0;}
        cmd[0].weapon=j==0?9:0;cmd[0].fire_held=cmd[0].fire_pressed=j==40;
        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);park_full(g,offset);
    }
    CHECK(tick==started+100 && g->weapon_game.shots[8]==1 && g->players[0].inventory.ammo[8]==9 && g->score==score && live(g)==old_live && g->spawn.pool.active_count==100);
    CHECK(g->spawn.actors[g->custom.first_slot].entity.body.flags&0x800);
    for(unsigned i=0;i<100;++i)CHECK(!g->combat.coop_strike_casters[i]);
    /* Explicit test release uses the native lifetime API, never pool surgery. */
    unsigned slot=0;while(!g->projectiles.active[slot])++slot;CHECK(ssa_projectile_runtime_release(&g->projectiles,slot)==0);
    unsigned resumed=0,attempted=0;for(unsigned j=0;j<100 && !resumed;++j,++tick){targets(g);
        unsigned ready=!attempted && !(wr(g,0)->player->weapon.flags&0x1400) && wr(g,0)->object.y==0x5000;
        cmd[0].fire_held=cmd[0].fire_pressed=ready;if(ready)attempted=1;
        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);
        for(unsigned i=0;i<100;++i)if(g->projectiles.active[i] && g->spawn.actors[i].entity.type==0xe3){CHECK(g->combat.coop_strike_casters[i]==1);resumed=1;}
        if(!resumed)park_full(g,offset);
    }if(!resumed || g->weapon_game.shots[8]!=2 || g->players[0].inventory.ammo[8]!=8)fprintf(stderr,"resume players%u yes%u shots%u ammo%d pool%u targetflags%x targethp%d current%u flags%x pending%u\n",c->player_count,resumed,g->weapon_game.shots[8],g->players[0].inventory.ammo[8],g->spawn.pool.active_count,g->spawn.actors[g->custom.first_slot].entity.body.flags,g->spawn.actors[g->custom.first_slot].activation.health,wr(g,0)->player->weapon.current,wr(g,0)->player->weapon.flags,wr(g,0)->fire_pending_weapon);
    CHECK(resumed && g->weapon_game.shots[8]==2 && g->players[0].inventory.ammo[8]==8);++strike_full;ssa_native_game_free(g);
}
static void policy(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned count,int offset){
    for(unsigned observer=0;observer<count;++observer)for(unsigned friendly=0;friendly<2;++friendly){
        SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,1,observer,rom,rn,NULL)==1);
        CHECK(ssa_coop_session_friendly_fire_set(session,1,0,friendly)==1);SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(session,&info)==1);
        SsaNativeGame *g=ssa_coop_session_game(session);SsaCoopMoveCommand cmd[16]={0};
        for(unsigned i=0;i<count;++i){cmd[i].controls_enabled=1;place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
        place(g,0,offset+1536,offset+256,0);cmd[0].weapon=9;unsigned seen=0,done=0;
        for(unsigned tick=0;tick<240;++tick){targets(g);cmd[0].fire_held=cmd[0].fire_pressed=tick==40;
            /* Move actual players near the captured landing point only once the
             * effect is live. Its original blast, not direct test damage, hits. */
            if(seen){place(g,0,offset+1392,offset+640,0);place(g,1,offset+1680,offset+640,0);
                if(friendly)g->players[1].inventory.health=g->players[1].entity_health=1;}
            unsigned before=live(g);int result=ssa_coop_session_step(session,info.generation,tick,cmd,count);cmd[0].weapon=0;
            if(live(g))seen=1;
            if(before && !live(g)){
                CHECK(g->players[0].inventory.health>0 && g->players[0].inventory.health<123 && !g->score && !wr(g,0)->hits[8]);
                CHECK(result==(friendly?SSA_COOP_TRAVERSE_FATAL:1) && g->players[1].inventory.health==(friendly?0:123));
                if(friendly){CHECK(ssa_coop_session_info(session,&info)==1);CHECK(ssa_coop_session_retry(session,info.generation,info.tick,NULL)==1);g=ssa_coop_session_game(session);
                    CHECK(!g->coop_projectile_controls && !g->coop_weapon_attacks && !live(g) && g->combat.coop_friendly_fire==1);
                    for(unsigned i=0;i<100;++i)CHECK(!g->combat.coop_strike_casters[i] && !g->projectiles.time_strike_phase[i]);++fatal_retries;}
                done=1;break;
            }CHECK(result==1);
        }CHECK(seen && done && ssa_coop_session_close(&session)==1);++policy_cases;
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
                ssa_pc_input_runtime_focus(&s->input_runtime,1);ssa_pc_input_runtime_enable(&s->input_runtime,1);
                s->weapon_ops.event=strike_event;s->projectiles.particle_rules=NULL;s->projectile_ops.particle=strike_particle;s->projectiles.time_strike_impact_sound=0;
                CHECK(ssa_native_game_select_weapon(s,9)==1);unsigned tested=0,rendered=0;
                for(unsigned tick=0;tick<720;++tick){unsigned phase=tick/180,fire=tick%180==40;
                    if(tick%180==0){place(g,1,offset+1536+(int)phase*480,offset+256,0);place(s,0,offset+1536+(int)phase*480,offset+256,0);}
                    cmd[1].weapon=tick?0:9;cmd[1].fire_pressed=cmd[1].fire_held=fire;CHECK(ssa_pc_input_runtime_button(&s->input_runtime,1,fire)==1);targets(g);targets(s);
                    if(!tick || tick==40){uint32_t h=strike_state(g);g->frame_game.flags|=1;uint32_t paused=strike_state(g);
                        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && strike_state(g)==paused);g->frame_game.flags&=~1u;CHECK(strike_state(g)==h);++guards;}
                    if(!tested && live(g)){tested=1;unsigned slot=0;while(!g->projectiles.active[slot])++slot;
                        uint8_t caster=g->combat.coop_strike_casters[slot];g->combat.coop_strike_casters[slot]=0;deny(g,cmd);g->combat.coop_strike_casters[slot]=caster;
                        unsigned owner=g->projectiles.projectiles[slot].owner;g->projectiles.projectiles[slot].owner=1;deny(g,cmd);g->projectiles.projectiles[slot].owner=owner;
                        uint64_t clock=g->projectiles.time_strike_phase[slot];g->projectiles.time_strike_phase[slot]=UINT64_MAX;deny(g,cmd);g->projectiles.time_strike_phase[slot]=clock;
                        SsaEntity *target=g->projectiles.projectiles[slot].source;g->projectiles.projectiles[slot].source=&g->players[0].entity;deny(g,cmd);g->projectiles.projectiles[slot].source=target;
                        unsigned pending=wr(g,1)->fire_pending_weapon;wr(g,1)->fire_pending_weapon=7;deny(g,cmd);wr(g,1)->fire_pending_weapon=pending;
                    }
                    SsaBody before[100];uint8_t active[100],states[100];memcpy(active,g->projectiles.active,sizeof active);
                    for(unsigned k=0;k<100;++k){before[k]=g->spawn.actors[k].entity.body;states[k]=g->projectiles.projectiles[k].state;}
                    int result=ssa_coop_preview_traverse(g,tick,cmd,c->player_count);if(result!=1)fprintf(stderr,"map%u obs%u tick%u error%u\n",map,observer,tick,g->error_line);
                    CHECK(result==1 && ssa_native_game_tick(s)==1);compare_weapon_path(g,s,9);++strike_steps;
                    for(unsigned k=0;k<100;++k)if(active[k] && g->projectiles.active[k]){if(before[k].z>g->spawn.actors[k].entity.body.z)++falls;if(!states[k] && g->projectiles.projectiles[k].state==1)++landings;}
                    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i],*b=&s->spawn.actors[s->custom.first_slot+i];
                        CHECK(a->owned==b->owned && a->activation.health==b->activation.health && a->activation.state==b->activation.state && a->entity.body.flags==b->entity.body.flags && g->custom.defeated[i]==s->custom.defeated[i]);}
                    CHECK(!g->score && !wr(g,1)->hits[8] && !g->weapon_game.request);
                    uint32_t h=strike_state(g);if(observer)CHECK(h==agreed[tick]);else agreed[tick]=h;
                    if((!rendered && live(g)) || tick==719){rendered=1;CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                        renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                        CHECK(strike_state(g)==h);}
                }
                CHECK(g->coop_projectile_controls && rendered && !live(g));strike_shots+=wr(g,1)->shot_serial;
                if(map)CHECK(tested && wr(g,1)->shot_serial);else{CHECK(!wr(g,1)->shot_serial && g->players[1].inventory.ammo[8]==10);++empty_cases;}
                ssa_native_game_free(g);ssa_native_game_free(s);++strike_cases;
            }
        }
        policy(data,n,rom,rn,c->player_count,offset);simultaneous(g,c,rom,rn,offset);full_pool(g,c,rom,rn,offset);live_retry(data,n,rom,rn,c->player_count,offset);ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(s);free(g);free(c);free(rom);
    printf("PASS co-op strike: %u observer/map cases, %u single-player baseline steps, %u shots, %u guards, %u falling steps, %u landings, %u empty cases, %u teammate cases, %u fatal retries, %u simultaneous casts, %u full pools, %u live-effect retries, %u cancellations\n",strike_cases,strike_steps,strike_shots,guards,falls,landings,empty_cases,policy_cases,fatal_retries,simultaneous_cases,strike_full,live_retries,retry_cancels);return 0;
}
