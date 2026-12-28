#define main old_difficulty_main
#include "test_coop_difficulty.c"
#undef main
#undef CHECK
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"werebull line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
typedef struct Strike {SsaEntity *target,*source;unsigned amount;} Strike;
static int strike(void *p,SsaCombatScope *s){Strike *q=p;return ssa_combat_scope_melee(s,q->target,q->source,q->amount);}
static void hit(SsaNativeGame *g,SsaEntity *target,SsaEntity *source,unsigned amount){
    Strike q={target,source,amount};CHECK(ssa_combat_scope_run(&g->combat,&g->combat_ops,strike,&q)==0);
}
static void actor_place(SsaNativeGame *g,SsaScriptActor *a,int x,int y){
    CHECK(ssa_world_remove(&g->world,&a->entity)==1);a->entity.body.x=x*65536;a->entity.body.y=y*65536;
    CHECK(ssa_world_insert(&g->world,&a->entity)==1);a->entity.body.z=a->entity.body.floor*65536;
}
static void victim(SsaNativeGame *g,unsigned slot,unsigned lethal){
    SsaPlayerSpawn *p=&g->players[slot];p->inventory.health=p->entity_health=lethal?1:500;
    p->inventory.stat_c4=p->inventory.stat_c6=0;p->entity.body.flags=0x18;
    p->entity.blast_x=p->entity.blast_y=0;p->motion.movement.impulse=0;
}
static void profile(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    CHECK(ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
    CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1,2,0)==1);
    CHECK(ssa_native_game_tick(g)==1);
    SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];CHECK(a->entity.type==0xce);
    actor_place(g,a,1536,512);a->activation.facing=(uint8_t)(ssa_direction(&g->math,-1,0)>>8);
    SsaEntity *e=&g->players[0].entity;place(g,0,1664,512);victim(g,0,0);
    int32_t z=e->body.z,vz=e->body.velocity_z;
    hit(g,e,&a->entity,20);int32_t x=e->blast_x,y=e->blast_y;
    CHECK(x>26*65536 && x<27*65536 && y==-40*65536);
    CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1_WEREBULL_OLD,2,0)==1);
    victim(g,0,0);hit(g,e,&a->entity,20);
    CHECK(x>=2*e->blast_x && x<=2*e->blast_x+1 && y==2*e->blast_y);
    CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1,2,0)==1);
    CHECK(e->body.z==z && e->body.velocity_z==vz);
    /* Kick is fixed by contact/mass, independent of hit damage, and replaces
     * the previous external velocity instead of adding another impulse. */
    e->body.flags=0x18;e->blast_x=50*65536;e->blast_y=40*65536;hit(g,e,&a->entity,40);
    CHECK(e->blast_x==x && e->blast_y==y);
    e->body.flags=0x18;e->radius*=2;hit(g,e,&a->entity,20);
    CHECK(e->blast_x>=x/2-1 && e->blast_x<=x/2+1 && e->blast_y>=y/2-1 && e->blast_y<=y/2+1);e->radius/=2;
    place(g,0,1664,480);victim(g,0,0);hit(g,e,&a->entity,20);CHECK(e->blast_x>0 && e->blast_y<0);
    place(g,0,1664,544);victim(g,0,0);hit(g,e,&a->entity,20);CHECK(e->blast_x>0 && e->blast_y>0);
    place(g,0,1408,512);victim(g,0,0);hit(g,e,&a->entity,20);CHECK(!e->blast_x && !e->blast_y);
    place(g,0,1664,512);victim(g,0,1);hit(g,e,&a->entity,20);
    CHECK(!g->players[0].inventory.health && e->blast_x==x && e->blast_y==y);
    e->blast_x=e->blast_y=0;hit(g,e,&a->entity,20);CHECK(!e->blast_x && !e->blast_y);
    /* Shared scoped contact also supports Prion-converted werebull/enemy hits.
     * Dead targets and anchored bosses retain their existing restrictions. */
    place(g,0,3000,128);
    SsaScriptActor *t=a+1;actor_place(g,t,1664,512);t->entity.type=0xcd;t->entity.radius=32*65536;t->entity.body.height=120*65536;
    a->entity.body.flags|=0x400;
    for(unsigned revision=SSA_ENEMY_BALANCE_SE1_SHOTGUN_OLD;revision<=SSA_ENEMY_BALANCE_SE1;++revision){
        CHECK(ssa_native_game_balance(g,revision,2,0)==1);actor_place(g,t,1664,512);
        t->activation.health=1;t->entity.body.flags=2;hit(g,&t->entity,&a->entity,20);
        CHECK(!t->activation.health);
        if(revision>=SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD)CHECK(!t->entity.blast_x && !t->entity.blast_y);
        else CHECK(t->entity.blast_x>21*65536 && t->entity.blast_y==-32*65536);
        z=t->entity.body.z;t->entity.body.flags|=0x20;
        CHECK(ssa_world_blast_step(&g->world,&t->entity,1)==0 && t->entity.body.z==z);
        CHECK(revision>=SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD?t->entity.body.x==1664*65536:t->entity.body.x>1664*65536);
    }
    t->entity.type=0xd7;t->entity.body.flags=2;t->activation.health=500;t->entity.blast_x=t->entity.blast_y=0;
    hit(g,&t->entity,&a->entity,20);CHECK(!t->entity.blast_x && !t->entity.blast_y);
    printf("Strengthened horizontal werebull player kick: %.6f, %.6f units/tick\n",x/65536.0,y/65536.0);
    ssa_native_game_free(g);free(g);
}
static void prepare_contact(SsaNativeGame *g,unsigned target,unsigned lethal){
    unsigned slot=g->custom.first_slot;SsaScriptActor *a=&g->spawn.actors[slot];
    CHECK(a->owned && a->entity.type==0xce && a->activation.state==1 && g->enemies.active[slot]);
    actor_place(g,a,1536,512);int gap=(a->entity.radius+g->players[target].entity.radius)/65536;
    for(unsigned i=0;i<g->player_count;++i)place(g,i,1536-gap,512);
    place(g,target,1536+gap+1,512);victim(g,target,lethal);
    a->activation.facing=(uint8_t)(ssa_direction(&g->math,-1,0)>>8);
    SsaEnemyNavigation *nav=&g->enemies.navigation[slot];nav->phase=1;nav->waypoint_x=2036;nav->waypoint_y=512;
}
static void live_solo(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    for(unsigned rev=SSA_ENEMY_BALANCE_SE1_CHAIN_OLD;rev<=SSA_ENEMY_BALANCE_SE1;++rev)
    for(unsigned d=0;d<6;++d)for(unsigned lethal=0;lethal<2;++lethal){
        CHECK(ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
        CHECK(ssa_native_game_balance(g,rev,d,0)==1);g->damage.god_mode=1;
        for(unsigned warm=0;warm<90;++warm)CHECK(ssa_native_game_tick(g)==1);g->damage.god_mode=0;
        prepare_contact(g,0,lethal);SsaPlayerSpawn *p=&g->players[0];int32_t z=p->entity.body.z,x=p->entity.body.x,y=p->entity.body.y;
        CHECK(ssa_native_game_tick(g)==1);
        if(p->inventory.health>=(lethal?1:500))fprintf(stderr,"solo rev%u d%u lethal%u: health%d player%d,%d actor%d,%d phase%u facing%u result%d timer%u flags%x\n",rev,d,lethal,p->inventory.health,p->entity.body.x/65536,p->entity.body.y/65536,g->spawn.actors[g->custom.first_slot].entity.body.x/65536,g->spawn.actors[g->custom.first_slot].entity.body.y/65536,g->enemies.navigation[g->custom.first_slot].phase,g->spawn.actors[g->custom.first_slot].activation.facing,g->enemies.navigation[g->custom.first_slot].move_result,g->spawn.actors[g->custom.first_slot].activation.timer,p->entity.body.flags);
        CHECK(p->inventory.health<(lethal?1:500));
        CHECK((p->entity.blast_x>0 && p->entity.blast_y<0)==(ssa_balance_werebull(rev)));
        if(ssa_balance_werebull(rev)){
            CHECK(!p->motion.movement.impulse && !g->player.contact_impulse);
            g->enemy_speeds[1]=0;for(unsigned i=0;i<4;++i)CHECK(ssa_native_game_tick(g)==1);
            if(!(p->entity.body.x>x && p->entity.body.y<y && p->entity.body.z==z && p->entity.body.velocity_z<=0))fprintf(stderr,"motion: xy%f,%f z%f vz%f before%f,%f,%f hp%d flags%x\n",p->entity.body.x/65536.0,p->entity.body.y/65536.0,p->entity.body.z/65536.0,p->entity.body.velocity_z/65536.0,x/65536.0,y/65536.0,z/65536.0,p->inventory.health,p->entity.body.flags);
            CHECK(p->entity.body.x>x && p->entity.body.y<y && p->entity.body.z==z && p->entity.body.velocity_z<=0);
            if(lethal)CHECK(p->entity.body.flags&0x20);
        }
        ssa_native_game_free(g);
    }free(g);
}
static void live_teams(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    for(unsigned d=0;d<6;++d)for(unsigned ff=0;ff<2;++ff)for(unsigned lethal=0;lethal<2;++lethal){
        uint8_t id[32],*bytes=NULL;size_t n=0;SsaCoopDigest expected;
        CHECK(ssa_coop_preview_launch_revision(base,0,22,d,SSA_ENEMY_BALANCE_SE1,id,&bytes,&n)==1);
        for(unsigned observer=0;observer<2;++observer){SsaCoopSession *s=NULL;
            CHECK(ssa_coop_session_open(&s,bytes,n,0,observer,rom,rn,NULL)==1 && ssa_coop_session_lifecycle_start(s,1,0)==1);
            CHECK(ssa_coop_session_friendly_fire_set(s,2,0,ff)==1);unsigned generation=2+ff;
            SsaCoopMoveCommand cmd[2]={{0}};cmd[0].controls_enabled=cmd[1].controls_enabled=1;
            CHECK(ssa_coop_session_step(s,generation,0,cmd,2)==1);SsaNativeGame *g=ssa_coop_session_game(s);
            prepare_contact(g,1,lethal);SsaPlayerSpawn *p=&g->players[1];int32_t x=p->entity.body.x,y=p->entity.body.y,z=p->entity.body.z;
            int health=g->players[0].inventory.health;
            CHECK(ssa_coop_session_step(s,generation,1,cmd,2)==1);
            CHECK(p->inventory.health<(lethal?1:500) && p->entity.blast_x>0 && p->entity.blast_y<0);
            CHECK(!p->motion.movement.impulse && !g->combat.players[1]->contact_impulse);
            CHECK(g->players[0].inventory.health==health && !g->players[0].entity.blast_x && !g->players[0].entity.blast_y);
            g->enemy_speeds[1]=0;
            for(unsigned tick=2;tick<7;++tick)CHECK(ssa_coop_session_step(s,generation,tick,cmd,2)==1);
            if(!(p->entity.body.x>x && p->entity.body.y<y && p->entity.body.z==z && p->entity.body.velocity_z<=0))fprintf(stderr,"motion: xy%f,%f z%f vz%f before%f,%f,%f hp%d flags%x\n",p->entity.body.x/65536.0,p->entity.body.y/65536.0,p->entity.body.z/65536.0,p->entity.body.velocity_z/65536.0,x/65536.0,y/65536.0,z/65536.0,p->inventory.health,p->entity.body.flags);
            CHECK(p->entity.body.x>x && p->entity.body.y<y && p->entity.body.z==z && p->entity.body.velocity_z<=0);
            if(lethal)CHECK(p->entity.body.flags&0x20);
            SsaCoopDigest digest;CHECK(ssa_coop_session_digest(s,generation,7,&digest)==1);
            if(observer)CHECK(!memcmp(digest.value,expected.value,32));else expected=digest;
            if(lethal){g->damage.god_mode=1;
                for(unsigned tick=7;tick<307;++tick)CHECK(ssa_coop_session_step(s,generation,tick,cmd,2)==1);
                p->entity.blast_x=65536;CHECK(ssa_coop_session_respawn(s,generation,307,1)==1 && !p->entity.blast_x && !p->entity.blast_y);
            }
            CHECK(ssa_coop_session_close(&s)==1);
        }free(bytes);
    }
}
int main(int argc,char **argv){CHECK(argc==3);size_t rn,n;uint8_t *rom=read_file(argv[1],&rn),*bytes=read_file(argv[2],&n);
    SsaCoopPreview *base=calloc(1,sizeof *base);CHECK(base && ssa_coop_preview_load(base,bytes,n)==1);
    profile(base,rom,rn);live_solo(base,rom,rn);live_teams(base,rom,rn);
    ssa_coop_preview_free(base);free(base);free(bytes);free(rom);
    printf("PASS Classic werebull: %u checks; SE1 contact/side direction, inverse size, replacement velocity, horizontal lethal motion, six difficulties, old policy, actual contact victim, both co-op observers/FF and respawn\n",checks);return 0;
}





