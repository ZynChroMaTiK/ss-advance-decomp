#define main old_difficulty_main
#include "test_coop_difficulty.c"
#undef main
#undef CHECK
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"kamikaze line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static int32_t death_x[4],death_y[4];
static unsigned fixed_death[4];
static void move_actor(SsaNativeGame *g,SsaScriptActor *a,int x,int y){
    CHECK(ssa_world_remove(&g->world,&a->entity)==1);a->entity.body.x=x*65536;a->entity.body.y=y*65536;
    CHECK(ssa_world_insert(&g->world,&a->entity)==1);a->entity.body.z=a->entity.body.floor*65536;
}
static void parked(SsaNativeGame *g,unsigned reverse,unsigned health){
    CHECK(g->custom.count==5);g->enemy_speeds[0]=0;g->keep_corpses=1;g->damage.god_mode=1;
    for(unsigned i=0;i<g->player_count;++i)place(g,i,3500,i?880:128);
    for(unsigned i=0;i<4;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];
        fixed_death[i]=0;
        CHECK(a->owned && a->entity.type==0xcd && a->activation.state==1 && a->activation.health==(int)health);
        move_actor(g,a,800+(reverse?3-i:i)*240,512);
    }
}
static void seed(SsaNativeGame *g,unsigned reverse){
    SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+(reverse?3:0)];
    if(g->damage.alternate_balance>=SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD){a->entity.blast_x=6*65536;a->entity.blast_y=-4*65536;}
    CHECK(ssa_combat_runtime_damage(&g->combat,&a->entity,&g->players[0].entity,NULL,1000,&g->combat_ops)==0);
    CHECK(a->activation.health==0);
    if(g->damage.alternate_balance>=SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD){unsigned i=reverse?3:0;
        CHECK(!a->entity.blast_x && !a->entity.blast_y);
        fixed_death[i]=1;death_x[i]=a->entity.body.x;death_y[i]=a->entity.body.y;}
}
static void dead(SsaNativeGame *g,unsigned count){
    unsigned n=0;for(unsigned i=0;i<4;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];
        n+=a->activation.health==0 && a->activation.state==2 && !!(a->entity.body.flags&0x20);}
    CHECK(n==count && g->damage.enemy_kills[0]==count);
}
static void fixed_deaths(SsaNativeGame *g,unsigned reverse){
    (void)reverse;
    if(g->damage.alternate_balance<SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD)return;
    for(unsigned i=0;i<4;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];
        if(a->activation.health>0)continue;
        /* A surviving earlier blast may move a living victim before it dies.
         * Its first death position, rather than its spawn position, is fixed. */
        if(!fixed_death[i]){fixed_death[i]=1;death_x[i]=a->entity.body.x;death_y[i]=a->entity.body.y;}
        CHECK(a->entity.body.x==death_x[i] && a->entity.body.y==death_y[i]);
        CHECK(!a->entity.blast_x && !a->entity.blast_y);
    }
}
static void solo(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    for(unsigned revision=SSA_ENEMY_BALANCE_SE1_SIZE_OLD;revision<=SSA_ENEMY_BALANCE_SE1;++revision)
    for(unsigned d=0;d<6;++d)for(unsigned reverse=0;reverse<2;++reverse){
        CHECK(ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
        CHECK(ssa_native_game_balance(g,revision,d,0)==1);g->enemy_speeds[0]=0;g->damage.god_mode=1;
        for(unsigned tick=0;tick<90;++tick)CHECK(ssa_native_game_tick(g)==1);
        parked(g,reverse,ssa_balance_kamikaze_health(revision));seed(g,reverse);
        for(unsigned tick=0;tick<20;++tick){CHECK(ssa_native_game_tick(g)==1);fixed_deaths(g,reverse);}
        /* Tourist's old doubled damage could already chain at this spacing. */
        unsigned count=ssa_balance_kamikaze(revision) || d==0?4:1;dead(g,count);
        for(unsigned tick=0;tick<60;++tick){CHECK(ssa_native_game_tick(g)==1);fixed_deaths(g,reverse);}dead(g,count);
        ssa_native_game_free(g);
    }
    free(g);
}
static void proximity(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    for(unsigned d=0;d<6;++d){
        CHECK(ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
        CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1,d,0)==1);g->enemy_speeds[0]=0;g->damage.god_mode=1;
        for(unsigned tick=0;tick<90;++tick)CHECK(ssa_native_game_tick(g)==1);parked(g,0,30);
        SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];place(g,0,800,624);
        a->entity.blast_x=65536;a->entity.blast_y=0;
        CHECK(a->activation.health==30 && ssa_native_game_tick(g)==1);
        CHECK(a->activation.state==2 && (a->entity.body.flags&0x20) && !a->entity.blast_x && !a->entity.blast_y);
        int32_t x=a->entity.body.x,y=a->entity.body.y;
        for(unsigned tick=0;tick<60;++tick){CHECK(ssa_native_game_tick(g)==1);
            CHECK(a->owned && a->entity.body.x==x && a->entity.body.y==y && !a->entity.blast_x && !a->entity.blast_y);}
        ssa_native_game_free(g);
    }free(g);
}
static void profile(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    CHECK(ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
    CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1,2,0)==1);g->enemy_speeds[0]=0;g->damage.god_mode=1;
    for(unsigned tick=0;tick<90;++tick)CHECK(ssa_native_game_tick(g)==1);parked(g,0,30);
    SsaScriptActor *source=&g->spawn.actors[g->custom.first_slot],*target=source+1;
    g->hud_style=SSA_HUD_CLASSIC;g->vertical_aim=g->player.free_aim=0;
    g->player.view.third_person=0;g->weapon.controller.aim_slope=0;
    place(g,0,800,400);g->players[0].motion.facing=0;g->players[0].motion.movement.heading=0;
    CHECK(ssa_native_game_prepare_view(g)==1 && g->crosshair_health==30 && g->crosshair_maximum==30);
    place(g,0,3500,128);
    for(unsigned i=2;i<4;++i)move_actor(g,source+i,3000+i*100,512);
    static const unsigned distances[]={0,176,177,288,300,511,512,600},amounts[]={60,60,58,40,36,0,0,0};
    for(unsigned i=0;i<8;++i){move_actor(g,target,832+distances[i],512);target->activation.health=500;target->entity.body.flags=2;
        CHECK(ssa_combat_runtime_explode(&g->combat,&source->entity,&source->entity,NULL,0x20000,30,1,&g->combat_ops)==0);
        CHECK(target->activation.health==500-(int)amounts[i]);}
    /* The chain bonus is exclusive to kamikaze victims. Other enemy/player
     * damage and normal weapon durability retain the original values. */
    move_actor(g,target,1132,512);target->entity.type=0xce;
    target->activation.health=500;target->entity.body.flags=2;
    CHECK(ssa_combat_runtime_explode(&g->combat,&source->entity,&source->entity,NULL,0x20000,30,1,&g->combat_ops)==0);
    CHECK(target->activation.health==482);target->entity.type=0xcd;
    target->activation.health=30;target->entity.body.flags=2;
    CHECK(ssa_combat_runtime_damage(&g->combat,&target->entity,&g->players[0].entity,NULL,20,&g->combat_ops)==0);
    CHECK(target->activation.health==10);
    move_actor(g,target,3000,800);place(g,0,1132,512);
    g->damage.god_mode=0;SsaPlayerSpawn *player=&g->players[0];
    player->inventory.health=player->entity_health=500;player->inventory.stat_c4=player->inventory.stat_c6=0;player->entity.body.flags=0x18;
    CHECK(ssa_combat_runtime_explode(&g->combat,&source->entity,&source->entity,NULL,0x20000,30,1,&g->combat_ops)==0);
    CHECK(player->inventory.health==482);g->damage.god_mode=1;place(g,0,3500,128);
    move_actor(g,target,1232,512);target->activation.health=30;target->entity.body.flags=2;
    unsigned kills=g->damage.enemy_kills[0];
    for(unsigned hit=0;hit<3;++hit){CHECK(ssa_combat_runtime_explode(&g->combat,&source->entity,&source->entity,NULL,0x20000,30,1,&g->combat_ops)==0);
        CHECK(target->activation.health==(hit?0:10));}
    CHECK(g->damage.enemy_kills[0]==kills+1);
    move_actor(g,target,1040,512);target->activation.health=500;target->entity.body.flags=2;
    uint8_t *sector=(uint8_t*)g->map.data+g->map.sectors+20;uint8_t saved[4];memcpy(saved,sector,4);
    sector[2]=sector[3]=0; /* Closed portal: none of the three body rays pass. */
    CHECK(ssa_combat_runtime_explode(&g->combat,&source->entity,&source->entity,NULL,0x20000,30,1,&g->combat_ops)==0);
    CHECK(target->activation.health==500);memcpy(sector,saved,4);
    sector[0]=64;sector[1]=0; /* Upper sample remains visible over a raised floor. */
    CHECK(ssa_combat_runtime_explode(&g->combat,&source->entity,&source->entity,NULL,0x20000,30,1,&g->combat_ops)==0);
    CHECK(target->activation.health<500);memcpy(sector,saved,4);
    target->activation.health=500;target->entity.body.flags=2;target->entity.body.z=1024*65536;
    CHECK(ssa_combat_runtime_explode(&g->combat,&source->entity,&source->entity,NULL,0x20000,30,1,&g->combat_ops)==0);
    CHECK(target->activation.health==500);
    ssa_native_game_free(g);free(g);
}
static void teams(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    for(unsigned d=0;d<6;++d)for(unsigned ff=0;ff<2;++ff)for(unsigned reverse=0;reverse<2;++reverse){
        uint8_t id[32],*bytes=NULL;size_t n=0;SsaCoopDigest expected;
        CHECK(ssa_coop_preview_launch_revision(base,0,22,d,SSA_ENEMY_BALANCE_SE1,id,&bytes,&n)==1);
        for(unsigned observer=0;observer<2;++observer){SsaCoopSession *s=NULL;
            CHECK(ssa_coop_session_open(&s,bytes,n,0,observer,rom,rn,NULL)==1 && ssa_coop_session_lifecycle_start(s,1,0)==1);
            CHECK(ssa_coop_session_friendly_fire_set(s,2,0,ff)==1);unsigned generation=2+ff;
            SsaNativeGame *g=ssa_coop_session_game(s);g->enemy_speeds[0]=0;g->damage.god_mode=1;
            SsaCoopMoveCommand cmd[2]={{0}};cmd[0].controls_enabled=cmd[1].controls_enabled=1;
            for(unsigned tick=0;tick<90;++tick)CHECK(ssa_coop_session_step(s,generation,tick,cmd,2)==1);
            parked(g,reverse,30);seed(g,reverse);
            for(unsigned tick=90;tick<110;++tick){CHECK(ssa_coop_session_step(s,generation,tick,cmd,2)==1);fixed_deaths(g,reverse);}dead(g,4);
            SsaCoopDigest digest;CHECK(ssa_coop_session_digest(s,generation,110,&digest)==1);
            if(observer)CHECK(!memcmp(digest.value,expected.value,32));else expected=digest;
            CHECK(ssa_coop_session_close(&s)==1);
        }
        free(bytes);
    }
}
int main(int argc,char **argv){CHECK(argc==3);size_t rn,n;uint8_t *rom=read_file(argv[1],&rn),*bytes=read_file(argv[2],&n);
    SsaCoopPreview *base=calloc(1,sizeof *base);CHECK(base && ssa_coop_preview_load(base,bytes,n)==1);
    solo(base,rom,rn);proximity(base,rom,rn);profile(base,rom,rn);teams(base,rom,rn);
    ssa_coop_preview_free(base);free(base);free(bytes);free(rom);
    printf("PASS Classic kamikaze chains: %u checks; six difficulties, both pool orders, full/falloff damage, hurt overlap, walls, vertical range and co-op peers\n",checks);return 0;
}
