#define SSA_COOP_SELECTION_MAIN ssa_selection_baseline_unused
#include "test_coop_selection.c"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop hitscan line %d: %s\n",__LINE__,#x);exit(1);}}while(0)

static SsaWeaponRuntime *wr(SsaNativeGame *g,unsigned i){return i==g->local_player?&g->weapon:&g->remote_weapons[i];}
static uint32_t combat_state(SsaNativeGame *g){uint32_t h=state(g);
    bytes(&h,&g->coop_weapon_attacks,sizeof g->coop_weapon_attacks);bytes(&h,&g->score,sizeof g->score);
    bytes(&h,g->damage.enemy_hits,sizeof g->damage.enemy_hits);bytes(&h,g->damage.enemy_kills,sizeof g->damage.enemy_kills);
    bytes(&h,g->weapon_game.shots,sizeof g->weapon_game.shots);
    for(unsigned i=0;i<g->player_count;++i){SsaWeaponRuntime *r=wr(g,i);
        bytes(&h,&r->controller.held,sizeof r->controller.held);bytes(&h,&r->controller.pressed,sizeof r->controller.pressed);
        bytes(&h,r->controller.cooldown,sizeof r->controller.cooldown);bytes(&h,r->hits,sizeof r->hits);
        bytes(&h,&r->shot_serial,sizeof r->shot_serial);bytes(&h,&r->fire_pending_weapon,sizeof r->fire_pending_weapon);
        bytes(&h,&r->automatic_phase,sizeof r->automatic_phase);bytes(&h,&r->automatic_damage_phase,sizeof r->automatic_damage_phase);
    }
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];bytes(&h,&a->activation.health,sizeof a->activation.health);bytes(&h,&a->activation.timer,sizeof a->activation.timer);bytes(&h,&a->activation.state,sizeof a->activation.state);bytes(&h,&a->entity.body,sizeof a->entity.body);}
    return h;
}
static unsigned views,steps,shots,kills,guards,team_cases,retries;
static void target_position(SsaNativeGame *g,int offset){
    if(!g->custom.count)return;
    SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];
    if(a->owned && a->activation.state && a->activation.health>0){
        CHECK(ssa_world_remove(&g->world,&a->entity)==1);a->entity.body.x=(offset+1536)*65536;a->entity.body.y=(offset+400)*65536;
        CHECK(ssa_world_insert(&g->world,&a->entity)==1);
    }
}
static void reject(SsaNativeGame *g,SsaCoopMoveCommand *c){uint32_t before=combat_state(g);
    CHECK(ssa_coop_preview_traverse(g,g->frame_game.counter,c,g->player_count)==-1 && !g->error_line && combat_state(g)==before);++guards;}
static void compare_weapon(SsaNativeGame *g,SsaNativeGame *single,unsigned tick){
    SsaWeaponRuntime *a=wr(g,1),*b=&single->weapon;
    if(memcmp(&g->players[1].inventory,&single->players[0].inventory,sizeof(SsaInventory)) || a->shot_serial!=b->shot_serial)
        fprintf(stderr,"tick%u current%u/%u flags%x/%x pending%u/%u shots%u/%u health%d/%d ammo%d/%d\n",tick,a->player->weapon.current,b->player->weapon.current,a->player->weapon.flags,b->player->weapon.flags,a->fire_pending_weapon,b->fire_pending_weapon,a->shot_serial,b->shot_serial,g->players[1].inventory.health,single->players[0].inventory.health,g->players[1].inventory.ammo[2],single->players[0].inventory.ammo[2]);
    CHECK(!memcmp(&g->players[1].inventory,&single->players[0].inventory,sizeof(SsaInventory)));
    CHECK(a->player->weapon.current==b->player->weapon.current && a->player->weapon.requested==b->player->weapon.requested);
    CHECK((a->player->weapon.flags&~0x20000u)==(b->player->weapon.flags&~0x20000u));
    CHECK(a->object.y==b->object.y && a->object.animation==b->object.animation && a->object.frame_index==b->object.frame_index && a->object.elapsed==b->object.elapsed && a->object.done==b->object.done);
    CHECK(a->shot_serial==b->shot_serial && !memcmp(a->hits,b->hits,sizeof a->hits) && !memcmp(a->controller.cooldown,b->controller.cooldown,sizeof a->controller.cooldown));
    CHECK(a->fire_pending_weapon==b->fire_pending_weapon && a->switch_wait==b->switch_wait && a->automatic_phase==b->automatic_phase && a->automatic_damage_phase==b->automatic_damage_phase);
    CHECK(!memcmp(g->weapon_game.shots,single->weapon_game.shots,sizeof g->weapon_game.shots));
    CHECK(g->score==single->score && !memcmp(g->damage.enemy_hits,single->damage.enemy_hits,sizeof g->damage.enemy_hits) && !memcmp(g->damage.enemy_kills,single->damage.enemy_kills,sizeof g->damage.enemy_kills));
    if(g->custom.count){SsaScriptActor *x=&g->spawn.actors[g->custom.first_slot],*y=&single->spawn.actors[single->custom.first_slot];
        CHECK(x->owned==y->owned && x->activation.state==y->activation.state && x->activation.health==y->activation.health && x->activation.timer==y->activation.timer && x->group_released==y->group_released);
        CHECK(!memcmp(&x->entity.body,&y->entity.body,sizeof x->entity.body));
    }
    CHECK(!g->sound_serial && !g->error_line);
}
int main(int argc,PathChar **argv){size_t rn,n;CHECK(argc==5);uint8_t *rom=readfile(argv[1],&rn);
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g)),*single=calloc(1,sizeof(*single));
    SsaPcRenderer renderer={0};CHECK(c && g && single && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);int offset=c->starts[0][0].x-128;
        for(unsigned map=0;map<2;++map)for(unsigned id=1;id<=5;++id){uint32_t agreed[480];
            for(unsigned observer=0;observer<c->player_count;++observer){
                CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1 && ssa_native_game_init_room(single,rom,rn,c->campaign.maps[map],c->campaign.map_sizes[map])==1);
                SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
                place(g,1,offset+1536,offset+256,0);place(single,0,offset+1536,offset+256,0);
                ssa_pc_input_runtime_focus(&single->input_runtime,1);ssa_pc_input_runtime_enable(&single->input_runtime,1);
                CHECK(ssa_native_game_select_weapon(single,id)==1);cmd[1].weapon=id;
                cmd[1].fire_held=1;cmd[c->player_count-1].fire_pressed=2;reject(g,cmd);cmd[c->player_count-1].fire_pressed=0;cmd[1].fire_held=0;
                g->coop_weapon_attacks=1u<<c->player_count;reject(g,cmd);g->coop_weapon_attacks=0;
                for(unsigned tick=0;tick<480;++tick){unsigned fire=(tick>=40 && tick<160) || tick==180 || (tick>=200 && tick<320);
                    cmd[1].weapon=tick?0:id;cmd[1].fire_pressed=fire && !cmd[1].fire_held;cmd[1].fire_held=fire;
                    if(tick==220)cmd[1].weapon=id==2?4:2;
                    if(tick==225 || tick==226)cmd[1].weapon=id;
                    if(tick && cmd[1].weapon)CHECK(ssa_native_game_select_weapon(single,cmd[1].weapon)==1);
                    /* Controlled target lane and replenished player health keep
                     * all five long firing traces comparable; enemy health is
                     * changed only by the actual original attacks. */
                    if(map){target_position(g,offset);target_position(single,offset);
                        g->players[1].inventory.health=g->players[1].entity_health=123;
                        single->players[0].inventory.health=single->players[0].entity_health=123;}
                    if(tick==90){uint32_t hash=combat_state(g);g->frame_game.flags|=1;uint32_t paused=combat_state(g);
                        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && combat_state(g)==paused);g->frame_game.flags&=~1u;CHECK(combat_state(g)==hash);
                        cmd[c->player_count-1].fire_pressed=2;reject(g,cmd);cmd[c->player_count-1].fire_pressed=0;
                        if(c->player_count==2)cmd[1].fire_pressed=0;
                    }
                    CHECK(ssa_pc_input_runtime_button(&single->input_runtime,1,fire)==1);
                    int result=ssa_coop_preview_traverse(g,tick,cmd,c->player_count);
                    if(result!=1)fprintf(stderr,"map%u id%u obs%u tick%u result%d error%u current%u flags%x pending%u\n",map,id,observer,tick,result,g->error_line,wr(g,1)->player->weapon.current,wr(g,1)->player->weapon.flags,wr(g,1)->fire_pending_weapon);
                    CHECK(result==1 && ssa_native_game_tick(single)==1);compare_weapon(g,single,tick);++steps;
                    uint32_t hash=combat_state(g);if(observer)CHECK(hash==agreed[tick]);else agreed[tick]=hash;
                    if(tick==100 || tick==479){CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                        renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                        CHECK(combat_state(g)==hash);}
                }
                CHECK(wr(g,1)->shot_serial && g->weapon_game.shots[id-1] && g->coop_weapon_attacks==2);shots+=wr(g,1)->shot_serial;
                if(map){CHECK(wr(g,1)->hits[id-1] && g->damage.enemy_kills[3]==1 && g->score==2000 && g->custom.defeated[0]==1);++kills;}
                cmd[1].weapon=11;cmd[1].fire_held=1;reject(g,cmd);cmd[1].weapon=7;cmd[1].fire_held=0;
                for(unsigned tick=480;tick<530;++tick){CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);cmd[1].weapon=0;}
                CHECK(wr(g,1)->player->weapon.current==7);cmd[1].weapon=11;cmd[1].fire_held=1;reject(g,cmd);
                ssa_native_game_free(g);ssa_native_game_free(single);++views;
            }
        }
        /* Actual original hitscan contact against a teammate. Protected bodies
         * still intercept shots. Enabled fire can reach the session fatal gate;
         * retry restores authored inventory, weapon state and attack admission. */
        free(g);g=NULL;
        for(unsigned observer=0;observer<c->player_count;++observer)for(unsigned friendly=0;friendly<2;++friendly){
            SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,0,observer,rom,rn,NULL)==1);
            CHECK(ssa_coop_session_friendly_fire_set(s,1,0,friendly)==1);SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(s,&info)==1);
            g=ssa_coop_session_game(s);place(g,0,offset+1536,offset+256,0);place(g,1,offset+1536,offset+384,0);
            for(unsigned i=2;i<c->player_count;++i)place(g,i,offset+128+(int)(i-2)*128,offset+800,0);
            g->players[1].inventory.health=g->players[1].entity_health=10;
            SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i){cmd[i].controls_enabled=1;cmd[i].weapon=2;}
            unsigned fatal=0;for(unsigned tick=0;tick<150;++tick){
                for(unsigned i=0;i<c->player_count;++i){cmd[i].fire_held=tick>=40;cmd[i].fire_pressed=tick==40;}
                uint32_t victim_shots=wr(g,1)->shot_serial,last_shots=wr(g,c->player_count-1)->shot_serial;
                int result=ssa_coop_session_step(s,info.generation,tick,cmd,c->player_count);
                for(unsigned i=0;i<c->player_count;++i)cmd[i].weapon=0;
                if(result==SSA_COOP_TRAVERSE_FATAL){fatal=1;CHECK(friendly && !g->players[1].inventory.health && !g->score && wr(g,1)->shot_serial==victim_shots);
                    if(c->player_count>2)CHECK(wr(g,c->player_count-1)->shot_serial>last_shots);break;}
                CHECK(result==1);if(!friendly)CHECK(g->players[1].inventory.health==10);
            }
            CHECK(fatal==friendly && wr(g,0)->shot_serial && !g->score && g->coop_weapon_attacks==(1u<<c->player_count)-1);
            if(fatal){CHECK(ssa_coop_session_info(s,&info)==1);uint32_t hash=combat_state(g);
                CHECK(ssa_coop_session_step(s,info.generation,info.tick,cmd,c->player_count)==-1 && combat_state(g)==hash);
                CHECK(ssa_coop_session_retry(s,info.generation,info.tick,NULL)==1);g=ssa_coop_session_game(s);
                CHECK(!g->coop_weapon_attacks && !wr(g,0)->shot_serial && g->combat.coop_friendly_fire==1 && g->players[1].inventory.health==123);++retries;
            }
            CHECK(ssa_coop_session_close(&s)==1);g=NULL;++team_cases;
        }
        g=calloc(1,sizeof(*g));CHECK(g);
        ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(single);free(g);free(c);free(rom);
    printf("PASS co-op hitscan: %u observer/map/weapon cases, %u single-player baseline steps, %u committed shots, %u original enemy kills, %u atomic guards, %u teammate policy cases, %u real-fire fatal retries; original1..5, canonical input, quiet presentation, Original/Software/Vulkan\n",views,steps,shots,kills,guards,team_cases,retries);return 0;
}
