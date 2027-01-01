/* Actual Prion projectile, native boss/minion controllers and co-op traversal.
 * Authored fixture placement is controlled; no mock damage or AI callback. */
#define SSA_HIDDEN_GAMEPLAY_MAIN old_hidden_gameplay_main
#include "test_hidden_gameplay.c"
#include "ssa/coop_session.h"
#undef CHECK
static unsigned case_type,case_difficulty,case_mode,cases,enemy_hits,drain_deaths;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"boss Prion type%x d%u mode%u line%d: %s\n",case_type,case_difficulty,case_mode,__LINE__,#x);exit(1);}}while(0)
static void advance(SsaNativeGame *g,SsaCoopMoveCommand *cmd,unsigned *tick,SsaCoopSession *session){
    int result=session?ssa_coop_session_step(session,1,*tick,cmd,g->player_count):ssa_native_game_tick(g);
    if(result!=1)fprintf(stderr,"tick%u result%d native line%u\n",*tick,result,g->error_line);
    CHECK(result==1);++*tick;
}
static void schedule(SsaNativeGame *g,SsaCoopMoveCommand *cmd,unsigned *tick,SsaCoopSession *session,unsigned fast){
    SsaScriptActor *b=&g->spawn.actors[g->custom.first_slot];
    b->activation.state=6;b->activation.timer=1000;
    b->animation=(uint16_t)(b->entity.type==0xd7?0x55:0x4f);b->animation_ticks=60;
    b->animation_frame=b->animation_display_frame=b->animation_counter=b->animation_flags=0;
    advance(g,cmd,tick,session);
    CHECK(b->activation.timer==1000-(fast?2:1) && b->animation_counter==(fast?2:1));
    b->animation_flags=1;advance(g,cmd,tick,session);
}
static void legacy_schedule(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    CHECK(ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
    CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1_PRION_OLD,2,0)==1);
    g->damage.god_mode=1;unsigned tick=0;SsaCoopMoveCommand cmd[16]={0};
    for(;tick<80;)advance(g,cmd,&tick,0);
    SsaScriptActor *b=&g->spawn.actors[g->custom.first_slot];CHECK(b->activation.state);
    b->entity.body.flags|=0x400;b->parameter34=30;b->parameter36=0;b->activation.health=6000;
    schedule(g,cmd,&tick,0,0);CHECK(b->activation.health==6000);
    CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1_ACTIVE_PRION_OLD,2,0)==1);
    schedule(g,cmd,&tick,0,1);CHECK(b->activation.health<6000);
    CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1_SLOW_PRION_OLD,2,0)==1);
    b->activation.health=6000;
    b->parameter34=(uint16_t)ssa_balance_prion_drain_period(SSA_ENEMY_BALANCE_SE1_SLOW_PRION_OLD,b->entity.type);
    CHECK(b->parameter34==599);b->parameter36=b->parameter34;
    schedule(g,cmd,&tick,0,1);CHECK(b->activation.health==6000);
    b->parameter36=599;
    /* Full controller scheduling: two steps per frame, no early first drain,
     * one point after 300 active frames, and another after the next 300. */
    g->frame_game.flags|=1;
    for(unsigned i=0;i<10;++i){advance(g,cmd,&tick,0);CHECK(b->parameter36==599 && b->activation.health==6000);}
    g->frame_game.flags&=UINT16_C(0xfffe);
    for(unsigned second=0;second<2;++second){
        for(unsigned frame=0;frame<299;++frame){advance(g,cmd,&tick,0);CHECK(b->activation.health==6000-(int)second);}
        advance(g,cmd,&tick,0);CHECK(b->activation.health==5999-(int)second && b->parameter36==599);
    }
    CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1,2,0)==1);
    b->activation.health=6000;b->parameter34=b->parameter36=3;
    /* Two AI updates per simulation tick: 30 HP per active second. */
    g->frame_game.flags|=1;
    for(unsigned i=0;i<10;++i){advance(g,cmd,&tick,0);CHECK(b->parameter36==3 && b->activation.health==6000);}
    g->frame_game.flags&=UINT16_C(0xfffe);
    for(unsigned frame=0;frame<600;++frame){advance(g,cmd,&tick,0);
        CHECK(b->activation.health==6000-(int)((frame+1)/2) && b->parameter36==(frame&1?3:1));}
    ssa_native_game_free(g);free(g);
}
static void progress(const SsaCoopPreview *base,const uint8_t *rom,size_t rn,unsigned d,unsigned mode){
    SsaCoopPreview *c=calloc(1,sizeof *c);SsaNativeGame *g=NULL;SsaCoopSession *session=NULL;CHECK(c);
    uint8_t id[32],*bytes=NULL;size_t size=0;unsigned tick=0,shooter=mode?1:0;
    CHECK(ssa_coop_preview_launch_revision(base,0,22,d,SSA_ENEMY_BALANCE_SE1,id,&bytes,&size)==1);
    CHECK(ssa_coop_preview_load(c,bytes,size)==1);
    if(mode){CHECK(ssa_coop_session_open(&session,bytes,size,0,mode-1,rom,rn,NULL)==1);
        g=ssa_coop_session_game(session);CHECK(g);}
    else{g=calloc(1,sizeof *g);CHECK(g);
        CHECK(ssa_native_game_init_room(g,rom,rn,c->campaign.maps[0],c->campaign.map_sizes[0])==1);
        CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1,d,0)==1);
        ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
        CHECK(ssa_native_game_select_weapon(g,7)==1);}
    case_difficulty=d;case_mode=mode;unsigned slot=g->custom.first_slot;
    SsaScriptActor *boss=&g->spawn.actors[slot];case_type=boss->entity.type;
    g->damage.god_mode=1;
    /* Disable chase speed but keep controllers and knockback active. Retreat
     * players so the normal nearest-hostile rule selects the minion. */
    for(unsigned i=0;i<12;++i)g->enemy_speeds[i]=0;
    SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<g->player_count;++i){cmd[i].controls_enabled=1;place(g,i,128+(int)i*128,128);}
    place(g,shooter,1880,512);heading(g,shooter,49152);
    for(;tick<140;){unsigned fire=tick==80;
        if(mode){cmd[shooter].weapon=tick?0:7;cmd[shooter].fire_held=cmd[shooter].fire_pressed=fire;}
        else CHECK(ssa_pc_input_runtime_button(&g->input_runtime,1,fire)==1);
        advance(g,cmd,&tick,session);}
    CHECK((boss->entity.body.flags&0x400) && boss->activation.health<6000 && boss->activation.health>=5970);
    case_type=boss->entity.type;
    CHECK(boss->parameter34==3 && boss->parameter36<=3 && g->projectiles.boss_infections[shooter]==1 && g->actor_runtime.fast_boss_prion==1);
    CHECK(ssa_native_game_prepare_view(g)==1);
    if(g->hud.boss_health!=boss->activation.health || g->hud.boss_max_health!=6000)
        fprintf(stderr,"HUD actual%d/%u expected%d/6000 visuals%u present%u boss%p expected%p\n",g->hud.boss_health,g->hud.boss_max_health,boss->activation.health,g->coop_visuals.enabled,g->hud.boss_present,(void *)g->spawn.game.boss,(void *)&boss->entity);
    CHECK(g->hud.boss_health==boss->activation.health && g->hud.boss_max_health==6000);
    unsigned activated=0,chosen=0,projectile=0,damaged=0;int initial=boss->activation.health,minion_health=0;
    SsaScriptActor *minion=&g->spawn.actors[slot+1];
    for(;tick<1800 && !damaged;){
        if(!activated && (g->custom.boss_armed&1))place(g,shooter,2688,256);
        if(!activated && g->custom.activated[1]){
            activated=1;minion_health=minion->activation.health;
            for(unsigned i=0;i<g->player_count;++i)place(g,i,128+(int)i*128,128);
            schedule(g,cmd,&tick,session,1);}
        SsaEntity *target=g->enemies.navigation[slot].target;
        if(target && !(target->body.flags&0x10) && target->type>=0xcd && target->type<=0xd8)chosen=1;
        if(chosen)for(unsigned i=0;i<100;++i)if(g->projectiles.active[i] &&
            g->projectiles.projectiles[i].source==&boss->entity && g->spawn.actors[i].entity.type==0x6a)projectile=1;
        advance(g,cmd,&tick,session);
        if(activated && minion->activation.health<minion_health)damaged=1;
    }
    fprintf(stdout,"boss%x d%u mode%u tick%u hp%d phase%u armed%u chosen%u shot%u enemy HP%d->%d kills%u\n",case_type,d,mode,tick,boss->activation.health,g->spawn.game.boss_phase,g->custom.boss_armed,chosen,projectile,minion_health,minion->activation.health,g->combat.milestones[shooter].prion_kills);fflush(stdout);
    if(!damaged)for(unsigned i=0;i<g->custom.count;++i){
        SsaScriptActor *a=&g->spawn.actors[slot+i];
        fprintf(stderr,"actor%u type%x health%d flags%x state%u pos%d,%d,%d hits%u\n",i,a->entity.type,a->activation.health,a->entity.body.flags,a->activation.state,a->entity.body.x/65536,a->entity.body.y/65536,a->entity.body.z/65536,a->entity.type>=0xcd && a->entity.type<=0xd8?g->damage.enemy_hits[a->entity.type-0xcd]:0);}
    CHECK(activated && chosen && projectile && damaged);
    CHECK(boss->activation.health>0 && boss->activation.health<initial);++enemy_hits;
    if(mode){SsaCoopDigest digest,changed;CHECK(ssa_coop_native_digest(g,&digest)==1);
        static SsaCoopDigest reference;if(mode==1)reference=digest;else CHECK(!memcmp(&reference,&digest,sizeof digest));
        SsaEnemyBoss *controller=&g->enemies.bosses[slot];unsigned waiting=controller->prion_wait;
        controller->prion_wait^=1;
        CHECK(ssa_coop_native_digest(g,&changed)==1 && memcmp(&digest,&changed,sizeof digest));
        controller->prion_wait=2;CHECK(!ssa_coop_melee_valid(g,slot));controller->prion_wait=(uint8_t)waiting;
        uint16_t remaining=boss->parameter36;
        boss->parameter36=4;CHECK(!ssa_coop_conversion_valid(g,boss));boss->parameter36=remaining;
        boss->parameter34=30;CHECK(!ssa_coop_conversion_valid(g,boss));boss->parameter34=3;
        g->actor_runtime.fast_boss_prion=0;CHECK(!ssa_coop_prion_policy_valid(g));g->actor_runtime.fast_boss_prion=1;
        CHECK(ssa_coop_melee_valid(g,slot) && ssa_coop_prion_policy_valid(g));}
    /* Ordinary player damage must decrease HP, then a lethal hit must be
     * processed from every live boss phase, including turning and hurt. */
    boss->entity.body.flags&=UINT16_C(0xfffe);boss->activation.health=1000;
    CHECK(ssa_combat_runtime_damage(&g->combat,&boss->entity,&g->players[shooter].entity,NULL,40,&g->combat_ops)==0);
    CHECK(boss->activation.health<1000 && boss->activation.health>0);
    boss->activation.state=(uint8_t)(d+1);boss->entity.body.flags&=UINT16_C(0xfffe);
    boss->activation.health=(int16_t)(d&1?1:30);boss->parameter36=0;
    if(d==5)boss->animation_flags=1;
    unsigned kills=g->damage.enemy_kills[case_type-0xcd];
    if(!(d&1)){
        CHECK(ssa_combat_runtime_damage(&g->combat,&boss->entity,&g->players[shooter].entity,NULL,40,&g->combat_ops)==0);
        CHECK(!boss->activation.health);}
    for(unsigned i=0;i<3 && boss->activation.state!=7;++i)advance(g,cmd,&tick,session);
    CHECK(boss->activation.state==7 && !boss->activation.health && boss->group_released);
    CHECK(g->damage.enemy_kills[case_type-0xcd]==kills+(d&1?0:1));drain_deaths+=d&1;
    for(unsigned i=0;i<120;++i)advance(g,cmd,&tick,session);
    CHECK(!overlays(g));++cases;
    if(session)CHECK(ssa_coop_session_close(&session)==1);else{ssa_native_game_free(g);free(g);}
    ssa_coop_preview_free(c);free(c);free(bytes);
}
static void hud_scale(void){
    SsaHudSpriteState old={0},boosted={0};old.boss_present=boosted.boss_present=1;boosted.boss_max_health=6000;
    for(int health=0;health<=3000;health+=30){
        old.boss_health=(int16_t)health;boosted.boss_health=(int16_t)(health*2);
        CHECK(ssa_hud_boss_percent(&old)==ssa_hud_boss_percent(&boosted));
        SsaWeaponObject a={0},b={0};a.type=b.type=15;a.animation=b.animation=0x55;
        CHECK(ssa_hud_sprite_step(&a,&old)==1 && ssa_hud_sprite_step(&b,&boosted)==1);
        CHECK(a.scale_x==b.scale_x && a.x==b.x && a.y==b.y);
    }
}
static void boss_packages(const SsaCoopPreview *base){
    SsaCoopPreview *loaded=calloc(1,sizeof *loaded);CHECK(loaded);
    const unsigned revisions[]={SSA_ENEMY_BALANCE_SE1_PRION_OLD,SSA_ENEMY_BALANCE_SE1_ACTIVE_PRION_OLD,SSA_ENEMY_BALANCE_SE1_SLOW_PRION_OLD,SSA_ENEMY_BALANCE_SE1_FAST_PRION_OLD,SSA_ENEMY_BALANCE_SE1};
    const char *original[]={"SSACOR13","SSACOR17","SSACOR18","SSACOR19","SSACOR20"},*custom[]={"SSACSP15","SSACSP16","SSACSP17","SSACSP18","SSACSP19"};
    uint8_t identities[sizeof revisions/sizeof revisions[0]][32];
    for(unsigned i=0;i<sizeof revisions/sizeof revisions[0];++i){unsigned revision=revisions[i];
        uint8_t *bytes=NULL,id[32];size_t size=0;
        CHECK(ssa_coop_preview_launch_revision(base,0,22,2,revision,identities[i],&bytes,&size)==1);
        CHECK(ssa_coop_preview_load(loaded,bytes,size)==1 && loaded->balance_revision==revision);
        CHECK(ssa_coop_preview_launch_settings(loaded,0,22,2,id,NULL,NULL)==1 && !memcmp(id,identities[i],32));
        if(base->original && !base->original_rescue)CHECK(!memcmp(bytes,original[i],8));
        if(!base->original){unsigned matches=0;for(size_t j=0;j+8<=size;++j)matches+=!memcmp(bytes+j,custom[i],8);CHECK(matches==1);}
        for(unsigned previous=0;previous<i;++previous)CHECK(memcmp(identities[previous],identities[i],32));
        ssa_coop_preview_free(loaded);free(bytes);
    }
    CHECK(memcmp(identities[0],identities[1],32));free(loaded);
}
int main(int argc,char **argv){
    CHECK(argc==4);hud_scale();size_t rn,n;uint8_t *rom=read_file(argv[1],&rn);
    for(unsigned revision=0;revision<=SSA_ENEMY_BALANCE_SE1;++revision)
        for(unsigned type=0xcd;type<=0xd8;++type)
            CHECK(ssa_balance_prion_drain_period(revision,type)==(type>=0xd7 && revision>=14?3u:type>=0xd7 && revision==13?599u:30u));
    uint8_t *original=NULL;size_t original_size=0;SsaCoopPreview base_original={0};
    CHECK(ssa_coop_preview_original(rom,rn,2,&original,&original_size,NULL)==1);
    CHECK(ssa_coop_preview_load(&base_original,original,original_size)==1);
    for(unsigned rescue=0;rescue<4;++rescue){base_original.original_rescue=rescue;boss_packages(&base_original);}
    ssa_coop_preview_free(&base_original);free(original);
    for(unsigned file=2;file<4;++file){uint8_t *data=read_file(argv[file],&n);SsaCoopPreview *base=calloc(1,sizeof *base);
        CHECK(base && ssa_coop_preview_load(base,data,n)==1);
        boss_packages(base);
        legacy_schedule(base,rom,rn);
        for(unsigned d=0;d<6;++d)for(unsigned mode=0;mode<3;++mode)progress(base,rom,rn,d,mode);
        ssa_coop_preview_free(base);free(base);free(data);}
    free(rom);printf("PASS boss Prion: %u checks, %u cases, %u enemies damaged, %u drain deaths; both bosses/all difficulties/solo/both co-op observers, health bars and all live death states\n",checks,cases,enemy_hits,drain_deaths);return 0;
}
