#define main old_difficulty_main
#include "test_coop_difficulty.c"
#undef main
#undef CHECK
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"shotgun line%d: %s\n",__LINE__,#x);exit(1);}}while(0)

typedef struct Shot {SsaEntity *target,*source;unsigned weapon,amount;} Shot;
static int shoot(void *p,SsaCombatScope *s){Shot *q=p;return ssa_combat_scope_hitscan(s,q->target,q->source,q->weapon,q->amount);}
static void hit(SsaNativeGame *g,SsaEntity *e,unsigned weapon,unsigned amount){
    Shot q={e,&g->players[0].entity,weapon,amount};CHECK(ssa_combat_scope_run(&g->combat,&g->combat_ops,shoot,&q)==0);
}
static void actor_place(SsaNativeGame *g,SsaScriptActor *a,int x,int y){
    CHECK(ssa_world_remove(&g->world,&a->entity)==1);a->entity.body.x=x*65536;a->entity.body.y=y*65536;
    CHECK(ssa_world_insert(&g->world,&a->entity)==1);a->entity.body.z=a->entity.body.floor*65536;
}
static void reset_target(SsaScriptActor *a,unsigned type,unsigned health){
    a->entity.type=a->script.type=(uint16_t)type;a->entity.body.flags=2;
    a->activation.health=(int16_t)health;a->activation.state=1;
    a->entity.radius=32*65536;a->entity.body.height=120*65536;
    a->entity.blast_x=a->entity.blast_y=0;
}
static void profile(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    CHECK(ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
    SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];CHECK(a->owned);
    actor_place(g,a,1536,512);place(g,0,1536,256);
    for(unsigned revision=0;revision<=SSA_ENEMY_BALANCE_SE1;++revision)
    for(unsigned d=0;d<ssa_balance_count(revision);++d)
    for(unsigned type=0xcd;type<=0xd8;++type)for(unsigned lethal=0;lethal<2;++lethal){
        CHECK(ssa_native_game_balance(g,revision,d,0)==1);reset_target(a,type,lethal?1:500);
        int32_t z=a->entity.body.z,vz=a->entity.body.velocity_z;
        hit(g,&a->entity,3,40);
        CHECK(a->activation.health<(lethal?1:500));
        CHECK(a->entity.blast_y==((revision>=SSA_ENEMY_BALANCE_SE1_SHOTGUN_OLD && type<=0xd6 &&
            !(revision>=SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD && type==0xcd && lethal))?(revision>=SSA_ENEMY_BALANCE_SE1_TUNED_OLD?8:24)*65536:0));
        CHECK(!a->entity.blast_x && a->entity.body.z==z && a->entity.body.velocity_z==vz);
        int32_t kick=a->entity.blast_y;hit(g,&a->entity,3,40);CHECK(a->entity.blast_y==kick); /* Hurt/dead gate. */
    }
    CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1,2,0)==1);
    for(unsigned weapon=1;weapon<=10;++weapon){reset_target(a,0xce,500);hit(g,&a->entity,weapon,40);CHECK(!!a->entity.blast_y==(weapon==3));}
    reset_target(a,0xce,500);hit(g,&a->entity,3,5);CHECK(a->entity.blast_y==1*65536);
    reset_target(a,0xce,500);hit(g,&a->entity,3,70);CHECK(a->entity.blast_y==14*65536);
    reset_target(a,0xce,500);a->entity.radius*=2;hit(g,&a->entity,3,40);CHECK(!a->entity.blast_y);
    reset_target(a,0xce,500);a->entity.body.height*=2;hit(g,&a->entity,3,40);CHECK(a->entity.blast_y==4*65536);
    reset_target(a,0xce,500);a->entity.radius=65536;a->entity.body.height=65536;hit(g,&a->entity,3,40);CHECK(a->entity.blast_y==8*65536);
    reset_target(a,0xce,500);a->entity.blast_y=90*65536;hit(g,&a->entity,3,70);CHECK(a->entity.blast_y==SSA_WORLD_BLAST_MAX_SPEED);
    /* Stock collision envelopes: large targets take damage but gain no
     * shotgun momentum, including lethal hits and pre-existing blast motion. */
    static const unsigned radii[12]={32,64,48,25,50,70,48,56,32,90,70,70};
    static const unsigned heights[12]={120,140,152,90,140,170,210,180,66,138,186,186};
    for(unsigned d=0;d<6;++d)for(unsigned i=0;i<12;++i)for(unsigned lethal=0;lethal<2;++lethal){
        CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1,d,0)==1);
        reset_target(a,0xcd+i,lethal?1:500);a->entity.radius=radii[i]*65536;a->entity.body.height=heights[i]*65536;
        hit(g,&a->entity,3,40);CHECK(a->activation.health<(lethal?1:500));
        unsigned small=i<10 && radii[i]<=50 && !(i==0 && lethal);
        CHECK((a->entity.blast_y>0)==small && a->entity.blast_y<=8*65536 && !a->entity.blast_x);
        if(!small && i){reset_target(a,0xcd+i,lethal?1:500);a->entity.radius=radii[i]*65536;a->entity.body.height=heights[i]*65536;
            a->entity.blast_x=2*65536;a->entity.blast_y=3*65536;
            hit(g,&a->entity,3,70);CHECK(a->entity.blast_x==2*65536 && a->entity.blast_y==3*65536);}
    }
    CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1,2,0)==1);
    reset_target(a,0xce,500);a->entity.radius=50*65536;hit(g,&a->entity,3,40);CHECK(a->entity.blast_y>0);
    reset_target(a,0xce,500);a->entity.radius=50*65536+1;hit(g,&a->entity,3,40);CHECK(!a->entity.blast_y);
    reset_target(a,0xce,500);hit(g,&a->entity,3,0);CHECK(!a->entity.blast_y);
    reset_target(a,0xce,0);hit(g,&a->entity,3,40);CHECK(!a->entity.blast_y);
    reset_target(a,0xce,500);a->entity.body.flags|=0x20;hit(g,&a->entity,3,40);CHECK(!a->entity.blast_y);
    reset_target(a,0xce,500);a->entity.body.flags|=1;hit(g,&a->entity,3,40);CHECK(a->activation.health==500 && !a->entity.blast_y);
    reset_target(a,0xce,500);a->entity.radius=0;hit(g,&a->entity,3,40);CHECK(!a->entity.blast_y);
    reset_target(a,0xce,500);g->combat.arena_authority=1;hit(g,&a->entity,3,40);CHECK(!a->entity.blast_y);g->combat.arena_authority=0;
    reset_target(a,0xce,1);hit(g,&a->entity,3,40);CHECK(!a->activation.health && a->entity.blast_y==8*65536);
    int32_t z=a->entity.body.z;a->entity.body.flags|=0x20;
    CHECK(ssa_world_blast_step(&g->world,&a->entity,1)==0 && a->entity.body.y>512*65536 && a->entity.body.z==z);
    for(unsigned side=0;side<4;++side){reset_target(a,0xce,500);actor_place(g,a,1536,512);
        place(g,0,1536+(side==0?-256:side==1?256:0),512+(side==2?-256:side==3?256:0));
        hit(g,&a->entity,3,40);CHECK(a->entity.blast_x==(side==0?8*65536:side==1?-8*65536:0));
        CHECK(a->entity.blast_y==(side==2?8*65536:side==3?-8*65536:0));}
    ssa_native_game_free(g);free(g);
}
static void solo(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    for(unsigned policy=0;policy<3;++policy)for(unsigned mode=0;mode<2;++mode)
    for(unsigned d=0;d<6;++d)for(unsigned lethal=0;lethal<2;++lethal)for(unsigned aim=0;aim<2;++aim){
        unsigned rev=policy==0?0:policy==1?SSA_ENEMY_BALANCE_SE1_IMPACT_OLD:SSA_ENEMY_BALANCE_SE1;
        CHECK(ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
        SsaSettings prefs=SSA_SETTINGS_DEFAULT;prefs.alternate_balance=!!rev;prefs.alternate_weapons=mode;prefs.vertical_aim=aim;
        CHECK(ssa_native_game_apply_settings(g,&prefs)==1 && ssa_native_game_balance(g,rev,rev?d:ssa_balance_base(SSA_ENEMY_BALANCE_SE1,d),0)==1);
        SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];reset_target(a,0xce,lethal?1:500);
        actor_place(g,a,1536,512);place(g,0,1536,256);g->players[0].motion.facing=0;g->players[0].motion.movement.heading=0;
        g->players[0].inventory.weapons=1023;g->players[0].inventory.ammo[2]=1000;
        CHECK(ssa_native_game_select_weapon(g,3)==1);
        unsigned tick;for(tick=0;tick<160 && a->activation.health==(lethal?1:500);++tick){
            g->weapon_game.players=1;g->weapon_game.ticks=1;g->damage.frame_counter=tick;
            CHECK(ssa_weapon_runtime_step(&g->weapon,&g->weapon_game,tick>=60,tick==60,&g->weapon_ops)==0);
            CHECK(ssa_weapon_runtime_animate(&g->weapon,0,1)==0);
        }
        if(tick==160)fprintf(stderr,"no shot policy%u mode%u aim%u d%u health%d flags%x weapon%u shots%u\n",policy,mode,aim,d,a->activation.health,a->entity.body.flags,g->gameplay.weapon.current,g->weapon.shot_serial);
        CHECK(tick<160 && g->weapon.shot_serial && g->weapon.hits[2]);
        CHECK((a->entity.blast_y>0)==(policy==2) && !a->entity.blast_x);
        if(policy==2){int32_t z=a->entity.body.z;CHECK(ssa_world_blast_step(&g->world,&a->entity,1)==0);
            CHECK(a->entity.body.y>512*65536 && a->entity.body.z==z);}
        ssa_native_game_free(g);
    }free(g);
}
static void teams(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    for(unsigned mode=0;mode<2;++mode)for(unsigned d=0;d<6;++d)for(unsigned lethal=0;lethal<2;++lethal)for(unsigned ff=0;ff<2;++ff){
        uint8_t id[32],*bytes=NULL;size_t n=0;SsaCoopDigest expected;
        CHECK(ssa_coop_preview_launch_revision(base,0,18+(mode?4:0),d,SSA_ENEMY_BALANCE_SE1,id,&bytes,&n)==1);
        for(unsigned observer=0;observer<2;++observer){SsaCoopSession *s=NULL;
            CHECK(ssa_coop_session_open(&s,bytes,n,0,observer,rom,rn,NULL)==1 && ssa_coop_session_lifecycle_start(s,1,0)==1);
            CHECK(ssa_coop_session_friendly_fire_set(s,2,0,ff)==1);unsigned generation=2+ff;
            SsaNativeGame *g=ssa_coop_session_game(s);g->damage.god_mode=1;
            for(unsigned i=0;i<12;++i)g->enemy_speeds[i]=0;
            SsaCoopMoveCommand cmd[2]={{0}};cmd[0].controls_enabled=cmd[1].controls_enabled=1;cmd[1].weapon=3;
            g->players[1].inventory.weapons=1023;g->players[1].inventory.ammo[2]=1000;
            for(unsigned tick=0;tick<90;++tick){CHECK(ssa_coop_session_step(s,generation,tick,cmd,2)==1);cmd[1].weapon=0;}
            SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];reset_target(a,0xce,lethal?1:500);
            actor_place(g,a,1536,512);place(g,0,3000,128);place(g,1,1536,256);
            g->players[1].motion.facing=0;g->players[1].motion.movement.heading=0;
            unsigned tick;for(tick=90;tick<200 && a->activation.health==(lethal?1:500);++tick){
                cmd[1].fire_held=1;cmd[1].fire_pressed=tick==90;
                CHECK(ssa_coop_session_step(s,generation,tick,cmd,2)==1);
            }
            CHECK(tick<200 && a->entity.blast_y>0 && !a->entity.blast_x);
            CHECK(!g->players[0].entity.blast_x && !g->players[0].entity.blast_y && !g->players[1].entity.blast_y);
            int32_t y=a->entity.body.y,z=a->entity.body.z;cmd[1].fire_held=cmd[1].fire_pressed=0;
            for(unsigned i=0;i<4;++i)CHECK(ssa_coop_session_step(s,generation,tick++,cmd,2)==1);
            CHECK(a->entity.body.y>y && a->entity.body.z==z);
            if(lethal)CHECK(!a->activation.health);
            /* Friendly fire may damage teammates, but shotgun momentum is
             * enemy-only in both host configurations. */
            g->damage.god_mode=0;g->players[0].inventory.health=g->players[0].entity_health=500;
            g->players[0].inventory.stat_c4=g->players[0].inventory.stat_c6=0;g->players[0].entity.body.flags=0x18;
            Shot friendly={&g->players[0].entity,&g->players[1].entity,3,40};
            CHECK(ssa_combat_scope_run(&g->combat,&g->combat_ops,shoot,&friendly)==0);
            CHECK((g->players[0].inventory.health<500)==ff && !g->players[0].entity.blast_x && !g->players[0].entity.blast_y);
            SsaCoopDigest digest;CHECK(ssa_coop_session_digest(s,generation,tick,&digest)==1);
            if(observer)CHECK(!memcmp(digest.value,expected.value,32));else expected=digest;
            CHECK(ssa_coop_session_close(&s)==1);
        }free(bytes);
    }
}
static void revisions(const SsaCoopPreview *base){
    SsaCoopPreview *copy=calloc(1,sizeof *copy);CHECK(copy);uint8_t previous[32]={0};
    for(unsigned revision=SSA_ENEMY_BALANCE_SE1_IMPACT_OLD;revision<=SSA_ENEMY_BALANCE_SE1;++revision){
        uint8_t id[32],again[32],*bytes=NULL,*roundtrip=NULL;size_t n=0,size=0;
        CHECK(ssa_coop_preview_launch_revision(base,0,22,2,revision,id,&bytes,&n)==1);
        CHECK(ssa_coop_preview_load(copy,bytes,n)==1 && copy->balance_revision==revision);
        CHECK(ssa_coop_preview_launch_settings(copy,0,22,2,again,&roundtrip,&size)==1 && size==n && !memcmp(bytes,roundtrip,n));
        CHECK(memcmp(previous,id,32));memcpy(previous,id,32);
        ssa_coop_preview_free(copy);free(bytes);free(roundtrip);
    }free(copy);
}
int main(int argc,char **argv){CHECK(argc==3);size_t rn,n;uint8_t *rom=read_file(argv[1],&rn),*bytes=read_file(argv[2],&n);
    SsaCoopPreview *base=calloc(1,sizeof *base);CHECK(base && ssa_coop_preview_load(base,bytes,n)==1);
    profile(base,rom,rn);solo(base,rom,rn);teams(base,rom,rn);revisions(base);ssa_coop_preview_free(base);
    uint8_t *original=NULL;CHECK(ssa_coop_preview_original(rom,rn,2,&original,&n,NULL)==1 && ssa_coop_preview_load(base,original,n)==1);
    revisions(base);ssa_coop_preview_free(base);free(original);free(base);free(bytes);free(rom);
    printf("PASS Classic shotgun: %u checks; Original/Enhanced actual fire, six difficulties, horizontal size-scaled impact and lethal motion, pain/dead/boss/other-weapon exclusions, legacy descriptors, both co-op observers and FF settings\n",checks);return 0;
}
