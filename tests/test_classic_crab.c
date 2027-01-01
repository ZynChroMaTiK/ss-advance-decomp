/* Use the two-player Hermit Crabuloid room from scripts/test-coop-melee.py.
 * Fire down the room at the wall while the crab is out of proximity range. */
#define main difficulty_baseline_main
#include "test_coop_difficulty.c"
#undef main
#include "../src/coop_digest_internal.h"
#undef CHECK
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"crab line %d: %s\n",__LINE__,#x);exit(1);}}while(0)

static void relocate(SsaNativeGame *g,SsaEntity *e,int x,int y){
    CHECK(ssa_world_remove(&g->world,e)==1);
    e->body.x=x*65536;e->body.y=y*65536;
    CHECK(ssa_world_insert(&g->world,e)==1);
    e->body.z=e->body.floor*65536;
}
static void rocket(const SsaCoopPreview *base,const uint8_t *rom,size_t rn,unsigned revision,
                   unsigned mode,unsigned lethal,SsaCoopDigest *reference){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    unsigned shooter=mode?1:0;
    if(mode){
        uint8_t id[32],*data=NULL;size_t size=0;SsaCoopPreview game={0};
        CHECK(ssa_coop_preview_launch_revision(base,0,22,2,revision,id,&data,&size)==1);
        CHECK(ssa_coop_preview_load(&game,data,size)==1 && game.balance_revision==revision);
        CHECK(ssa_coop_preview_build_entry(&game,0,mode-1,g,rom,rn)==1);
        ssa_coop_preview_free(&game);free(data);place(g,0,2700,512);
    }else{
        CHECK(ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
        CHECK(ssa_native_game_balance(g,revision,revision?2:1,0)==1);
        ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
    }
    SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];
    CHECK(a->owned && g->definitions.thing[g->custom.actors[0].type].type==0xd5);
    /* Shoot past the crab instead of colliding with its hidden shell. */
    relocate(g,&a->entity,96,lethal?384:210);
    place(g,shooter,1800,512);SsaPlayerSpawn *p=&g->players[shooter];
    p->motion.movement.heading=49152;p->motion.facing=192;
    p->inventory.weapons|=1u<<5;p->inventory.ammo[5]=10;
    if(!mode)CHECK(ssa_native_game_select_weapon(g,6)==1);
    SsaCoopMoveCommand cmd[2]={{0}};cmd[0].controls_enabled=cmd[1].controls_enabled=1;
    unsigned impact=0,emerged=0,death=0;
    for(unsigned tick=0;tick<395;++tick){
        unsigned fire=tick==80;
        if(mode){
            cmd[1].weapon=tick?0:6;cmd[1].fire_held=cmd[1].fire_pressed=fire;
            CHECK(ssa_coop_preview_traverse(g,tick,cmd,2)==1);
        }else{
            CHECK(ssa_pc_input_runtime_button(&g->input_runtime,1,fire)==1);
            CHECK(ssa_native_game_tick(g)==1);
        }
        if(tick==79){
            CHECK(a->activation.state==4 && a->activation.health==60 && a->animation==0x8b);
            if(!mode){a->script.trigger=1;g->level_runtime.script.alive[0]=1;}
        }
        if(tick<=80)continue;
        if(!impact && a->activation.health<60){
            impact=tick;
            printf("revision%u mode%u lethal%u impact%u hp%d state%u animation%x\n",
                   revision,mode,lethal,tick,a->activation.health,a->activation.state,a->animation);
            CHECK((a->activation.health==0)==lethal);
        }
        CHECK(g->combat.milestones[shooter].rocket_crabs==(impact && lethal));
        if(mode)CHECK(!g->combat.milestones[0].rocket_crabs);
        if(!impact || tick==impact)continue;
        if(revision<=SSA_ENEMY_BALANCE_SE1_FAST_PRION_OLD){
            CHECK(a->activation.state==4 && a->animation==0x8b && !a->group_released);
        }else if(lethal){
            CHECK(a->activation.state==6 && a->animation==0x41 && a->group_released);
            CHECK(!(a->entity.body.flags&2) && (mode || !g->level_runtime.script.alive[0]));
            CHECK(g->damage.enemy_kills[8]==1 && g->combat.milestones[shooter].enemy_kills[8]==1);
            if(a->entity.body.flags&0x20)death=1;
        }else{
            CHECK(!a->group_released && a->activation.health>0 && !g->damage.enemy_kills[8]);
            if(tick==impact+1)CHECK(a->activation.state==5 && a->animation==0x8c && !(a->entity.body.flags&1));
            if(tick>=impact+25 && tick<=impact+130){
                CHECK(a->activation.state==1 && a->animation==0x40 && (a->entity.body.flags&3)==2);
                emerged=1;
            }
            if(tick>=impact+175)CHECK(a->activation.state==4 && a->animation==0x8b && !a->activation.timer);
        }
    }
    CHECK(impact && g->weapon_game.shots[5]==1);
    if(revision==SSA_ENEMY_BALANCE_SE1)CHECK(lethal?death:emerged);
    if(mode){
        SsaCoopDigest digest;CHECK(ssa_coop_native_digest(g,&digest)==1);
        if(mode==1)*reference=digest;else CHECK(!memcmp(&digest,reference,sizeof digest));
    }
    ssa_native_game_free(g);free(g);
}
/* Place a blast at the crab's feet to hit specific frames of the brief
 * transitions that the full rocket flight above cannot reach in time. */
static void splash(SsaNativeGame *g,SsaScriptActor *a,uint16_t type,unsigned damage,int player){
    SsaEntity source={0};source.owner=&g->world;source.type=type;source.sector=a->entity.sector;
    source.body.x=a->entity.body.x;source.body.y=a->entity.body.y;
    CHECK(ssa_combat_runtime_explode(&g->combat,&source,&source,player?&g->players[0].entity:NULL,
                                     0x20000,damage,1,&g->combat_ops)==0);
}
static void transitions(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    for(unsigned scenario=0;scenario<8;++scenario){
        CHECK(ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
        CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1,2,0)==1);
        SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];
        relocate(g,&a->entity,768,512);place(g,0,2500,512);
        for(unsigned i=0;i<80 && a->activation.state!=3;++i)CHECK(ssa_native_game_tick(g)==1);
        CHECK(a->activation.state==3 && a->animation==0x8a && a->activation.health==60);
        if(scenario>=2){
            /* Neither an unowned rocket nor a player's cannon should wake it. */
            if(scenario>=6){
                for(unsigned i=0;i<40 && a->activation.state!=4;++i)CHECK(ssa_native_game_tick(g)==1);
                CHECK(a->activation.state==4 && a->animation==0x8b);
            }
            unsigned cannon=scenario&1;
            splash(g,a,cannon?0x67:0x65,scenario>=4?100:10,cannon);
            for(unsigned i=0;i<40;++i)CHECK(ssa_native_game_tick(g)==1);
            CHECK(a->activation.state==4 && !a->activation.timer && a->activation.health==(scenario>=4?0:50));
            CHECK(!g->combat.milestones[0].rocket_crabs);
        }else{
            splash(g,a,0x65,scenario?100:10,1);
            CHECK(ssa_native_game_tick(g)==1);
            if(!scenario){
                CHECK(a->activation.health==50 && a->activation.state==5 && a->animation==0x8c);
                for(unsigned i=0;i<7;++i)CHECK(ssa_native_game_tick(g)==1);
                unsigned frame=a->animation_frame;CHECK(frame>0 && !(a->entity.body.flags&1));
                splash(g,a,0x65,10,1);
                CHECK(ssa_native_game_tick(g)==1);
                CHECK(a->activation.health==40 && a->activation.state==5 && a->animation_frame>=frame);
                CHECK(!(a->entity.body.flags&1));
                splash(g,a,0x65,100,1);
                CHECK(ssa_native_game_tick(g)==1);
            }
            CHECK(!a->activation.health && a->activation.state==6 && a->animation==0x41 && a->group_released);
            for(unsigned i=0;i<400;++i)CHECK(ssa_native_game_tick(g)==1);
            CHECK(!a->owned && g->combat.milestones[0].enemy_kills[8]==1);
            /* Burrowing and emerging both disable targeting, but neither
             * counts as the fully hidden state at lethal impact. */
            CHECK(!g->combat.milestones[0].rocket_crabs);
        }
        ssa_native_game_free(g);
    }
    free(g);
}
int main(int argc,char **argv){
    CHECK(argc==3);size_t rn,n;uint8_t *rom=read_file(argv[1],&rn),*data=read_file(argv[2],&n);
    SsaCoopPreview *base=calloc(1,sizeof *base);CHECK(base && ssa_coop_preview_load(base,data,n)==1);
    for(unsigned lethal=0;lethal<2;++lethal){
        SsaCoopDigest reference;
        for(unsigned mode=0;mode<3;++mode)rocket(base,rom,rn,SSA_ENEMY_BALANCE_SE1,mode,lethal,&reference);
        for(unsigned mode=0;mode<3;++mode)rocket(base,rom,rn,SSA_ENEMY_BALANCE_SE1_FAST_PRION_OLD,mode,lethal,&reference);
        rocket(base,rom,rn,0,0,lethal,NULL);
    }
    transitions(base,rom,rn);
    ssa_coop_preview_free(base);free(base);free(rom);free(data);
    printf("PASS Classic crab rockets: %u checks\n",checks);return 0;
}
