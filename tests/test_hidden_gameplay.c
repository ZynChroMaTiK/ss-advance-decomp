#define main hidden_difficulty_baseline
#include "test_coop_difficulty.c"
#undef main
#include "ssa/achievements.h"
#include "../src/coop_internal.h"
#include "../src/coop_digest_internal.h"
#undef CHECK
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"hidden gameplay line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
typedef struct InfectionContact {SsaEntity target;int16_t health;unsigned count;} InfectionContact;
static int blocked_move(void *v,SsaProjectile *p,int32_t x,int32_t y){(void)v;(void)p;(void)x;(void)y;return 0;}
static int contact_noop(void *v,SsaProjectile *p){(void)v;(void)p;return 0;}
static int contact_blocker(void *v,SsaProjectile *p,SsaEntity **out){(void)p;*out=&((InfectionContact *)v)->target;return 0;}
static int contact_health(void *v,const SsaEntity *e,int16_t *out){(void)e;*out=((InfectionContact *)v)->health;return 0;}
static int contact_damage(void *v,SsaProjectile *p,SsaEntity *e,uint32_t amount){(void)v;(void)p;(void)e;(void)amount;return -1;}
static int contact_infect(void *v,SsaProjectile *p,SsaEntity *e){(void)p;CHECK(e->body.flags&0x400);++((InfectionContact *)v)->count;return 0;}
static void contact_rules(void){
    const unsigned flags[]={0,1,0x20,0x400};const int16_t health[]={0,-1,100,32767};SsaMathTables math={0};
    for(unsigned api=0;api<3;++api)for(unsigned type=0xd7;type<=0xd8;++type)
    for(unsigned owner=0;owner<2;++owner)for(unsigned f=0;f<4;++f)for(unsigned h=0;h<4;++h){
        SsaEntity e={0},player={0};e.type=0x69;SsaProjectile p={0};p.entity=&e;p.owner=(uint8_t)owner;
        SsaProjectileMotionGame game={0};game.players[0]=&player;game.player_count=game.ticks=1;
        InfectionContact c={0};c.target.type=(uint16_t)type;c.target.body.flags=(uint16_t)flags[f];c.health=health[h];
        SsaProjectileMotionOps ops={blocked_move,contact_noop,contact_blocker,contact_health,contact_damage,contact_infect,contact_noop,contact_noop,contact_noop,&c};
        int result=api==0?ssa_projectile_motion(&p,&game,&math,&ops):api==1?ssa_projectile_motion_unlimited(&p,&game,&math,&ops):ssa_projectile_motion_classic(&p,&game,&math,&ops,1);
        CHECK(result==0 && c.count==(api==2 && owner && h>=2 && f<2));
        CHECK(c.target.body.flags==(flags[f]|(c.count?0x400:0)));
    }
}
static void heading(SsaNativeGame *g,unsigned slot,unsigned angle){
    g->players[slot].motion.movement.heading=(uint16_t)angle;g->players[slot].motion.facing=(uint8_t)(angle>>8);
}
static unsigned overlays(const SsaNativeGame *g){unsigned count=0;
    for(unsigned i=0;i<100;++i)count+=g->projectiles.active[i] && g->spawn.actors[i].entity.type==0xe2;return count;
}
static void boss_case(const SsaCoopPreview *base,const uint8_t *rom,size_t rn,unsigned rev,unsigned d,unsigned solo,unsigned observer){
    SsaCoopPreview *c=calloc(1,sizeof *c);SsaNativeGame *g=calloc(1,sizeof *g);CHECK(c && g);
    uint8_t id[32],*data=NULL;size_t size=0;
    CHECK((rev?ssa_coop_preview_launch_revision(base,0,22,d,rev,id,&data,&size):
        ssa_coop_preview_launch_settings(base,0,6,d,id,&data,&size))==1);
    CHECK(ssa_coop_preview_load(c,data,size)==1 && c->balance_revision==rev);
    if(solo){CHECK(ssa_native_game_init_room(g,rom,rn,c->campaign.maps[0],c->campaign.map_sizes[0])==1);
        CHECK(ssa_native_game_balance(g,rev,d,0)==1);ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
        CHECK(ssa_native_game_select_weapon(g,7)==1);
    }else CHECK(ssa_coop_preview_build_entry(c,0,observer,g,rom,rn)==1);
    unsigned shooter=solo?0:1;SsaCoopMoveCommand cmd[16]={0};
    for(unsigned i=0;i<g->player_count;++i){cmd[i].controls_enabled=1;place(g,i,128+(int)i*128,128);}
    place(g,shooter,1880,512);heading(g,shooter,49152);
    SsaScriptActor *boss=&g->spawn.actors[g->custom.first_slot];int before=0,infected_health=0;unsigned infected=0;
    for(unsigned tick=0;tick<480;++tick){
        for(unsigned i=0;i<g->player_count;++i)g->players[i].inventory.health=g->players[i].entity_health=200;
        unsigned fire=tick==80 || tick==240;
        if(solo)CHECK(ssa_pc_input_runtime_button(&g->input_runtime,1,fire)==1);
        else{cmd[shooter].weapon=tick?0:7;cmd[shooter].fire_held=cmd[shooter].fire_pressed=fire;}
        if(tick==79 && rev>=SSA_ENEMY_BALANCE_SE1_FAST_PRION_OLD && d==0)boss->activation.health=20000;
        before=boss->activation.health;
        int result=solo?ssa_native_game_tick(g):ssa_coop_preview_traverse(g,tick,cmd,g->player_count);
        if(result!=1)fprintf(stderr,"boss rev%u d%u solo%u observer%u tick%u result%d line%u state%u hp%d flags%x\n",rev,d,solo,observer,tick,result,g->error_line,boss->activation.state,boss->activation.health,boss->entity.body.flags);
        CHECK(result==1);
        if(!infected && (boss->entity.body.flags&0x400)){
            infected=1;infected_health=boss->activation.health;
            CHECK(ssa_balance_boss_prion(rev) && before>0 && infected_health==(before>16383?32767:before*2));
            CHECK(boss->parameter34==ssa_balance_prion_drain_period(rev,boss->entity.type) && overlays(g)==1 && g->projectiles.boss_infections[shooter]==1);
        }
        if(infected){CHECK(g->projectiles.boss_infections[shooter]==1 && overlays(g)==1);
            CHECK(boss->activation.health<=infected_health && boss->activation.health>0);}
    }
    CHECK(infected==ssa_balance_boss_prion(rev));
    for(unsigned i=0;i<g->player_count;++i){
        CHECK(g->projectiles.boss_infections[i]==(i==shooter && infected));
        CHECK(!g->projectiles.werebull_infections[i]);
    }
    fprintf(stdout,"boss rev%u d%u solo%u ob%u shots%u state%u armed%u inf%u hp%d\n",rev,d,solo,observer,g->weapon_game.shots[6],boss->activation.state,g->custom.boss_armed,infected,boss->activation.health);fflush(stdout);
    CHECK(g->weapon_game.shots[6]==2 && boss->activation.state>0);
    if(!solo){CHECK(ssa_coop_melee_valid(g,g->custom.first_slot) && ssa_coop_projectiles_valid(g,1));
        SsaCoopDigest before_hash,after_hash;CHECK(ssa_coop_native_digest(g,&before_hash)==1);
        static SsaCoopDigest reference;if(!observer)reference=before_hash;else CHECK(!memcmp(&reference,&before_hash,sizeof reference));
        ++g->combat.milestones[shooter].prion_kills;++g->combat.milestones[shooter].cannon_gunrillas;
        ++g->combat.milestones[shooter].rocket_crabs;
        ++g->pickup.tommygun_pickups[shooter];g->player_colors[shooter]=16;
        ++boss->achievement_prion_owner;++boss->achievement_strike_owner;
        ++g->projectiles.boss_infections[shooter];++g->projectiles.werebull_infections[shooter];
        CHECK(ssa_coop_native_digest(g,&after_hash)==1 && !memcmp(&before_hash,&after_hash,sizeof before_hash));
    }
    if(infected){
        unsigned kind=boss->entity.type-0xcd,kill=g->damage.enemy_kills[kind];
        CHECK(ssa_combat_runtime_damage(&g->combat,&boss->entity,&g->players[shooter].entity,NULL,1000000,&g->combat_ops)==0);
        CHECK(boss->activation.health<=0);
        for(unsigned tick=480;tick<600;++tick){
            if(solo){CHECK(ssa_pc_input_runtime_button(&g->input_runtime,1,0)==1);CHECK(ssa_native_game_tick(g)==1);}
            else{cmd[shooter].fire_held=cmd[shooter].fire_pressed=0;CHECK(ssa_coop_preview_traverse(g,tick,cmd,g->player_count)==1);}
        }
        fprintf(stdout,"death overlays%u type%x hp%d state%u kills%u/%u owned%u\n",overlays(g),boss->entity.type,boss->activation.health,boss->activation.state,g->damage.enemy_kills[kind],kill,boss->owned);fflush(stdout);
        CHECK(!overlays(g) && g->damage.enemy_kills[kind]==kill+1);
    }
    ssa_native_game_free(g);ssa_coop_preview_free(c);free(c);free(g);free(data);
}
static SsaAchievementSample position(SsaNativeGame *g,unsigned map){
    SsaAchievementSample s={0};SsaEntity *e=&g->players[g->local_player].entity;
    s.mode=g->coop_entry?SSA_ACH_COOP:SSA_ACH_SOLO;s.generation=1;s.map=map;s.players=g->player_count;s.eligible=s.alive=s.base_campaign=s.position_valid=1;
    s.tick=g->frame_game.counter;s.x=e->body.x;s.y=e->body.y;s.z=e->body.z;s.vz=e->body.velocity_z;s.sector=e->sector;
    s.barrier_raised=map==1 && r16(g->map.data+g->map.sectors+73*20)==128;return s;
}
static void jumps(const uint8_t *rom,size_t rn){
    for(unsigned map=1;map<=3;map+=2)for(unsigned mode=0;mode<3;++mode)for(unsigned jumping=0;jumping<2;++jumping)
    for(unsigned route=0;route<(map==1?6u:4u);++route){
        SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
        if(!mode)CHECK(ssa_native_game_init_campaign(g,rom,rn,map,1,NULL)==1);
        else{uint8_t *bytes=NULL,*launch=NULL,id[32];size_t size=0,length=0;SsaCoopPreview *base=calloc(1,sizeof *base),*c=calloc(1,sizeof *c);CHECK(base && c);
            CHECK(ssa_coop_preview_original(rom,rn,2,&bytes,&size,NULL)==1 && ssa_coop_preview_load(base,bytes,size)==1);
            CHECK(ssa_coop_preview_launch_settings(base,map,6,1,id,&launch,&length)==1 && ssa_coop_preview_load(c,launch,length)==1);
            CHECK(ssa_coop_preview_build_entry(c,map,mode-1,g,rom,rn)==1);
            ssa_coop_preview_free(c);ssa_coop_preview_free(base);free(c);free(base);free(bytes);free(launch);
        }
        unsigned local=g->local_player;SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<g->player_count;++i)cmd[i].controls_enabled=1;
        SsaSettings settings=SSA_SETTINGS_DEFAULT;settings.jump_enabled=1;CHECK(ssa_native_game_apply_settings(g,&settings)==1);
        unsigned right=route&1,reverse=map==1 && (route==2 || route==3);
        /* Slave: upper approach, outer-strip approach, no lip, loaded on lip. */
        place(g,local,map==1?(right?240:-240):1024,map==1?(reverse?340:route>=4?600:820):
            route==0?-740:route==3?-576:-400);
        heading(g,local,map==1?(reverse?0:32768):route==1?32768:0);
        ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
        SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=position(g,map);
        CHECK(!ssa_achievements_observe(&a,&t,&s));
        unsigned reached_lip=0,reached_destination=0;
        if(map==3)CHECK(s.sector==(route==3?66:49));
        for(unsigned tick=0;tick<130;++tick){
            if(map==1 && reverse && g->players[local].entity.sector==8)heading(g,local,32768);
            if(map==3 && route==1 && reached_lip)heading(g,local,0);
            unsigned down=jumping && (tick<40 || (reverse && tick>=65 && tick<105));
            if(!mode){
                CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',1,0)==1);
                CHECK(ssa_pc_input_runtime_key(&g->input_runtime,' ',down,0)==1);
                CHECK(ssa_native_game_tick(g)==1);
            }else{cmd[local].keys=0x40;cmd[local].jump_down=down;
                CHECK(ssa_coop_preview_traverse(g,tick,cmd,g->player_count)==1);}
            s=position(g,map);ssa_achievements_observe(&a,&t,&s);
            if(map==1)CHECK(s.sector!=73); /* The actual skip never needs the central block. */
            else{
                reached_lip|=s.sector==66;
                if(!reached_destination && s.sector==47){
                    reached_destination=1;
                    CHECK(((a.unlocked>>SSA_ACH_SOFTLOCK)&1)==(jumping && route<2));
                    if(jumping && route==0)CHECK(s.z>=416*65536); /* Award on entry, before falling. */
                }
            }
            if((a.unlocked>>(map==1?SSA_ACH_BARRIER:SSA_ACH_SOFTLOCK))&1)break;
        }
        fprintf(stdout,"jump%u mode%u map%u route%u final (%d,%d,%d) sector%d flags%llx\n",jumping,mode,map,route,s.x/65536,s.y/65536,s.z/65536,s.sector,(unsigned long long)a.unlocked);
        CHECK(((a.unlocked>>(map==1?SSA_ACH_BARRIER:SSA_ACH_SOFTLOCK))&1)==(jumping && route<2));
        if(map==1 && (jumping || route>=4))CHECK(s.sector==74 && t.barrier_seen);
        if(map==3 && (jumping || route>=2))CHECK(reached_destination);
        ssa_native_game_free(g);free(g);
    }
}
#ifndef SSA_HIDDEN_GAMEPLAY_MAIN
#define SSA_HIDDEN_GAMEPLAY_MAIN main
#endif
int SSA_HIDDEN_GAMEPLAY_MAIN(int argc,char **argv){
    CHECK(argc==4);contact_rules();size_t rn,n;uint8_t *rom=read_file(argv[1],&rn);jumps(rom,rn);
    for(unsigned file=2;file<4;++file){uint8_t *data=read_file(argv[file],&n);SsaCoopPreview *base=calloc(1,sizeof *base);
        CHECK(base && ssa_coop_preview_load(base,data,n)==1);
        const unsigned revisions[]={0,SSA_ENEMY_BALANCE_SE1_TUNED_OLD,SSA_ENEMY_BALANCE_SE1_PRION_OLD,SSA_ENEMY_BALANCE_SE1_ACTIVE_PRION_OLD,SSA_ENEMY_BALANCE_SE1_SLOW_PRION_OLD,SSA_ENEMY_BALANCE_SE1_FAST_PRION_OLD,SSA_ENEMY_BALANCE_SE1};
        for(unsigned r=0;r<sizeof revisions/sizeof revisions[0];++r)for(unsigned d=0;d<ssa_balance_count(revisions[r]);++d){
            boss_case(base,rom,rn,revisions[r],d,1,0);
            for(unsigned observer=0;observer<2;++observer)boss_case(base,rom,rn,revisions[r],d,0,observer);
        }
        ssa_coop_preview_free(base);free(base);free(data);
    }
    free(rom);printf("PASS hidden gameplay: %u checks; real jumps, both bosses, all difficulties, solo/co-op, local credit and legacy immunity\n",checks);return 0;
}
