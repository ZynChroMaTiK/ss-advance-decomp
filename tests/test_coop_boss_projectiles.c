#define SSA_COOP_ROCKETS_MAIN ssa_rocket_baseline_unused
#include "test_coop_rockets.c"
#include "../src/coop_internal.h"
#include "../src/projectile_runtime_internal.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop boss projectiles line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned views,frames,births,contacts,origins,denials,immunities,capacities;
static int quiet_boss(void *v,const SsaEnemyControl *c,const SsaEnemyControlEvent *e){
    (void)v;(void)c;CHECK(e->kind==SSA_ENEMY_CONTROL_ANIMATION || e->kind==SSA_ENEMY_CONTROL_SOUND ||
        e->kind==SSA_ENEMY_CONTROL_MUSIC || e->kind==SSA_ENEMY_CONTROL_NOTICE);return 0;
}
static int quiet_boss_particle(void *v,const SsaProjectileRuntime *r,unsigned id,int32_t x,int32_t y,int32_t z){
    (void)v;(void)r;(void)x;(void)y;(void)z;CHECK(id==13 || id==14);return 0;
}
static unsigned first(SsaNativeGame *g){for(unsigned i=0;i<100;++i)if(g->projectiles.active[i])return i;return 100;}
static void pose(SsaNativeGame *g,SsaEntity *e,int x,int y,int z){
    CHECK(ssa_world_remove(&g->world,e)==1);e->body.x=x*65536;e->body.y=y*65536;e->body.z=z*65536;
    CHECK(ssa_world_insert(&g->world,e)==1);
}
/* Exercise genuine original boss creation, stopping before its script phase.
 * This is a component fixture, not boss admission into shared traversal. */
static unsigned launch(SsaNativeGame *g,unsigned player){
    unsigned slot=g->custom.first_slot;SsaScriptActor *a=&g->spawn.actors[slot];
    a->entity.type=a->script.type;a->entity.body.flags=a->script.flags=0;g->custom.activated[0]=1;
    SsaEnemyControlRuntime *r=&g->enemies;SsaEntity *saved=r->game.player;
    int32_t x=r->game.player_x,y=r->game.player_y;
    r->game.player=&g->players[player].entity;r->game.player_x=r->game.player->body.x;r->game.player_y=r->game.player->body.y;
    const SsaEnemyControlRuntimeOps ops={&g->combat_ops,quiet_boss,NULL};
    for(unsigned t=0;t<400 && !live(g);++t){SsaEnemyCdFrame f={1,g->enemy_speeds[a->entity.type-0xcd],t,0,g->custom.architecture?2:1};
        CHECK(ssa_enemy_control_runtime_step(r,slot,&f,&ops)==0);
        CHECK(ssa_coop_pickups_tick(g,1)==0);
        CHECK(a->activation.state<3);
    }
    r->game.player=saved;r->game.player_x=x;r->game.player_y=y;
    CHECK(live(g)==1 && !g->level_runtime.script.count);return first(g);
}
static void compare(SsaNativeGame *g,SsaNativeGame *s){
    CHECK(live(g)==live(s));unsigned j=0;
    for(unsigned i=0;i<g->spawn.pool.active_count;++i){unsigned slot=g->spawn.pool.active_slots[i];
        if(!g->projectiles.active[slot])continue;
        while(j<s->spawn.pool.active_count && !s->projectiles.active[s->spawn.pool.active_slots[j]])++j;
        CHECK(j<s->spawn.pool.active_count);
        unsigned other=s->spawn.pool.active_slots[j++];SsaProjectile *p=&g->projectiles.projectiles[slot],*q=&s->projectiles.projectiles[other];
        CHECK(!memcmp(&p->entity->body,&q->entity->body,sizeof(SsaBody)) && p->state==q->state && p->timer==q->timer &&
            p->animation==q->animation && p->animation_done==q->animation_done && p->speed==q->speed && !p->owner && !p->weapon);
        CHECK(p->source==&g->spawn.actors[g->custom.first_slot].entity && q->source==&s->spawn.actors[s->custom.first_slot].entity);
        CHECK(g->combat.coop_enemy_sources[slot]==g->custom.first_slot+1 && !s->combat.coop_enemy_sources[other]);
    }
    CHECK(!memcmp(&g->players[1].inventory,&s->players[0].inventory,sizeof(SsaInventory)));
    CHECK(g->score==s->score && !memcmp(g->damage.enemy_hits,s->damage.enemy_hits,sizeof g->damage.enemy_hits));
}
static uint32_t hash(SsaNativeGame *g){uint32_t h=rocket_state(g);bytes(&h,g->combat.coop_enemy_sources,sizeof g->combat.coop_enemy_sources);return h;}
typedef struct Create {SsaNativeGame *g;SsaProjectile *out;} Create;
static int create(void *v,SsaCombatScope *scope){Create *c=v;SsaProjectileCreateRequest q={0x6a,&c->g->spawn.actors[c->g->custom.first_slot].entity,96*65536,0,64*65536,16384,0};
    int result=ssa_projectile_runtime_enemy_create_scoped(&c->g->projectiles,scope,&q,NULL,0,&c->out);
    if(result<0 || !c->out)return result;
    c->out->state=q.source->type==0xd8;
    return ssa_projectile_runtime_enemy_commit_scoped(&c->g->projectiles,scope,c->out);
}
static void capacity(SsaNativeGame *g,int offset){
    unsigned parent=first(g);CHECK(parent<100);
    pose(g,g->projectiles.projectiles[parent].entity,offset+2560,offset+512,200);
    CHECK(ssa_coop_projectile_step(g,parent)==0);
    while(g->spawn.pool.active_count<100){Create c={g,NULL};CHECK(ssa_combat_scope_run(&g->combat,&g->combat_ops,create,&c)==0 && c.out);}
    unsigned before=live(g);g->spawn.actors[parent].activation.timer=63;
    CHECK(ssa_coop_projectile_step(g,parent)==0 && live(g)==before && g->spawn.pool.active_count==100);
    unsigned spare=100;for(unsigned i=0;i<100;++i)if(g->projectiles.active[i] && i!=parent){spare=i;break;}
    CHECK(spare<100 && ssa_projectile_runtime_release(&g->projectiles,spare)==0);
    g->spawn.actors[parent].activation.timer=127;
    CHECK(ssa_coop_projectile_step(g,parent)==0 && live(g)==before && g->projectiles.active[spare]);
    CHECK(g->combat.coop_enemy_sources[spare]==g->custom.first_slot+1 && ssa_coop_projectiles_valid(g,1));++capacities;
}
static void immunity(SsaNativeGame *g){
    unsigned p=first(g),slot=g->custom.first_slot;CHECK(p<100);
    SsaScriptActor *boss=&g->spawn.actors[slot];SsaEntity *shot=g->projectiles.projectiles[p].entity;
    int health=boss->activation.health;uint32_t score=g->score;
    CHECK(ssa_combat_runtime_damage(&g->combat,&boss->entity,shot,&boss->entity,10000,&g->combat_ops)==0);
    CHECK(ssa_combat_runtime_explode(&g->combat,shot,shot,&boss->entity,0x20000,10000,1,&g->combat_ops)==0);
    CHECK(boss->activation.health==health && g->score==score && !(boss->entity.body.flags&1));++immunities;
}
static void lifetime(SsaNativeGame *g,int offset){
    unsigned parent=first(g),origin=g->custom.first_slot;CHECK(parent<100);
    pose(g,g->projectiles.projectiles[parent].entity,offset+2560,offset+512,200);
    g->projectiles.projectiles[parent].entity->body.velocity_x=0;g->projectiles.projectiles[parent].entity->body.velocity_y=0;
    CHECK(ssa_coop_projectile_step(g,parent)==0);
    g->spawn.actors[parent].activation.timer=63;CHECK(ssa_coop_projectile_step(g,parent)==0 && live(g)==3);
    unsigned child=100;for(unsigned i=0;i<100;++i)if(g->projectiles.active[i] && i!=parent){child=i;break;}
    CHECK(child<100 && ssa_projectile_runtime_release(&g->projectiles,parent)==0 && !g->combat.coop_enemy_sources[parent]);
    CHECK(ssa_script_spawn_release(&g->spawn,origin)==0);g->enemies.active[origin]=0;g->coop_actor_retired[0]=1;g->custom.defeated[0]=1;
    unsigned selected[16]={6};SsaCoopMoveCommand cmd[16]={0};cmd[0].controls_enabled=cmd[0].fire_held=cmd[0].fire_pressed=1;
    g->coop_weapon_attacks=1;ssa_coop_weapons_select(g,selected);
    for(unsigned t=0;t<100 && !g->projectiles.active[origin];++t){CHECK(ssa_coop_weapons_tick(g,cmd)==0);cmd[0].fire_pressed=0;}
    CHECK(g->projectiles.active[origin] && g->projectiles.projectiles[origin].source==&g->players[0].entity && !g->combat.coop_enemy_sources[origin]);
    pose(g,g->projectiles.projectiles[child].entity,offset+2560,offset+512,200);
    g->spawn.actors[child].activation.timer=63;
    unsigned count=live(g);CHECK(ssa_coop_projectile_step(g,child)==0 && live(g)==count+2);
    for(unsigned i=0;i<100;++i)if(g->projectiles.active[i] && i!=origin){
        CHECK(g->combat.coop_enemy_sources[i]==origin+1 && g->projectiles.projectiles[i].source==&g->spawn.actors[origin].entity);
    }
    CHECK(ssa_coop_projectiles_valid(g,1));
    for(unsigned i=0;i<100;++i)if(g->projectiles.active[i] && i!=child)CHECK(ssa_projectile_runtime_release(&g->projectiles,i)==0);
    /* Expiry detonates next to every canonical teammate, including the observer. */
    SsaEntity *e=g->projectiles.projectiles[child].entity;pose(g,e,offset+2560,offset+512,64);
    for(unsigned i=0;i<g->player_count;++i){place(g,i,offset+2560+(int)(i%4)*16,offset+512+(int)(i/4)*16,0);
        g->players[i].inventory.health=g->players[i].entity_health=200;g->players[i].inventory.stat_c4=g->players[i].inventory.stat_c6=0;g->players[i].entity.body.flags&=~1u;}
    uint32_t score=g->score,hits=g->weapon.hits[5];g->damage.credit_player=1;g->damage.shot_hit_count=&g->weapon.hits[5];
    g->spawn.actors[child].activation.timer=481;CHECK(ssa_coop_projectile_step(g,child)==1 && !g->combat.coop_enemy_sources[child]);
    for(unsigned i=0;i<g->player_count;++i)CHECK(g->players[i].inventory.health<200);
    CHECK(g->score==score && g->weapon.hits[5]==hits && g->damage.credit_player==1);++origins;
}
int main(int argc,PathChar **argv){size_t rn,n;CHECK(argc==8);uint8_t *rom=readfile(argv[1],&rn);
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g)),*s=calloc(1,sizeof(*s));
    SsaPcRenderer renderer={0};CHECK(c && g && s && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);int offset=c->starts[0][0].x-128;
        for(unsigned observer=0;observer<c->player_count;++observer){
            CHECK(ssa_coop_preview_build_entry(c,0,observer,g,rom,rn)==1 && ssa_native_game_init_room(s,rom,rn,c->campaign.maps[0],c->campaign.map_sizes[0])==1);
            for(unsigned i=0;i<c->player_count;++i)place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);
            place(g,1,offset+3200,offset+512,49152);place(s,0,offset+3200,offset+512,49152);
            SsaCoopMoveCommand cmd[16]={0};uint32_t h=hash(g);CHECK(ssa_coop_preview_traverse(g,0,cmd,c->player_count)==-1 && hash(g)==h);++denials;
            unsigned parent=launch(g,1);CHECK(launch(s,0)<100);g->coop_projectile_controls=1;
            s->projectiles.particle_rules=NULL;s->projectile_ops.particle=quiet_boss_particle;
            CHECK(ssa_coop_projectiles_valid(g,1));compare(g,s);
            uint8_t origin=g->combat.coop_enemy_sources[parent];g->combat.coop_enemy_sources[parent]=101;
            CHECK(!ssa_coop_projectiles_valid(g,1));g->combat.coop_enemy_sources[parent]=origin;++denials;
            g->combat.coop_enemy_sources[parent]=0;CHECK(!ssa_coop_projectiles_valid(g,1));g->combat.coop_enemy_sources[parent]=origin;++denials;
            SsaProjectile *p=&g->projectiles.projectiles[parent];p->owner=1;CHECK(!ssa_coop_projectiles_valid(g,1));p->owner=0;++denials;
            SsaEntity *source=p->source;p->source=&g->players[0].entity;CHECK(!ssa_coop_projectiles_valid(g,1));p->source=source;++denials;
            unsigned state=g->spawn.actors[parent].activation.state;g->spawn.actors[parent].activation.state=3;
            CHECK(!ssa_coop_projectiles_valid(g,1));g->spawn.actors[parent].activation.state=(uint8_t)state;++denials;
            g->combat.boss_projectile_immunity=0;CHECK(!ssa_coop_projectiles_valid(g,1));g->combat.boss_projectile_immunity=1;++denials;
            for(unsigned t=0;t<480;++t){uint8_t before[100];memcpy(before,g->projectiles.active,sizeof before);
                g->players[1].inventory.health=g->players[1].entity_health=200;s->players[0].inventory.health=s->players[0].entity_health=200;
                g->damage.frame_counter=s->damage.frame_counter=t+1;
                for(unsigned i=0;i<g->spawn.pool.active_count;++i){unsigned slot=g->spawn.pool.active_slots[i];if(g->projectiles.active[slot])CHECK(ssa_coop_projectile_step(g,slot)>=0);}
                for(unsigned i=0;i<s->spawn.pool.active_count;++i){unsigned slot=s->spawn.pool.active_slots[i];if(s->projectiles.active[slot])CHECK(ssa_projectile_runtime_step(&s->projectiles,slot,1,&s->projectile_ops)>=0);}
                CHECK(ssa_coop_projectiles_animate(g)==0 && ssa_coop_projectiles_animate(s)==0);compare(g,s);CHECK(ssa_coop_projectiles_valid(g,1));
                for(unsigned i=0;i<100;++i)if(g->projectiles.active[i] && !before[i])++births;
                if(g->players[1].inventory.health<200)++contacts;
                if(t==0 || t==64){h=hash(g);CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(hash(g)==h);}
                ++frames;
            }
            CHECK(!live(g));ssa_native_game_free(s);ssa_native_game_free(g);
            for(unsigned ff=0;ff<2;++ff){CHECK(ssa_coop_preview_build_entry(c,0,observer,g,rom,rn)==1);place(g,1,offset+3200,offset+512,0);
                CHECK(launch(g,1)<100);g->coop_projectile_controls=1;g->combat.coop_friendly_fire=ff;immunity(g);lifetime(g,offset);ssa_native_game_free(g);}
            if(!observer){CHECK(ssa_coop_preview_build_entry(c,0,observer,g,rom,rn)==1);place(g,1,offset+3200,offset+512,0);
                CHECK(launch(g,1)<100);g->coop_projectile_controls=1;capacity(g,offset);ssa_native_game_free(g);}
            ++views;
        }
        ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(c);free(g);free(s);free(rom);
    CHECK(births && contacts);printf("PASS co-op boss projectiles: %u observer cases, %u single-player component steps, %u child observations, %u damage ticks, %u source lifetime cases, %u guards, %u boss immunity cases, %u full pools\n",views,frames,births,contacts,origins,denials,immunities,capacities);return 0;
}
