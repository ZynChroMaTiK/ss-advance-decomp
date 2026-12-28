/* Use the established room/descriptor helpers; retain their original suite. */
#define main old_difficulty_main
#include "test_coop_difficulty.c"
#undef main
#undef CHECK
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"blast line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void relocate(SsaNativeGame *g,SsaEntity *e,int x,int y){
    CHECK(ssa_world_remove(&g->world,e)==1);e->body.x=x*65536;e->body.y=y*65536;
    CHECK(ssa_world_insert(&g->world,e)==1);e->body.z=e->body.floor*65536;
}
static void solo_cases(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    static const unsigned radii[12]={32,64,48,25,50,70,48,56,32,90,128,128};
    static const unsigned heights[12]={120,140,152,90,140,170,210,180,66,138,186,186};
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    for(unsigned revision=0;revision<=SSA_ENEMY_BALANCE_SE1;++revision){
        CHECK(ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
        CHECK(ssa_native_game_balance(g,revision,ssa_balance_classic(revision)?2:1,0)==1);
        SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];CHECK(a->owned);
        SsaEntity source={0};source.owner=&g->world;source.type=0x65;source.sector=a->entity.sector;
        source.body.x=1472*65536;source.body.y=512*65536;
        place(g,0,2500,512);
        for(unsigned type=0xcd;type<=0xd8;++type)for(unsigned lethal=0;lethal<2;++lethal){
            a->entity.type=(uint16_t)type;a->entity.radius=(int32_t)radii[type-0xcd]*65536;
            a->entity.body.height=(int32_t)heights[type-0xcd]*65536;
            relocate(g,&a->entity,1536,512);a->entity.body.flags=2;a->activation.health=lethal?1:500;
            a->entity.blast_x=a->entity.blast_y=0;
            CHECK(ssa_combat_runtime_explode(&g->combat,&source,&source,&g->players[0].entity,0x20000,64,1,&g->combat_ops)==0);
            unsigned pushed=ssa_balance_blast(revision) && type<=0xd6 &&
                (ssa_balance_sized_blast(revision) || radii[type-0xcd]<=50) &&
                !(revision>=SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD && type==0xcd && lethal);
            CHECK((a->entity.blast_x>0)==pushed && !a->entity.blast_y);
            CHECK((a->activation.health==0)==lethal);
            if(pushed){int32_t z=a->entity.body.z,x=a->entity.body.x,impulse=a->entity.blast_x;
                if(lethal)a->entity.body.flags|=0x20;
                CHECK(ssa_world_blast_step(&g->world,&a->entity,1)==0 && a->entity.body.x>x && a->entity.body.z==z && a->entity.blast_x<impulse);
                CHECK(ssa_world_blast_step(&g->world,&a->entity,100)==0 && !a->entity.blast_x && !a->entity.blast_y);
            }
        }
        ssa_native_game_free(g);
    }
    for(unsigned lethal=0;lethal<2;++lethal)for(unsigned kamikaze=0;kamikaze<2;++kamikaze){
        CHECK(ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
        CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1,2,0)==1);
        for(unsigned i=0;i<100;++i)if(g->spawn.actors[i].owned)CHECK(ssa_script_spawn_release(&g->spawn,i)==0);
        place(g,0,1536,512);SsaPlayerSpawn *p=&g->players[0];p->entity.body.flags=0x18;
        p->inventory.health=p->entity_health=lethal?1:500;p->inventory.stat_c4=p->inventory.stat_c6=0;
        SsaEntity source={0};source.owner=&g->world;source.type=kamikaze?0xcd:0x65;source.body.x=1472*65536;source.body.y=512*65536;
        CHECK(ssa_combat_runtime_explode(&g->combat,&source,&source,kamikaze?NULL:&p->entity,0x20000,64,1,&g->combat_ops)==0);
        CHECK(p->entity.blast_x>0 && !p->entity.blast_y && (p->inventory.health==0)==lethal);
        int32_t x=p->entity.body.x,z=p->entity.body.z;
        for(unsigned i=0;i<4;++i)CHECK(ssa_native_game_tick(g)==1);
        CHECK(p->entity.body.x>x && p->motion.x==p->entity.body.x && p->entity.body.z==z);
        if(lethal)CHECK((p->entity.body.flags&0x20) && (p->motion.movement.flags&0x10));
        /* Wall collision and substeps also apply to nonblocking corpse sprites. */
        for(unsigned i=0;i<200;++i){p->entity.blast_x=SSA_WORLD_BLAST_MAX_SPEED;CHECK(ssa_world_blast_step(&g->world,&p->entity,1)==0);}
        CHECK(p->entity.body.x<4096*65536 && !p->entity.blast_x);
        ssa_native_game_free(g);
    }
    free(g);
}
static int32_t sized_hit(SsaNativeGame *g,SsaScriptActor *a,unsigned revision,unsigned radius,unsigned height,unsigned damage){
    CHECK(ssa_native_game_balance(g,revision,2,0)==1);
    relocate(g,&a->entity,1536,512);a->entity.type=0xcd;
    a->entity.radius=(int32_t)radius*65536;a->entity.body.height=(int32_t)height*65536;
    a->entity.body.flags=2;a->activation.health=10000;a->entity.blast_x=a->entity.blast_y=0;
    SsaEntity source={0};source.owner=&g->world;source.type=0x65;source.body.x=1472*65536;source.body.y=512*65536;
    CHECK(ssa_combat_runtime_explode(&g->combat,&source,&source,&g->players[0].entity,0x20000,damage,1,&g->combat_ops)==0);
    CHECK(!a->entity.blast_y);return a->entity.blast_x;
}
static void size_cases(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    CHECK(ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
    SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];CHECK(a->owned);place(g,0,3000,512);
    int32_t old=sized_hit(g,a,SSA_ENEMY_BALANCE_SE1_BLAST_OLD,32,120,100);
    int32_t current=sized_hit(g,a,SSA_ENEMY_BALANCE_SE1,32,120,100);
    CHECK(current>old*3 && current<old*4);
    int32_t wider=sized_hit(g,a,SSA_ENEMY_BALANCE_SE1,64,120,100);
    int32_t taller=sized_hit(g,a,SSA_ENEMY_BALANCE_SE1,32,240,100);
    CHECK(wider>0 && wider==taller && current>=wider*2 && current<=wider*2+1);
    int32_t weak=sized_hit(g,a,SSA_ENEMY_BALANCE_SE1,32,120,32);
    int32_t strong=sized_hit(g,a,SSA_ENEMY_BALANCE_SE1,32,120,128);
    CHECK(strong>=weak*2 && strong<=weak*2+4); /* Fourfold damage, twofold impulse. */
    CHECK(sized_hit(g,a,SSA_ENEMY_BALANCE_SE1,8,8,100)==SSA_WORLD_BLAST_MAX_SPEED);
    static const unsigned sizes[10][2]={{32,120},{64,140},{48,152},{25,90},{50,140},{70,170},{48,210},{56,180},{32,66},{90,138}};
    for(unsigned i=0;i<10;++i){int32_t speed=sized_hit(g,a,SSA_ENEMY_BALANCE_SE1,sizes[i][0],sizes[i][1],100);
        int32_t before=a->entity.body.x,z=a->entity.body.z;CHECK(speed>0);
        CHECK(ssa_world_blast_step(&g->world,&a->entity,100)==0 && a->entity.body.z==z && !a->entity.blast_x);
        printf("size blast %02x radius%u height%u: speed %.3f, travel %.3f\n",0xcd+i,sizes[i][0],sizes[i][1],speed/65536.0,(a->entity.body.x-before)/65536.0);
    }
    ssa_native_game_free(g);free(g);
}
static void team_cases(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    for(unsigned revision=SSA_ENEMY_BALANCE_SE1_OLD;revision<=SSA_ENEMY_BALANCE_SE1;++revision)
    for(unsigned friendly=0;friendly<2;++friendly)for(unsigned lethal=0;lethal<2;++lethal){
        uint8_t id[32],*bytes=NULL;size_t n=0;SsaCoopDigest expected;
        CHECK(ssa_coop_preview_launch_revision(base,0,22,2,revision,id,&bytes,&n)==1);
        SsaCoopPreview p={0};CHECK(ssa_coop_preview_load(&p,bytes,n)==1 && p.balance_revision==revision);
        uint8_t again[32],*copy=NULL;size_t copy_size=0;
        CHECK(ssa_coop_preview_launch(&p,0,again,&copy,&copy_size)==1 && copy_size==n && !memcmp(copy,bytes,n) && !memcmp(id,again,32));
        free(copy);ssa_coop_preview_free(&p);
        for(unsigned observer=0;observer<2;++observer){SsaCoopSession *s=NULL;
            CHECK(ssa_coop_session_open(&s,bytes,n,0,observer,rom,rn,NULL)==1);
            CHECK(ssa_coop_session_lifecycle_start(s,1,0)==1);
            CHECK(ssa_coop_session_friendly_fire_set(s,2,0,friendly)==1);
            unsigned generation=2+friendly;
            SsaNativeGame *g=ssa_coop_session_game(s);SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];
            CHECK(a->owned);place(g,0,2500,512);place(g,1,1536,512);
            SsaPlayerSpawn *victim=&g->players[1];victim->inventory.health=victim->entity_health=lethal?1:500;
            victim->inventory.stat_c4=victim->inventory.stat_c6=0;victim->entity.body.flags=0x18;
            uint16_t original_type=a->entity.type;a->entity.type=0x65;relocate(g,&a->entity,1472,512);
            CHECK(ssa_combat_runtime_explode(&g->combat,&a->entity,&a->entity,&g->players[0].entity,0x20000,64,1,&g->combat_ops)==0);
            CHECK((victim->entity.blast_x>0)==(friendly && ssa_balance_blast(revision)));
            CHECK((victim->inventory.health==0)==(friendly && lethal));
            a->entity.type=original_type;relocate(g,&a->entity,3000,512);
            int32_t x=victim->entity.body.x;SsaCoopMoveCommand cmd[2]={{0}};cmd[0].controls_enabled=cmd[1].controls_enabled=1;
            for(unsigned tick=0;tick<5;++tick)CHECK(ssa_coop_session_step(s,generation,tick,cmd,2)==1);
            CHECK((victim->entity.body.x>x)==(friendly && ssa_balance_blast(revision)));
            if(friendly && lethal)CHECK(victim->entity.body.flags&0x20);
            SsaCoopDigest digest;CHECK(ssa_coop_session_digest(s,generation,5,&digest)==1);
            if(observer)CHECK(!memcmp(digest.value,expected.value,32));else expected=digest;
            if(ssa_balance_blast(revision)){++victim->entity.blast_x;SsaCoopDigest changed;
                CHECK(ssa_coop_session_digest(s,generation,5,&changed)==1 && memcmp(changed.value,digest.value,32));--victim->entity.blast_x;}
            if(friendly && lethal){g->damage.god_mode=1;g->enemy_speeds[0]=0;
                for(unsigned tick=5;tick<305;++tick)CHECK(ssa_coop_session_step(s,generation,tick,cmd,2)==1);
                victim->entity.blast_x=65536;
                CHECK(ssa_coop_session_respawn(s,generation,305,1)==1 && victim->inventory.health>0 && !victim->entity.blast_x && !victim->entity.blast_y);
            }
            CHECK(ssa_coop_session_close(&s)==1);
        }
        free(bytes);
    }
}
static void original_descriptors(const uint8_t *rom,size_t rn){
    uint8_t *bytes=NULL;size_t n=0;SsaCoopPreview *base=calloc(1,sizeof *base);CHECK(base);
    CHECK(ssa_coop_preview_original(rom,rn,2,&bytes,&n,NULL)==1);
    CHECK(ssa_coop_preview_load(base,bytes,n)==1);free(bytes);
    for(unsigned d=0;d<6;++d){uint8_t previous[32];
        for(unsigned revision=SSA_ENEMY_BALANCE_SE1_OLD;revision<=SSA_ENEMY_BALANCE_SE1;++revision){
            uint8_t id[32],again[32],*copy=NULL;size_t copy_size=0;bytes=NULL;
            CHECK(ssa_coop_preview_launch_revision(base,6,22,d,revision,id,&bytes,&n)==1);
            SsaCoopPreview p={0};CHECK(ssa_coop_preview_load(&p,bytes,n)==1 && p.original && p.balance_revision==revision && p.difficulty==d);
            CHECK(ssa_coop_preview_launch(&p,6,again,&copy,&copy_size)==1 && copy_size==n && !memcmp(bytes,copy,n) && !memcmp(id,again,32));
            if(revision>SSA_ENEMY_BALANCE_SE1_OLD)CHECK(memcmp(id,previous,32));
            memcpy(previous,id,32);
            free(copy);free(bytes);ssa_coop_preview_free(&p);
        }
    }
    ssa_coop_preview_free(base);free(base);
}
static void live_blasts(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    for(unsigned revision=SSA_ENEMY_BALANCE_SE1_SHOTGUN_OLD;revision<=SSA_ENEMY_BALANCE_SE1;++revision)
    for(unsigned kamikaze=0;kamikaze<2;++kamikaze){
        CHECK(ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
        CHECK(ssa_native_game_balance(g,revision,2,0)==1);
        g->enemy_speeds[0]=0;g->keep_corpses=1;
        SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];
        CHECK(a->owned); /* Authored encounter starts dormant until its delay. */
        relocate(g,&a->entity,1536,512);place(g,0,1536,128);
        g->players[0].motion.movement.heading=0;g->players[0].motion.facing=0;
        g->players[0].inventory.weapons=1023;g->players[0].inventory.ammo[5]=100;
        CHECK(ssa_native_game_select_weapon(g,6)==1);
        for(unsigned tick=0;tick<90;++tick)CHECK(ssa_native_game_tick(g)==1);
        CHECK(a->entity.type==0xcd && a->activation.state==1 && a->activation.health>0);
        if(kamikaze){place(g,0,1536,624);g->players[0].inventory.health=g->players[0].entity_health=1;
            g->players[0].inventory.stat_c4=g->players[0].inventory.stat_c6=0;g->players[0].entity.body.flags=0x18;
        }else{a->activation.health=1;CHECK(ssa_pc_input_runtime_button(&g->input_runtime,1,1)==1);}
        unsigned fixed=!kamikaze && revision>=SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD;
        unsigned pushed=0,killed=0;int32_t before=kamikaze?g->players[0].entity.body.y:a->entity.body.y;
        for(unsigned tick=0;tick<180;++tick){CHECK(ssa_native_game_tick(g)==1);
            if(!kamikaze && tick==0)CHECK(ssa_pc_input_runtime_button(&g->input_runtime,1,0)==1);
            SsaEntity *e=kamikaze?&g->players[0].entity:&a->entity;
            pushed|=e->blast_x || e->blast_y;
            killed|=kamikaze?g->players[0].inventory.health==0:a->activation.health==0;
            if(killed && (fixed || e->body.y>before) && (e->body.flags&0x20))break;
        }
        CHECK(pushed==!fixed && killed);
        SsaEntity *e=kamikaze?&g->players[0].entity:&a->entity;
        CHECK((fixed?e->body.y==before:e->body.y>before) && (e->body.flags&0x20));
        if(!kamikaze){CHECK(g->weapon_game.shots[5]>0);
            for(unsigned tick=0;tick<500;++tick)CHECK(ssa_native_game_tick(g)==1);
            CHECK(!a->owned && g->corpse_count==1 &&
                (fixed?g->corpses[0].entity.body.y==before:g->corpses[0].entity.body.y>before));
            CHECK(!g->corpses[0].entity.blast_x && !g->corpses[0].entity.blast_y);
        }
        ssa_native_game_free(g);
    }
    free(g);
}
int main(int argc,char **argv){CHECK(argc==3);size_t rn,n;uint8_t *rom=read_file(argv[1],&rn),*bytes=read_file(argv[2],&n);
    SsaCoopPreview *base=calloc(1,sizeof *base);CHECK(base && ssa_coop_preview_load(base,bytes,n)==1);
    solo_cases(base,rom,rn);size_cases(base,rom,rn);team_cases(base,rom,rn);live_blasts(base,rom,rn);original_descriptors(rom,rn);
    ssa_coop_preview_free(base);free(base);free(bytes);free(rom);
    printf("PASS Classic blast: %u checks; old modes, all enemy sizes, lethal/live sprites, walls, FF, both observers and digest state\n",checks);return 0;
}
