#define main achievement_difficulty_baseline
#include "test_coop_difficulty.c"
#undef main
#include "ssa/achievements.h"
#include "../src/coop_digest_internal.h"
#undef CHECK
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"achievement gameplay line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void reset_enemy(SsaScriptActor *a,unsigned type,unsigned hp){
    a->entity.type=a->script.type=(uint16_t)type;a->entity.body.flags=2;
    a->activation.health=(int16_t)hp;a->activation.state=1;
    a->entity.radius=32*65536;a->entity.body.height=120*65536;
}
static void move_actor(SsaNativeGame *g,SsaScriptActor *a,int x,int y){
    CHECK(ssa_world_remove(&g->world,&a->entity)==1);a->entity.body.x=x*65536;a->entity.body.y=y*65536;
    CHECK(ssa_world_insert(&g->world,&a->entity)==1);a->entity.body.z=a->entity.body.floor*65536;
}
typedef struct FireEnemy {SsaNativeGame *g;SsaEntity *source,*target;SsaProjectile *out;unsigned type;} FireEnemy;
static int enemy_fire(void *v,SsaCombatScope *scope){FireEnemy *f=v;
    SsaProjectileCreateRequest r={0};r.source=f->source;r.type=f->type;r.heading=0;
    return ssa_projectile_runtime_enemy_create_scoped(&f->g->projectiles,scope,&r,f->target,1,&f->out);
}
static void weapon_kills(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    for(unsigned mode=0;mode<2;++mode)for(unsigned kind=0;kind<6;++kind){
        const unsigned weapons[]={1,1,10,9,6,6},types[]={0xd7,0xd8,0xd6,0xcd,0xd5,0xd6};
        SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g && ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
        SsaSettings prefs=SSA_SETTINGS_DEFAULT;prefs.alternate_weapons=mode;
        CHECK(ssa_native_game_apply_settings(g,&prefs)==1);
        SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];reset_enemy(a,types[kind],1);
        move_actor(g,a,1536,512);place(g,0,1536,kind<2?450:256);
        g->players[0].motion.facing=0;g->players[0].motion.movement.heading=0;g->players[0].inventory.weapons=1023;
        for(unsigned i=0;i<10;++i)g->players[0].inventory.ammo[i]=1000;
        CHECK(ssa_native_game_select_weapon(g,weapons[kind])==1);
        unsigned tick=0;for(;tick<700 && a->activation.health>0;++tick){
            g->weapon_game.players=1;g->weapon_game.ticks=1;g->damage.frame_counter=tick;
            CHECK(ssa_weapon_runtime_step(&g->weapon,&g->weapon_game,tick>=60 && tick<100,tick==60,&g->weapon_ops)==0);
            CHECK(ssa_weapon_runtime_animate(&g->weapon,0,1)==0);
            for(unsigned slot=0;slot<100;++slot)if(g->projectiles.active[slot])CHECK(ssa_projectile_runtime_step(&g->projectiles,slot,1,&g->projectile_ops)>=0);
        }
        fprintf(stdout,"weapon mode%u kind%u ticks%u hp%d counters %u/%u/%u\n",mode,kind,tick,a->activation.health,g->combat.milestones[0].chainsaw_bosses,g->combat.milestones[0].cannon_gunrillas,g->combat.milestones[0].strike_kamikazes);fflush(stdout);
        CHECK(a->activation.health<=0);
        CHECK(g->combat.milestones[0].chainsaw_bosses==(kind<2) && g->combat.milestones[0].cannon_gunrillas==(kind==2) && g->combat.milestones[0].strike_kamikazes==(kind==3));
        CHECK(g->combat.milestones[0].enemy_kills[types[kind]-0xcd]==1);
        /* Even a real rocket kill on a crab above ground is ineligible. */
        CHECK(!g->combat.milestones[0].rocket_crabs);
        /* A second hit against the same corpse must not count again. */
        SsaCombatMilestones before=g->combat.milestones[0];
        CHECK(ssa_combat_runtime_damage(&g->combat,&a->entity,&g->players[0].entity,NULL,1000,&g->combat_ops)==0);
        CHECK(!memcmp(&before,&g->combat.milestones[0],sizeof before));
        ssa_native_game_free(g);free(g);
    }
}
static void prion_kill(const SsaCoopPreview *base,const uint8_t *rom,size_t rn,unsigned type){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g && ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
    SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];reset_enemy(a,type,500);
    move_actor(g,a,1536,512);place(g,0,1536,256);g->players[0].motion.facing=0;g->players[0].motion.movement.heading=0;
    g->players[0].inventory.weapons=1023;g->players[0].inventory.ammo[6]=1000;
    CHECK(ssa_native_game_select_weapon(g,7)==1);
    for(unsigned tick=0;tick<300 && !(a->entity.body.flags&0x400);++tick){
        g->weapon_game.players=1;g->weapon_game.ticks=1;g->damage.frame_counter=tick;
        CHECK(ssa_weapon_runtime_step(&g->weapon,&g->weapon_game,tick==60,tick==60,&g->weapon_ops)==0);
        CHECK(ssa_weapon_runtime_animate(&g->weapon,0,1)==0);
        for(unsigned slot=0;slot<100;++slot)if(g->projectiles.active[slot])CHECK(ssa_projectile_runtime_step(&g->projectiles,slot,1,&g->projectile_ops)>=0);
    }
    CHECK((a->entity.body.flags&0x400) && a->achievement_prion_owner==1);
    CHECK(g->projectiles.werebull_infections[0]==(type==0xce) && !g->projectiles.boss_infections[0]);
    CHECK(a->activation.health>0 && !g->combat.milestones[0].prion_kills);
    /* Native enemy projectile allocation must copy proven infection ownership. */
    FireEnemy f={g,&a->entity,&g->players[0].entity,NULL,0x66};
    CHECK(ssa_combat_scope_run(&g->combat,&g->combat_ops,enemy_fire,&f)==0 && f.out);
    unsigned slot=100;for(unsigned i=0;i<100;++i)if(f.out->entity==&g->spawn.actors[i].entity)slot=i;
    CHECK(slot<100 && g->spawn.actors[slot].achievement_prion_owner==1);
    /* Reuse a second live actor as an enemy target, without affecting shooter. */
    SsaScriptActor *victim=NULL;for(unsigned i=0;i<100;++i)if(g->spawn.actors[i].owned && &g->spawn.actors[i]!=a && i!=slot && !g->projectiles.active[i]){victim=&g->spawn.actors[i];break;}
    CHECK(victim);reset_enemy(victim,0xcf,1);
    CHECK(ssa_combat_runtime_damage(&g->combat,&victim->entity,&a->entity,NULL,1000,&g->combat_ops)==0 && g->combat.milestones[0].prion_kills==1);
    reset_enemy(victim,0xcf,1);
    CHECK(ssa_combat_runtime_damage(&g->combat,&victim->entity,f.out->entity,&a->entity,1000,&g->combat_ops)==0 && g->combat.milestones[0].prion_kills==2);
    reset_enemy(victim,0xcf,1);a->achievement_prion_owner=0; /* Shooter storage no longer supplies provenance. */
    CHECK(ssa_combat_runtime_damage(&g->combat,&victim->entity,f.out->entity,&a->entity,1000,&g->combat_ops)==0 && g->combat.milestones[0].prion_kills==3);
    reset_enemy(victim,0xcf,1);
    CHECK(ssa_combat_runtime_damage(&g->combat,&victim->entity,&a->entity,NULL,1000,&g->combat_ops)==0 && g->combat.milestones[0].prion_kills==3);
    CHECK(g->combat.milestones[0].enemy_kills[2]==3);
    ssa_native_game_free(g);free(g);
}
static void time_strike_use(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    for(unsigned mode=0;mode<2;++mode)for(unsigned target=0;target<2;++target){
        SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g && ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
        SsaSettings prefs=SSA_SETTINGS_DEFAULT;prefs.alternate_weapons=mode;CHECK(ssa_native_game_apply_settings(g,&prefs)==1);
        SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];reset_enemy(a,target?0xce:0xcd,30000);
        move_actor(g,a,1536,512);place(g,0,1536,256);g->players[0].motion.facing=0;g->players[0].motion.movement.heading=0;
        g->players[0].inventory.weapons=1023;for(unsigned i=0;i<10;++i)g->players[0].inventory.ammo[i]=1000;
        CHECK(ssa_native_game_select_weapon(g,9)==1);unsigned attached=0;
        for(unsigned tick=0;tick<200 && !attached;++tick){
            g->weapon_game.players=1;g->weapon_game.ticks=1;g->damage.frame_counter=tick;
            CHECK(ssa_weapon_runtime_step(&g->weapon,&g->weapon_game,tick>=60 && tick<100,tick==60,&g->weapon_ops)==0);
            CHECK(ssa_weapon_runtime_animate(&g->weapon,0,1)==0);
            for(unsigned slot=0;slot<100;++slot)if(g->projectiles.active[slot] && g->projectiles.projectiles[slot].entity->type==0xe3 &&
                g->projectiles.projectiles[slot].entity->owner==&g->world && g->projectiles.projectiles[slot].source==&a->entity)attached=1;
        }
        CHECK(attached && a->activation.health==30000 && g->combat.milestones[0].strike_kamikazes==!target);
        CHECK(!g->combat.milestones[0].enemy_kills[target]);
        for(unsigned tick=0;tick<5;++tick)for(unsigned slot=0;slot<100;++slot)if(g->projectiles.active[slot])
            CHECK(ssa_projectile_runtime_step(&g->projectiles,slot,1,&g->projectile_ops)>=0);
        CHECK(a->activation.health>0 && g->combat.milestones[0].strike_kamikazes==!target);
        ssa_native_game_free(g);free(g);
    }
}
static void personal_coop_kills(const uint8_t *package,size_t size,const uint8_t *rom,size_t rn){
    SsaCombatMilestones reference[2];SsaCoopDigest reference_digest;
    for(unsigned observer=0;observer<2;++observer){
        SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,package,size,0,observer,rom,rn,NULL)==1);
        CHECK(ssa_coop_session_lifecycle_start(session,1,0)==1);SsaNativeGame *g=ssa_coop_session_game(session);
        CHECK(g->player_count==2);SsaScriptActor *victim=&g->spawn.actors[g->custom.first_slot],*source=NULL;unsigned source_slot=100;
        for(unsigned i=0;i<100;++i)if(g->spawn.actors[i].owned && &g->spawn.actors[i]!=victim){source=&g->spawn.actors[i];source_slot=i;break;}
        CHECK(source);
        for(unsigned shooter=0;shooter<2;++shooter)for(unsigned kind=0;kind<12;++kind){
            reset_enemy(victim,0xcd+kind,1000);
            CHECK(ssa_combat_runtime_damage(&g->combat,&victim->entity,&g->players[shooter].entity,NULL,1,&g->combat_ops)==0);
            CHECK(!g->combat.milestones[shooter].enemy_kills[kind]);
            reset_enemy(victim,0xcd+kind,1);
            CHECK(ssa_combat_runtime_damage(&g->combat,&victim->entity,&g->players[shooter].entity,NULL,1000,&g->combat_ops)==0);
            CHECK(!victim->activation.health && g->combat.milestones[shooter].enemy_kills[kind]==1);
            SsaCombatMilestones before[2];memcpy(before,g->combat.milestones,sizeof before);
            CHECK(ssa_combat_runtime_damage(&g->combat,&victim->entity,&g->players[1-shooter].entity,NULL,1000,&g->combat_ops)==0);
            CHECK(!memcmp(before,g->combat.milestones,sizeof before));
        }
        /* Player projectile ownership, enemy infighting, Prion, and delayed
         * Time Strike must all identify the shooter rather than the observer. */
        reset_enemy(source,0x65,100);reset_enemy(victim,0xcd,1);
        CHECK(ssa_combat_runtime_damage(&g->combat,&victim->entity,&source->entity,&g->players[1].entity,1000,&g->combat_ops)==0);
        CHECK(g->combat.milestones[0].enemy_kills[0]==1 && g->combat.milestones[1].enemy_kills[0]==2);
        reset_enemy(source,0xce,100);reset_enemy(victim,0xcd,1);
        CHECK(ssa_combat_runtime_damage(&g->combat,&victim->entity,&source->entity,NULL,1000,&g->combat_ops)==0);
        CHECK(g->combat.milestones[0].enemy_kills[0]==1 && g->combat.milestones[1].enemy_kills[0]==2);
        source->achievement_prion_owner=1;reset_enemy(victim,0xcd,1);
        CHECK(ssa_combat_runtime_damage(&g->combat,&victim->entity,&source->entity,NULL,1000,&g->combat_ops)==0);
        CHECK(g->combat.milestones[0].enemy_kills[0]==2 && g->combat.milestones[0].prion_kills==1);
        source->achievement_prion_owner=0;source->achievement_strike_owner=2;g->combat.coop_strike_casters[source_slot]=2;
        reset_enemy(source,0xe3,100);reset_enemy(victim,0xcd,1);
        CHECK(ssa_combat_runtime_damage(&g->combat,&victim->entity,&source->entity,&victim->entity,1000,&g->combat_ops)==0);
        CHECK(g->combat.milestones[1].enemy_kills[0]==3 && !g->combat.milestones[1].strike_kamikazes);
        SsaCoopDigest before,after;CHECK(ssa_coop_native_digest(g,&before)==1);
        SsaCombatMilestones saved[SSA_MAX_PLAYERS];memcpy(saved,g->combat.milestones,sizeof saved);
        memset(g->combat.milestones,0xa5,sizeof g->combat.milestones);
        CHECK(ssa_coop_native_digest(g,&after)==1 && !memcmp(&before,&after,sizeof before));
        memcpy(g->combat.milestones,saved,sizeof saved);
        if(!observer){memcpy(reference,g->combat.milestones,sizeof reference);reference_digest=before;}
        else{CHECK(!memcmp(reference,g->combat.milestones,sizeof reference));CHECK(!memcmp(&reference_digest,&before,sizeof before));}
        CHECK(ssa_coop_session_close(&session)==1);
    }
}
int main(int argc,char **argv){CHECK(argc==3);size_t rn,n;uint8_t *rom=read_file(argv[1],&rn),*bytes=read_file(argv[2],&n);
    SsaCoopPreview *base=calloc(1,sizeof *base);CHECK(base && ssa_coop_preview_load(base,bytes,n)==1);
    weapon_kills(base,rom,rn);prion_kill(base,rom,rn,0xce);prion_kill(base,rom,rn,0xcf);
    time_strike_use(base,rom,rn);personal_coop_kills(bytes,n,rom,rn);
    ssa_coop_preview_free(base);free(base);free(bytes);free(rom);printf("PASS achievement gameplay: %u checks\n",checks);return 0;
}
