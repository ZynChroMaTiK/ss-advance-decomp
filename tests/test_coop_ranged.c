#define SSA_COOP_ROCKETS_MAIN ssa_rocket_baseline_unused
#include "test_coop_rockets.c"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop ranged line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned ranged_cases,ranged_steps,enemy_shots,damage_ticks,conversions,corpse_releases;
static uint32_t ranged_state(SsaNativeGame *g){uint32_t h=rocket_state(g);
    bytes(&h,g->combat.coop_enemy_sources,sizeof g->combat.coop_enemy_sources);
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];
        bytes(&h,&a->entity.body,sizeof a->entity.body);bytes(&h,&a->activation.health,sizeof a->activation.health);
        bytes(&h,&a->parameter34,sizeof a->parameter34);bytes(&h,&a->parameter36,sizeof a->parameter36);}
    return h;
}
static void deny(SsaNativeGame *g,SsaCoopMoveCommand *cmd){uint32_t h=ranged_state(g);reject(g,cmd);CHECK(h==ranged_state(g));}
static int ranged_particle(void *v,const SsaProjectileRuntime *r,unsigned id,int32_t x,int32_t y,int32_t z){
    (void)v;(void)r;(void)x;(void)y;(void)z;CHECK(id==4 || id==15);return 0;
}
static void targets(SsaNativeGame *g){
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];
        if(a->owned && a->activation.health>0){CHECK(ssa_world_remove(&g->world,&a->entity)==1);
            a->entity.body.x=g->custom.actors[i].x*65536;a->entity.body.y=g->custom.actors[i].y*65536;CHECK(ssa_world_insert(&g->world,&a->entity)==1);}
    }
}
static unsigned lethal(const SsaNativeGame *g,int health){
    unsigned h=(unsigned)health;return !g->damage.difficulty?(h*2+2)/3:g->damage.difficulty==2?(h*3+1)/2+2:h;
}
static void compare_actor(SsaScriptActor *a,SsaScriptActor *b,unsigned tick,unsigned type){
    if(a->owned!=b->owned || a->activation.state!=b->activation.state || a->activation.health!=b->activation.health || memcmp(&a->entity.body,&b->entity.body,sizeof(SsaBody)))
        fprintf(stderr,"actor type%x tick%u state%u/%u health%d/%d flags%x/%x xy%d,%d/%d,%d z%d/%d\n",type,tick,a->activation.state,b->activation.state,a->activation.health,b->activation.health,a->entity.body.flags,b->entity.body.flags,a->entity.body.x,a->entity.body.y,b->entity.body.x,b->entity.body.y,a->entity.body.z,b->entity.body.z);
    CHECK(a->owned==b->owned && a->activation.state==b->activation.state && a->activation.health==b->activation.health && !memcmp(&a->entity.body,&b->entity.body,sizeof(SsaBody)));
    CHECK(a->activation.timer==b->activation.timer && a->group_released==b->group_released && a->parameter34==b->parameter34 && a->parameter36==b->parameter36);
    CHECK(a->animation==b->animation && a->animation_display_frame==b->animation_display_frame && a->animation_counter==b->animation_counter);
}
static void compare_shots(SsaNativeGame *g,SsaNativeGame *s,unsigned tick){
    if(live(g)!=live(s))fprintf(stderr,"projectile tick%u count%u/%u\n",tick,live(g),live(s));
    CHECK(live(g)==live(s));
    unsigned j=0;for(unsigned i=0;i<g->spawn.pool.active_count;++i){unsigned slot=g->spawn.pool.active_slots[i];if(!g->projectiles.active[slot])continue;
        while(j<s->spawn.pool.active_count && !s->projectiles.active[s->spawn.pool.active_slots[j]])++j;
        CHECK(j<s->spawn.pool.active_count);
        unsigned other=s->spawn.pool.active_slots[j++];SsaProjectile *p=&g->projectiles.projectiles[slot],*q=&s->projectiles.projectiles[other];
        if(memcmp(&p->entity->body,&q->entity->body,sizeof(SsaBody)))fprintf(stderr,"shot tick%u type%x/%x xy%d,%d/%d,%d z%d/%d\n",tick,p->entity->type,q->entity->type,p->entity->body.x,p->entity->body.y,q->entity->body.x,q->entity->body.y,p->entity->body.z,q->entity->body.z);
        CHECK(!memcmp(&p->entity->body,&q->entity->body,sizeof(SsaBody)) && p->entity->type==q->entity->type && p->state==q->state && p->timer==q->timer && p->speed==q->speed && p->health==q->health && p->weapon==q->weapon);
        CHECK(g->spawn.actors[slot].animation_display_frame==s->spawn.actors[other].animation_display_frame);
        if(p->entity->type==0x69)CHECK(p->owner==2 && q->owner==1 && !g->combat.coop_enemy_sources[slot]);
        else{unsigned found=0;CHECK(!p->owner && !q->owner);
            for(unsigned k=0;k<g->custom.count;++k)if(p->source==&g->spawn.actors[g->custom.first_slot+k].entity && q->source==&s->spawn.actors[s->custom.first_slot+k].entity){
                CHECK(g->combat.coop_enemy_sources[slot]==(p->entity->type==0xe2?0:g->custom.first_slot+k+1));found=1;}
            CHECK(found);}
    }
}

static unsigned retired_hits,reused_hits,fatal_retries,cancellations;
static void park(SsaNativeGame *g,unsigned slot,int x,int y,int z){SsaEntity *e=&g->spawn.actors[slot].entity;
    CHECK(g->projectiles.active[slot] && ssa_world_remove(&g->world,e)==1);e->body.x=x*65536;e->body.y=y*65536;e->body.z=z*65536;
    e->body.velocity_x=e->body.velocity_y=e->body.velocity_z=0;CHECK(ssa_world_insert(&g->world,e)==1);
}
static void projectile_lifetime(SsaNativeGame *g,const SsaCoopPreview *c,const uint8_t *rom,size_t rn,int offset,unsigned reuse){
    CHECK(ssa_coop_preview_build_entry(c,0,0,g,rom,rn)==1);g->damage.god_mode=1;
    SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i){cmd[i].controls_enabled=1;place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
    place(g,1,offset+1880,offset+512,49152);cmd[1].weapon=6;
    unsigned tick=0,held=100,source=g->custom.first_slot;
    for(;tick<600 && held==100;++tick){targets(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);cmd[1].weapon=0;
        for(unsigned k=0;k<100;++k)if(g->combat.coop_enemy_sources[k]){held=k;break;}}
    CHECK(held<100);CHECK(ssa_combat_runtime_damage(&g->combat,&g->spawn.actors[source].entity,&g->players[1].entity,NULL,lethal(g,g->spawn.actors[g->custom.first_slot].activation.health),&g->combat_ops)==0);
    for(unsigned j=0;j<440 && !g->coop_actor_retired[0];++j,++tick){park(g,held,offset+2500,offset+128,256);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);}
    CHECK(g->coop_actor_retired[0] && g->projectiles.active[held] && !g->spawn.pool.occupied[source] && g->combat.coop_enemy_sources[held]==source+1);
    if(reuse){
        for(unsigned j=0;j<60 && !g->projectiles.active[source];++j){park(g,held,offset+2500,offset+128,256);
            cmd[1].fire_pressed=j==0;cmd[1].fire_held=1;CHECK(ssa_coop_preview_traverse(g,tick++,cmd,c->player_count)==1);}
        cmd[1].fire_pressed=cmd[1].fire_held=0;
        CHECK(g->projectiles.active[source] && g->spawn.actors[source].entity.type==0x65 && !g->combat.coop_enemy_sources[source]);
        park(g,source,offset+3000,offset+800,256);
    }
    SsaEntity *p=&g->players[1].entity;park(g,held,(p->body.x>>16)-64,p->body.y>>16,(p->body.z>>16)+40);
    g->spawn.actors[held].entity.body.velocity_x=64*65536;g->damage.god_mode=0;g->players[1].inventory.health=g->players[1].entity_health=200;
    uint32_t score=g->score,hits=wr(g,1)->hits[5];CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);
    CHECK(g->players[1].inventory.health<200 && !g->projectiles.active[held] && !g->combat.coop_enemy_sources[held] && g->score==score && wr(g,1)->hits[5]==hits);
    if(reuse)++reused_hits;else ++retired_hits;ssa_native_game_free(g);
}
typedef struct RangedCancel {unsigned calls,stop;} RangedCancel;
static int cancel_ranged(void *v){RangedCancel *c=v;return ++c->calls!=c->stop;}
static void fatal(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned count,int offset){
    SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,0,count-1,rom,rn,NULL)==1);
    SsaNativeGame *g=ssa_coop_session_game(session);SsaCoopMoveCommand cmd[16]={0};
    for(unsigned i=0;i<count;++i){cmd[i].controls_enabled=1;place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
    place(g,1,offset+1880,offset+512,49152);g->players[1].inventory.health=g->players[1].entity_health=1;
    unsigned tick=0,seen=0;int result=1;while(tick<600 && result==1){targets(g);result=ssa_coop_session_step(session,1,tick++,cmd,count);
        for(unsigned k=0;k<100;++k)if(g->combat.coop_enemy_sources[k])seen=1;}
    CHECK(seen && result==SSA_COOP_TRAVERSE_FATAL && !g->players[1].inventory.health && !g->score);
    uint32_t h=ranged_state(g);for(unsigned stop=1;stop<=2;++stop){RangedCancel cancel={0,stop};SsaLoadControl control={cancel_ranged,&cancel};
        CHECK(ssa_coop_session_retry(session,1,tick,&control)==-1 && cancel.calls==stop && ssa_coop_session_game(session)==g && ranged_state(g)==h);++cancellations;}
    CHECK(ssa_coop_session_retry(session,1,tick,NULL)==1);g=ssa_coop_session_game(session);
    CHECK(!g->coop_projectile_controls && !live(g) && !g->enemies.active[g->custom.first_slot] && g->players[1].inventory.health==123);
    for(unsigned k=0;k<100;++k)CHECK(!g->combat.coop_enemy_sources[k]);
    CHECK(ssa_coop_session_step(session,1,tick,cmd,count)==-1 && ssa_coop_session_step(session,2,0,cmd,count)==1);
    CHECK(ssa_coop_session_close(&session)==1);++fatal_retries;
}

static unsigned full_pools;
static void capacity(SsaNativeGame *g,const SsaCoopPreview *c,const uint8_t *rom,size_t rn,int offset){
    CHECK(ssa_coop_preview_build_entry(c,0,0,g,rom,rn)==1);g->damage.god_mode=1;
    unsigned source=g->custom.first_slot;SsaCoopMoveCommand cmd[16]={0};unsigned tick=0;
    for(;tick<3000 && g->spawn.pool.active_count<100;++tick){targets(g);g->spawn.actors[source].entity.body.flags|=0x800;
        for(unsigned i=0;i<c->player_count;++i){place(g,i,offset+3456+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);
            g->players[i].inventory.ammo[5]=25;cmd[i].controls_enabled=1;cmd[i].weapon=tick?0:6;cmd[i].fire_held=tick>=40;cmd[i].fire_pressed=tick==40;}
        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);
        for(unsigned k=0;k<100;++k)if(g->projectiles.active[k]){
            if(g->combat.coop_enemy_sources[k])CHECK(ssa_projectile_runtime_release(&g->projectiles,k)==0);
            else park(g,k,offset+128+(int)(k%10)*128,offset+64+(int)(k/10)*64,256);}
    }
    CHECK(g->spawn.pool.active_count==100);g->spawn.actors[source].entity.body.flags&=UINT16_C(0xf7ff);
    for(unsigned i=0;i<c->player_count;++i)cmd[i].weapon=cmd[i].fire_held=cmd[i].fire_pressed=0;
    place(g,1,offset+1880,offset+512,49152);unsigned attempted=0;
    for(unsigned j=0;j<240;++j,++tick){targets(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);
        CHECK(g->spawn.pool.active_count==100);if(g->spawn.actors[source].activation.state==2 || g->spawn.actors[source].activation.state==3)attempted=1;
        for(unsigned k=0;k<100;++k)CHECK(!g->combat.coop_enemy_sources[k]);}
    CHECK(attempted);unsigned slot=0;while(!g->projectiles.active[slot])++slot;CHECK(ssa_projectile_runtime_release(&g->projectiles,slot)==0);
    unsigned resumed=0;for(unsigned j=0;j<500 && !resumed;++j,++tick){targets(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);
        for(unsigned k=0;k<100;++k)if(g->combat.coop_enemy_sources[k]){CHECK(g->combat.coop_enemy_sources[k]==source+1);resumed=1;}}
    CHECK(resumed && !g->score);++full_pools;ssa_native_game_free(g);
}

static unsigned cannon_contacts;
static void mixed_projectiles(SsaNativeGame *g,const SsaCoopPreview *c,const uint8_t *rom,size_t rn,int offset){
    CHECK(ssa_coop_preview_build_entry(c,0,0,g,rom,rn)==1);g->damage.god_mode=1;
    SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i){cmd[i].controls_enabled=1;place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
    place(g,1,offset+1880,offset+512,49152);cmd[1].weapon=10;
    unsigned tick=0,held=100,cannon=100;
    for(;tick<600 && held==100;++tick){targets(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);cmd[1].weapon=0;
        for(unsigned k=0;k<100;++k)if(g->combat.coop_enemy_sources[k]){held=k;break;}}
    CHECK(held<100);
    for(unsigned j=0;j<90 && cannon==100;++j,++tick){targets(g);park(g,held,offset+2500,offset+128,256);cmd[1].fire_held=1;cmd[1].fire_pressed=j==0;
        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);
        for(unsigned k=0;k<100;++k)if(g->projectiles.active[k] && g->projectiles.projectiles[k].owner==2)cannon=k;}
    CHECK(cannon<100 && g->spawn.actors[cannon].entity.type==0x67);cmd[1].fire_held=cmd[1].fire_pressed=0;
    park(g,cannon,offset+2800,offset+128,256);park(g,held,offset+2500,offset+128,256);
    CHECK(ssa_coop_preview_traverse(g,tick++,cmd,c->player_count)==1);
    SsaEntity *a=&g->spawn.actors[cannon].entity,*b=&g->spawn.actors[held].entity;
    CHECK(ssa_world_remove(&g->world,a)==1);a->body.x=b->body.x-64*65536;a->body.y=b->body.y;a->body.z=b->body.z;
    a->body.velocity_x=64*65536;a->body.velocity_y=a->body.velocity_z=0;CHECK(ssa_world_insert(&g->world,a)==1);
    uint32_t hits=wr(g,1)->hits[9],score=g->score;CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);
    CHECK(wr(g,1)->hits[9]==hits+1 && g->score==score && !g->spawn.actors[held].activation.health);
    if(!g->projectiles.active[held])CHECK(!g->combat.coop_enemy_sources[held]);
    CHECK(!g->combat.coop_enemy_sources[cannon]);++cannon_contacts;ssa_native_game_free(g);
}
#ifndef SSA_COOP_RANGED_MAIN
#define SSA_COOP_RANGED_MAIN main
#endif
int SSA_COOP_RANGED_MAIN(int argc,PathChar **argv){size_t rn,n;CHECK(argc==20);uint8_t *rom=readfile(argv[1],&rn);
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g)),*s=calloc(1,sizeof(*s));SsaPcRenderer renderer={0};CHECK(c && g && s && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);int offset=c->starts[0][0].x-128;
        for(unsigned map=0;map<2;++map){uint32_t agreed[1100];
            for(unsigned observer=0;observer<c->player_count;++observer){
                CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1 && ssa_native_game_init_room(s,rom,rn,c->campaign.maps[map],c->campaign.map_sizes[map])==1);
                unsigned type=g->definitions.thing[g->custom.actors[0].type].type;
                SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i){cmd[i].controls_enabled=1;if(i!=1)place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
                place(g,1,offset+1880,offset+512,49152);place(s,0,offset+1880,offset+512,49152);
                ssa_pc_input_runtime_focus(&s->input_runtime,1);ssa_pc_input_runtime_enable(&s->input_runtime,1);
                s->weapon_ops.event=quiet_weapon;s->projectiles.particle_rules=NULL;s->projectile_ops.particle=ranged_particle;
                if(map)CHECK(ssa_native_game_select_weapon(s,7)==1);
                unsigned saw_shot=0,saw_conversion=0,saw_release=0,tested=0,killed=0;
                for(unsigned tick=0;tick<1100;++tick){targets(g);targets(s);
                    g->players[1].inventory.health=g->players[1].entity_health=200;s->players[0].inventory.health=s->players[0].entity_health=200;
                    g->players[1].motion.movement.impulse=s->players[0].motion.movement.impulse=0;
                    unsigned fire=map && tick<500 && tick%180==0;cmd[1].weapon=map && !tick?7:0;cmd[1].fire_held=cmd[1].fire_pressed=fire;CHECK(ssa_pc_input_runtime_button(&s->input_runtime,1,fire)==1);
                    if(!tick || tick==200){g->frame_game.flags|=1;uint32_t h=ranged_state(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && ranged_state(g)==h);g->frame_game.flags&=~1u;++guards;
                        cmd[c->player_count-1].keys=1;deny(g,cmd);cmd[c->player_count-1].keys=0;}
                    if(!tested){for(unsigned k=0;k<100;++k)if(g->combat.coop_enemy_sources[k]){unsigned origin=g->combat.coop_enemy_sources[k];tested=1;
                        g->combat.coop_enemy_sources[k]=101;deny(g,cmd);g->combat.coop_enemy_sources[k]=(uint8_t)origin;
                        SsaProjectile *p=&g->projectiles.projectiles[k];p->owner=1;deny(g,cmd);p->owner=0;
                        SsaEntity *source=p->source;p->source=&g->players[0].entity;deny(g,cmd);p->source=source;break;}}
                    if(tick>=600 && !killed && !(g->spawn.actors[g->custom.first_slot].entity.body.flags&1)){SsaEntity *a=&g->spawn.actors[g->custom.first_slot].entity,*b=&s->spawn.actors[s->custom.first_slot].entity;
                        CHECK(ssa_combat_runtime_damage(&g->combat,a,&g->players[1].entity,NULL,lethal(g,g->spawn.actors[g->custom.first_slot].activation.health),&g->combat_ops)==0);
                        unsigned credit=s->damage.credit_player;s->damage.credit_player=1;CHECK(ssa_combat_runtime_damage(&s->combat,b,&s->players[0].entity,NULL,lethal(s,s->spawn.actors[s->custom.first_slot].activation.health),&s->combat_ops)==0);s->damage.credit_player=credit;CHECK(!g->spawn.actors[g->custom.first_slot].activation.health);killed=1;}
                    uint8_t before_active[100];uint16_t before_timer[100];memcpy(before_active,g->projectiles.active,sizeof before_active);
                    for(unsigned k=0;k<100;++k)before_timer[k]=g->projectiles.projectiles[k].timer;
                    int result=ssa_coop_preview_traverse(g,tick,cmd,c->player_count);if(result!=1)fprintf(stderr,"ranged type%x map%u observer%u tick%u error%u result%d\n",type,map,observer,tick,g->error_line,result);
                    CHECK(result==1 && ssa_native_game_tick(s)==1);++ranged_steps;
                    for(unsigned k=0;k<g->custom.count;++k)compare_actor(&g->spawn.actors[g->custom.first_slot+k],&s->spawn.actors[s->custom.first_slot+k],tick,type);
                    compare_shots(g,s,tick);
                    CHECK(!memcmp(&g->players[1].inventory,&s->players[0].inventory,sizeof(SsaInventory)) && g->score==s->score && !memcmp(g->damage.enemy_hits,s->damage.enemy_hits,sizeof g->damage.enemy_hits) && !memcmp(g->damage.enemy_kills,s->damage.enemy_kills,sizeof g->damage.enemy_kills));
                    if(g->players[1].inventory.health<200)++damage_ticks;
                    for(unsigned k=0;k<100;++k)if(g->combat.coop_enemy_sources[k]){saw_shot=1;if(!before_active[k] || g->projectiles.projectiles[k].timer<before_timer[k])++enemy_shots;}
                    if(g->spawn.actors[g->custom.first_slot].entity.body.flags&0x400)saw_conversion=1;
                    if(g->coop_actor_retired[0])saw_release=1;
                    uint32_t h=ranged_state(g);if(observer)CHECK(h==agreed[tick]);else agreed[tick]=h;
                    if(tick==200 || tick==1099){CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                        renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                        CHECK(ranged_state(g)==h);}
                }
                if(!saw_shot || !tested || !saw_release)fprintf(stderr,"finish type%x map%u observer%u shots%u tested%u release%u converted%u state%u health%d\n",type,map,observer,saw_shot,tested,saw_release,saw_conversion,g->spawn.actors[g->custom.first_slot].activation.state,g->spawn.actors[g->custom.first_slot].activation.health);
                CHECK(saw_shot && tested && saw_release && g->coop_projectile_controls);if(map){CHECK(saw_conversion);++conversions;}
                ++corpse_releases;ssa_native_game_free(g);ssa_native_game_free(s);++ranged_cases;
            }
        }
        projectile_lifetime(g,c,rom,rn,offset,0);projectile_lifetime(g,c,rom,rn,offset,1);fatal(data,n,rom,rn,c->player_count,offset);mixed_projectiles(g,c,rom,rn,offset);if(file<5 || (file>=8 && file<11) || file>=17)capacity(g,c,rom,rn,offset);ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(c);free(g);free(s);free(rom);
    printf("PASS co-op ranged: %u observer/map cases, %u single-player steps, %u shot observations, %u damage ticks, %u conversions, %u corpse releases, %u guards, %u retired-source hits, %u reused-source hits, %u fatal retries, %u cancellations, %u full pools, %u cannon contacts\n",ranged_cases,ranged_steps,enemy_shots,damage_ticks,conversions,corpse_releases,guards,retired_hits,reused_hits,fatal_retries,cancellations,full_pools,cannon_contacts);return 0;
}
