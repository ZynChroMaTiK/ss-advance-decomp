#define SSA_COOP_ROCKETS_MAIN ssa_rocket_baseline_unused
#include "test_coop_rockets.c"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop bomb line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned bomb_cases,bomb_steps,bomb_shots,bomb_policies,bomb_controls,bomb_retries,bomb_cancels;
typedef struct BombCancel {unsigned calls,stop;} BombCancel;
static int cancel_bomb(void *v){BombCancel *b=v;return ++b->calls!=b->stop;}
static int bomb_event(void *v,const SsaWeaponRuntime *r,SsaWeaponEvent *e){
    if(e->kind==SSA_WEAPON_REQUEST){CHECK((uint32_t)e->args[0]==0x80000009u);e->result=0;return 0;}
    return quiet_weapon(v,r,e);
}
/* Keep living targets at authored locations in both worlds; no direct damage
 * injection. This isolates the actual weapon from target selection differences. */
static void targets(SsaNativeGame *g){
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];
        if(a->owned && a->entity.type>=0xcd && a->entity.type<=0xd8 && a->activation.health>0){
            CHECK(ssa_world_remove(&g->world,&a->entity)==1);
            a->entity.body.x=g->custom.actors[i].x*65536;a->entity.body.y=g->custom.actors[i].y*65536;
            CHECK(ssa_world_insert(&g->world,&a->entity)==1);
        }
    }
}
static void policy(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned count,int offset){
    for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<count;++observer)for(unsigned friendly=0;friendly<2;++friendly){
        SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,map,observer,rom,rn,NULL)==1);
        CHECK(ssa_coop_session_friendly_fire_set(session,1,0,friendly)==1);
        SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(session,&info)==1);SsaNativeGame *g=ssa_coop_session_game(session);
        SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<count;++i){cmd[i].controls_enabled=1;cmd[i].weapon=8;
            place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
        for(unsigned tick=0;tick<200;++tick){
            targets(g);
            for(unsigned i=0;i<count;++i)cmd[i].fire_held=cmd[i].fire_pressed=tick==40;
            CHECK(ssa_coop_session_step(session,info.generation,tick,cmd,count)==1);
            for(unsigned i=0;i<count;++i){cmd[i].weapon=0;CHECK(g->players[i].inventory.health==123 && !g->players[i].inventory.stat_c4 && !g->players[i].inventory.stat_c6);}
            CHECK(!live(g) && !g->coop_projectile_controls && !g->damage.hurt_flash && !g->weapon_game.request);
        }
        CHECK(g->weapon_game.shots[7]==count && g->score==(map?4000u:0) && !g->custom.ankh_collected);
        if(map)CHECK(g->custom.defeated[0] && g->custom.defeated[1] && !g->custom.defeated[2] && !g->custom.defeated[3]);
        for(unsigned i=0;i<count;++i)CHECK(wr(g,i)->shot_serial==1 && g->players[i].inventory.ammo[7]==2);
        CHECK(ssa_coop_session_close(&session)==1);++bomb_policies;
    }
}
static void controls(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned count,int offset){
    SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,1,0,rom,rn,NULL)==1);
    CHECK(ssa_coop_session_friendly_fire_set(session,1,0,1)==1);SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(session,&info)==1);
    SsaNativeGame *g=ssa_coop_session_game(session);SsaCoopMoveCommand cmd[16]={0};
    SsaWeaponGame frame={0};frame.players=(uint8_t)count;frame.ticks=1;
    g->weapon.fire_pending_weapon=8;
    CHECK(!ssa_weapon_runtime_passive_ready(&g->weapon,&frame,&g->weapon_ops) &&
          !ssa_weapon_runtime_hitscan_ready(&g->weapon,&frame,&g->weapon_ops) &&
          !ssa_weapon_runtime_rockets_ready(&g->weapon,&frame,&g->weapon_ops) &&
          !ssa_weapon_runtime_cannon_ready(&g->weapon,&frame,&g->weapon_ops) &&
          ssa_weapon_runtime_bomb_ready(&g->weapon,&frame,&g->weapon_ops,0) &&
          ssa_weapon_runtime_bomb_ready(&g->weapon,&frame,&g->weapon_ops,1) &&
          !ssa_weapon_runtime_bomb_ready(&g->weapon,&frame,&g->weapon_ops,2));
    for(unsigned id=6;id<=10;id+=4){g->weapon.fire_pending_weapon=id;
        CHECK(!ssa_weapon_runtime_bomb_ready(&g->weapon,&frame,&g->weapon_ops,0) && ssa_weapon_runtime_bomb_ready(&g->weapon,&frame,&g->weapon_ops,1));}
    for(unsigned id=7;id<=9;id+=2){g->weapon.fire_pending_weapon=id;
        CHECK(!ssa_weapon_runtime_bomb_ready(&g->weapon,&frame,&g->weapon_ops,0) && !ssa_weapon_runtime_bomb_ready(&g->weapon,&frame,&g->weapon_ops,1));}
    g->weapon.fire_pending_weapon=0;
    for(unsigned i=0;i<count;++i){cmd[i].controls_enabled=1;place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
    place(g,0,offset+1536,offset+256,0);
    /* Private map fixture: reject source sector1 -> distant target sector3.
     * Restore the byte before the next bomb; no production visibility changes. */
    unsigned bit=1*g->map.sector_count+3;size_t byte=g->map.reject+bit/8;
    CHECK(g->map.sector_count==4 && byte<g->map.size);uint8_t saved=g->map.data[byte];g->map.data[byte]|=1u<<(bit&7);
    for(unsigned tick=0;tick<470;++tick){targets(g);
        cmd[0].weapon=tick==0 || tick==120?8:tick==100?3:0;
        cmd[0].controls_enabled=tick!=40;
        cmd[0].fire_pressed=cmd[0].fire_held=tick==40 || tick==50 || tick==210 || tick==370;
        if(tick==200)g->map.data[byte]=saved;
        CHECK(ssa_coop_session_step(session,info.generation,tick,cmd,count)==1);
        if(tick==40)CHECK(!g->coop_weapon_attacks && !wr(g,0)->shot_serial && g->players[0].inventory.ammo[7]==3);
        if(tick==99){CHECK(wr(g,0)->shot_serial==1 && g->custom.defeated[0] && !g->custom.defeated[1] && g->score==2000);
            CHECK(g->spawn.actors[g->custom.first_slot+1].activation.health==ssa_enemy_initial_health(g->spawn.actors[g->custom.first_slot+1].entity.type));
            g->frame_game.flags|=1;uint32_t h=rocket_state(g);unsigned cooldown=wr(g,0)->controller.cooldown[7];
            CHECK(ssa_coop_session_step(session,info.generation,tick+1,cmd,count)==0 && rocket_state(g)==h && wr(g,0)->controller.cooldown[7]==cooldown);g->frame_game.flags&=~1u;}
    }
    CHECK(wr(g,0)->shot_serial==3 && g->score==6000 && g->custom.defeated[2] && !g->custom.defeated[3] && !g->coop_projectile_controls);++bomb_controls;
    /* Independent void-floor hazard supplies fatality: bomb never harms players. */
    place(g,0,offset+128,offset+128,0);g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;
    CHECK(ssa_coop_session_step(session,info.generation,470,cmd,count)==SSA_COOP_TRAVERSE_FATAL);
    CHECK(ssa_coop_session_info(session,&info)==1);uint32_t h=rocket_state(g);
    for(unsigned stop=1;stop<=2;++stop){BombCancel b={0,stop};SsaLoadControl control={cancel_bomb,&b};
        CHECK(ssa_coop_session_retry(session,info.generation,info.tick,&control)==-1 && b.calls==stop && ssa_coop_session_game(session)==g && rocket_state(g)==h);++bomb_cancels;}
    CHECK(ssa_coop_session_retry(session,info.generation,info.tick,NULL)==1);g=ssa_coop_session_game(session);
    CHECK(!g->coop_weapon_attacks && !g->coop_projectile_controls && !g->score && !wr(g,0)->shot_serial && !wr(g,0)->controller.cooldown[7] && g->players[0].inventory.ammo[7]==3 && g->combat.coop_friendly_fire==1);
    CHECK(ssa_coop_session_step(session,info.generation,info.tick,cmd,count)==-1);++bomb_retries;
    CHECK(ssa_coop_session_close(&session)==1);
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
                ssa_pc_input_runtime_focus(&s->input_runtime,1);ssa_pc_input_runtime_enable(&s->input_runtime,1);s->weapon_ops.event=bomb_event;
                CHECK(ssa_native_game_select_weapon(s,8)==1);unsigned checked=0;
                for(unsigned tick=0;tick<720;++tick){unsigned fire=tick>=40 && tick<400 && g->players[1].inventory.ammo[7]>0;
                    cmd[1].weapon=tick?0:8;cmd[1].fire_pressed=fire && !cmd[1].fire_held;cmd[1].fire_held=fire;
                    CHECK(ssa_pc_input_runtime_button(&s->input_runtime,1,fire)==1);targets(g);targets(s);
                    if(!tick || (fire && !checked)){
                        unsigned slot=c->player_count-1,old=cmd[slot].weapon;cmd[slot].weapon=11;cmd[slot].fire_held=1;reject(g,cmd);cmd[slot].weapon=old;cmd[slot].fire_held=slot==1?fire:0;
                        uint32_t h=rocket_state(g);g->frame_game.flags|=1;uint32_t paused=rocket_state(g);
                        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && rocket_state(g)==paused);g->frame_game.flags&=~1u;CHECK(rocket_state(g)==h);++guards;
                        if(fire)checked=1;
                    }
                    if(tick==41){unsigned pending=wr(g,1)->fire_pending_weapon;
                        for(unsigned id=7;id<=9;id+=2){wr(g,1)->fire_pending_weapon=id;reject(g,cmd);}wr(g,1)->fire_pending_weapon=pending;
                    }
                    int result=ssa_coop_preview_traverse(g,tick,cmd,c->player_count);
                    if(result!=1)fprintf(stderr,"map%u obs%u tick%u result%d error%u\n",map,observer,tick,result,g->error_line);
                    CHECK(result==1 && ssa_native_game_tick(s)==1);compare_weapon_path(g,s,8);++bomb_steps;
                    CHECK(!memcmp(wr(g,1)->controller.cooldown,s->weapon.controller.cooldown,sizeof s->weapon.controller.cooldown));
                    CHECK(!g->coop_projectile_controls && !live(g) && !g->damage.hurt_flash && !g->weapon_game.request);
                    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i],*b=&s->spawn.actors[s->custom.first_slot+i];
                        CHECK(a->owned==b->owned && a->activation.health==b->activation.health && a->activation.state==b->activation.state && g->custom.defeated[i]==s->custom.defeated[i]);}
                    uint32_t h=rocket_state(g);if(observer)CHECK(h==agreed[tick]);else agreed[tick]=h;
                    if(tick==41 || tick==719){CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                        renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                        CHECK(rocket_state(g)==h);}
                }
                CHECK(checked && wr(g,1)->shot_serial==3 && !g->players[1].inventory.ammo[7]);bomb_shots+=wr(g,1)->shot_serial;
                if(map)CHECK(g->custom.defeated[0] && g->custom.defeated[1] && g->custom.defeated[2] && !g->custom.defeated[3] && g->score==6000);
                else CHECK(!g->custom.ankh_collected && !g->score);
                ssa_native_game_free(g);ssa_native_game_free(s);++bomb_cases;
            }
        }
        policy(data,n,rom,rn,c->player_count,offset);controls(data,n,rom,rn,c->player_count,offset);ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(s);free(g);free(c);free(rom);
    printf("PASS co-op bomb: %u observer/map cases, %u single-player baseline steps, %u shots, %u guards, %u simultaneous team cases, %u sector/control cases, %u hazard retries, %u cancellations\n",bomb_cases,bomb_steps,bomb_shots,guards,bomb_policies,bomb_controls,bomb_retries,bomb_cancels);return 0;
}

