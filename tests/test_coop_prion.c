#define SSA_COOP_ROCKETS_MAIN ssa_rocket_baseline_unused
#include "test_coop_rockets.c"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop prion line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned prion_cases,prion_steps,prion_shots,conversions,empty_cases;
static unsigned overlay_count(SsaNativeGame *g){unsigned n=0;for(unsigned i=0;i<100;++i)if(g->projectiles.active[i] && g->spawn.actors[i].entity.type==0xe2)++n;return n;}
static void targets(SsaNativeGame *g){
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];
        if(a->owned && a->entity.type>=0xcd && a->entity.type<=0xd8 && a->activation.health>0){
            CHECK(ssa_world_remove(&g->world,&a->entity)==1);a->entity.body.x=g->custom.actors[i].x*65536;a->entity.body.y=g->custom.actors[i].y*65536;
            CHECK(ssa_world_insert(&g->world,&a->entity)==1);
        }
    }
}
static uint32_t prion_state(SsaNativeGame *g){uint32_t h=rocket_state(g);bytes(&h,&g->coop_prion_controls,sizeof g->coop_prion_controls);
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];bytes(&h,&a->parameter34,sizeof a->parameter34);bytes(&h,&a->parameter36,sizeof a->parameter36);}return h;}
static void deny(SsaNativeGame *g,SsaCoopMoveCommand *cmd){uint32_t h=prion_state(g);reject(g,cmd);CHECK(h==prion_state(g));}

static unsigned teammate_checks,live_retries,retry_cancels,cleanup_cases,melee_cases,repeat_cases;
static void team_contacts(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned count,int offset){
    for(unsigned observer=0;observer<count;++observer)for(unsigned friendly=0;friendly<2;++friendly){
        SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,0,observer,rom,rn,NULL)==1);
        CHECK(ssa_coop_session_friendly_fire_set(session,1,0,friendly)==1);
        SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(session,&info)==1);
        SsaNativeGame *g=ssa_coop_session_game(session);SsaCoopMoveCommand cmd[16]={0};unsigned seen=0,done=0;
        for(unsigned i=0;i<count;++i){cmd[i].controls_enabled=1;place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
        place(g,0,offset+1536,offset+256,0);place(g,1,offset+1536,offset+448,0);cmd[0].weapon=7;
        for(unsigned tick=0;tick<180;++tick){cmd[0].fire_held=cmd[0].fire_pressed=tick==40;
            int result=ssa_coop_session_step(session,info.generation,tick,cmd,count);if(result!=1)fprintf(stderr,"team/retry count%u tick%u error%u result%d\n",count,tick,g->error_line,result);CHECK(result==1);cmd[0].weapon=0;
            if(live(g))seen=1;
            if(seen && !live(g)){done=1;break;}
        }
        CHECK(done && g->weapon_game.shots[6]==1 && g->players[0].inventory.ammo[6]==9 && !g->score && !overlay_count(g));
        for(unsigned i=0;i<count;++i)CHECK(g->players[i].inventory.health==123 && !(g->players[i].entity.body.flags&0x400) && !wr(g,i)->hits[6]);
        CHECK(ssa_coop_session_close(&session)==1);++teammate_checks;
    }
}
typedef struct PrionCancel {unsigned calls,stop;} PrionCancel;
static int cancel_prion(void *v){PrionCancel *c=v;return ++c->calls!=c->stop;}
static void retry_conversion(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned count,int offset){
    SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,1,0,rom,rn,NULL)==1);
    SsaNativeGame *g=ssa_coop_session_game(session);SsaCoopMoveCommand cmd[16]={0};unsigned tick=0;
    int original_health=0;
    for(unsigned i=0;i<count;++i){cmd[i].controls_enabled=1;place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
    place(g,0,offset+1536,offset+256,0);cmd[0].weapon=7;
    for(;tick<150 && !overlay_count(g);++tick){targets(g);cmd[0].fire_held=cmd[0].fire_pressed=tick==40;
        if(tick==40)original_health=g->spawn.actors[g->custom.first_slot].activation.health;
        int result=ssa_coop_session_step(session,1,tick,cmd,count);if(result!=1)fprintf(stderr,"team/retry count%u tick%u error%u result%d\n",count,tick,g->error_line,result);CHECK(result==1);cmd[0].weapon=0;}
    CHECK(overlay_count(g)==1 && (g->spawn.actors[g->custom.first_slot].entity.body.flags&0x400));
    CHECK(original_health>0 && original_health<=16383 &&
          g->spawn.actors[g->custom.first_slot].activation.health==original_health*2);
    cmd[0].fire_held=cmd[0].fire_pressed=0;place(g,0,offset+128,offset+128,0);g->custom.architecture=0;
    memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;
    CHECK(ssa_coop_session_step(session,1,tick,cmd,count)==SSA_COOP_TRAVERSE_FATAL && overlay_count(g)==1);
    SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(session,&info)==1);uint32_t h=prion_state(g);
    for(unsigned stop=1;stop<=2;++stop){PrionCancel c={0,stop};SsaLoadControl control={cancel_prion,&c};
        CHECK(ssa_coop_session_retry(session,info.generation,info.tick,&control)==-1 && c.calls==stop && ssa_coop_session_game(session)==g && prion_state(g)==h);++retry_cancels;}
    CHECK(ssa_coop_session_retry(session,info.generation,info.tick,NULL)==1);g=ssa_coop_session_game(session);
    CHECK(!live(g) && !g->coop_prion_controls && !g->enemies.converted_combat && !g->coop_projectile_controls && !g->coop_weapon_attacks && g->players[0].inventory.ammo[6]==10);
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];CHECK(!(a->entity.body.flags&0x400) && !a->parameter34 && !a->parameter36);}
    CHECK(ssa_coop_session_step(session,info.generation,info.tick,cmd,count)==-1 && ssa_coop_session_close(&session)==1);++live_retries;
}
/* Actual conversion first, then controlled native contact and death. No custom
 * attack or converted faction is introduced by these fixture placements. */
static void actor_place(SsaNativeGame *g,SsaScriptActor *a,int x,int y){
    CHECK(ssa_world_remove(&g->world,&a->entity)==1);a->entity.body.x=x*65536;a->entity.body.y=y*65536;
    CHECK(ssa_world_insert(&g->world,&a->entity)==1);
}
static void encounter(SsaNativeGame *g,const SsaCoopPreview *c,const uint8_t *rom,size_t rn,int offset){
    CHECK(ssa_coop_preview_build_entry(c,1,0,g,rom,rn)==1);g->damage.god_mode=1;
    /* This fixture tests saturation and repeated conversion. Balanced Prion
     * doubles living health, so explicitly start above the saturation boundary.
     * retry_conversion separately checks doubling of the untouched ROM health. */
    SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i){cmd[i].controls_enabled=1;place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
    place(g,0,offset+1536,offset+256,0);cmd[0].weapon=7;
    unsigned tick=0;for(;tick<150 && !overlay_count(g);++tick){targets(g);cmd[0].fire_held=cmd[0].fire_pressed=tick==40;
        if(tick==40)g->spawn.actors[g->custom.first_slot].activation.health=20000;
        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);cmd[0].weapon=0;}
    SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot],*b=&g->spawn.actors[g->custom.first_slot+1];
    if(!(overlay_count(g)==1 && a->activation.health==32767 && a->parameter34==30))
        fprintf(stderr,"conversion encounter: tick%u overlays%u health%d period%u flags%x shots%u\n",
                tick,overlay_count(g),a->activation.health,a->parameter34,a->entity.body.flags,g->weapon_game.shots[6]);
    CHECK(overlay_count(g)==1 && a->activation.health==32767 && a->parameter34==30);
    /* A second real Prion collision must not double health or add an overlay. */
    unsigned fired=0;for(unsigned j=0;j<150;++j,++tick){targets(g);cmd[0].fire_held=cmd[0].fire_pressed=j==80;
        int health_before=a->activation.health;
        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);
        CHECK(a->activation.health<=health_before);
        if(g->weapon_game.shots[6]==2)fired=1;
    }
    CHECK(fired && overlay_count(g)==1 && a->activation.health<32767 && a->activation.health>32740 && !wr(g,0)->hits[6] && !g->score);++repeat_cases;
    cmd[0].fire_held=cmd[0].fire_pressed=0;unsigned hit=0;
    for(unsigned j=0;j<80 && !hit;++j,++tick){targets(g);actor_place(g,a,offset+1800,offset+640);actor_place(g,b,offset+1860,offset+640);
        a->activation.facing=64;g->enemies.navigation[g->custom.first_slot].phase=2;g->enemies.navigation[g->custom.first_slot].desired_facing=64;
        int health=b->activation.health;CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);if(b->activation.health<health)hit=1;
    }
    CHECK(hit && !g->score && !wr(g,0)->hits[6]);++melee_cases;
    CHECK(ssa_combat_runtime_damage(&g->combat,&a->entity,&g->players[0].entity,NULL,60000,&g->combat_ops)==0 && a->activation.health<=0);
    unsigned cleared=0;for(unsigned j=0;j<100;++j,++tick){targets(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);if(!overlay_count(g)){cleared=1;break;}}
    CHECK(cleared && g->custom.defeated[0] && a->owned);++cleanup_cases;ssa_native_game_free(g);
}

static unsigned full_pools,simultaneous_cases;
static void park_full(SsaNativeGame *g,int offset){
    for(unsigned slot=0;slot<100;++slot)if(g->projectiles.active[slot] && g->spawn.actors[slot].entity.type==0x65){SsaEntity *e=&g->spawn.actors[slot].entity;
        /* Sized rockets have68-unit diameter; this is a capacity fixture. */
        CHECK(ssa_world_remove(&g->world,e)==1);e->body.x=(offset+128+(int)(slot%10)*128)*65536;e->body.y=(offset+64+(int)(slot/10)*80)*65536;
        e->body.z=256*65536;e->body.velocity_x=e->body.velocity_y=e->body.velocity_z=0;CHECK(ssa_world_insert(&g->world,e)==1);
    }
}
static void capacity(SsaNativeGame *g,const SsaCoopPreview *c,const uint8_t *rom,size_t rn,int offset){
    CHECK(ssa_coop_preview_build_entry(c,1,0,g,rom,rn)==1);g->damage.god_mode=1;
    SsaCoopMoveCommand cmd[16]={0};unsigned tick=0;
    for(;tick<3000 && g->spawn.pool.active_count<100;++tick){targets(g);
        for(unsigned i=0;i<c->player_count;++i){place(g,i,offset+3456+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);
            g->players[i].inventory.ammo[5]=25;cmd[i].controls_enabled=1;cmd[i].weapon=tick?0:6;cmd[i].fire_held=tick>=40;cmd[i].fire_pressed=tick==40;}
        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);park_full(g,offset);
    }
    CHECK(g->spawn.pool.active_count==100);SsaScriptActor *target=&g->spawn.actors[g->custom.first_slot];
    /* Saturation must still occur when the overlay allocation has no free slot. */
    target->activation.health=20000;
    for(unsigned j=0;j<120;++j,++tick){targets(g);place(g,0,offset+1536,offset+256,0);
        for(unsigned i=0;i<c->player_count;++i){cmd[i].fire_held=cmd[i].fire_pressed=0;cmd[i].weapon=0;}
        cmd[0].weapon=j==0?7:0;cmd[0].fire_held=cmd[0].fire_pressed=j==40;
        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);park_full(g,offset);
    }
    CHECK(!g->weapon_game.shots[6] && g->players[0].inventory.ammo[6]==10 && !wr(g,0)->fire_pending_weapon && !(target->entity.body.flags&0x400));
    unsigned slot=0;while(!g->projectiles.active[slot])++slot;CHECK(ssa_projectile_runtime_release(&g->projectiles,slot)==0);
    /* Releasing capacity must not replay the discarded empty-pool click. */
    for(unsigned j=0;j<30;++j,++tick){targets(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);park_full(g,offset);CHECK(!g->weapon_game.shots[6]);}
    unsigned attempted=0,seen=0;for(unsigned j=0;j<150 && !(target->entity.body.flags&0x400);++j,++tick){targets(g);
        unsigned ready=!attempted && !(wr(g,0)->player->weapon.flags&0x1400) && wr(g,0)->object.y==0x5000;
        cmd[0].fire_held=cmd[0].fire_pressed=ready;if(ready)attempted=1;
        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);park_full(g,offset);
        if(g->spawn.pool.active_count==100 && g->weapon_game.shots[6]==1)seen=1;
    }
    CHECK(seen && (target->entity.body.flags&0x400) && target->activation.health==32767 && !overlay_count(g) &&
          g->spawn.pool.active_count==99 && g->weapon_game.shots[6]==1 && g->players[0].inventory.ammo[6]==9 && !g->score);
    cmd[0].fire_held=cmd[0].fire_pressed=0;CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);
    ++full_pools;ssa_native_game_free(g);
}
static void simultaneous(SsaNativeGame *g,const SsaCoopPreview *c,const uint8_t *rom,size_t rn,int offset){
    CHECK(ssa_coop_preview_build_entry(c,1,0,g,rom,rn)==1);g->damage.god_mode=1;
    /* Explicit 60 -> 120 fixture: simultaneous hits convert only once, then
     * the native thirty-tick drain reduces that health. */
    SsaCoopMoveCommand cmd[16]={0};unsigned seen=0;
    for(unsigned tick=0;tick<150;++tick){targets(g);
        if(tick==40)g->spawn.actors[g->custom.first_slot].activation.health=60;
        for(unsigned i=0;i<c->player_count;++i){unsigned heading=i*65536/c->player_count;int32_t sine,cosine;ssa_sincos(&g->math,(uint16_t)heading,&sine,&cosine);
            place(g,i,offset+1536-(int)((int64_t)sine*340/65536),offset+640-(int)((int64_t)cosine*340/65536),heading);
            cmd[i].controls_enabled=1;cmd[i].weapon=tick?0:7;cmd[i].fire_held=cmd[i].fire_pressed=tick==40;}
        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);
        if(live(g)==c->player_count && !overlay_count(g))seen=1;
        CHECK(overlay_count(g)<=1);
    }
    CHECK(seen && overlay_count(g)==1 && live(g)==1 && g->weapon_game.shots[6]==c->player_count && !g->score);
    CHECK(g->spawn.actors[g->custom.first_slot].activation.health<120 && g->spawn.actors[g->custom.first_slot].activation.health>100);
    for(unsigned i=0;i<c->player_count;++i)CHECK(!wr(g,i)->hits[6] && g->players[i].inventory.ammo[6]==9);
    ++simultaneous_cases;ssa_native_game_free(g);
}

static unsigned cannon_contacts;
static void mixed_projectiles(SsaNativeGame *g,const SsaCoopPreview *c,const uint8_t *rom,size_t rn,int offset){
    CHECK(ssa_coop_preview_build_entry(c,0,0,g,rom,rn)==1);
    SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i){cmd[i].controls_enabled=1;place(g,i,offset+128+(int)i*128,offset+128,0);}
    cmd[0].weapon=10;cmd[1].weapon=7;unsigned tick=0;
    for(;tick<100 && live(g)<2;++tick){cmd[0].fire_held=cmd[1].fire_held=tick==40;cmd[0].fire_pressed=cmd[1].fire_pressed=tick==40;
        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);cmd[0].weapon=cmd[1].weapon=0;park_rockets(g,offset);}
    CHECK(live(g)==2);cmd[0].fire_held=cmd[1].fire_held=cmd[0].fire_pressed=cmd[1].fire_pressed=0;
    CHECK(ssa_coop_preview_traverse(g,tick++,cmd,c->player_count)==1);
    unsigned owned[2]={100,100};for(unsigned i=0;i<100;++i)if(g->projectiles.active[i]){unsigned owner=g->projectiles.projectiles[i].owner;CHECK(owner==1 || owner==2);owned[owner-1]=i;}
    CHECK(owned[0]<100 && owned[1]<100);SsaEntity *a=&g->spawn.actors[owned[0]].entity,*b=&g->spawn.actors[owned[1]].entity;
    CHECK(a->type==0x67 && b->type==0x69);
    CHECK(ssa_world_remove(&g->world,a)==1);a->body.x=b->body.x-64*65536;a->body.y=b->body.y;a->body.z=b->body.z;
    a->body.velocity_x=64*65536;a->body.velocity_y=a->body.velocity_z=0;CHECK(ssa_world_insert(&g->world,a)==1);
    uint32_t hits=wr(g,0)->hits[9];CHECK(ssa_coop_preview_traverse(g,tick++,cmd,c->player_count)==1);
    CHECK(g->projectiles.active[owned[0]] && g->projectiles.active[owned[1]] && !g->spawn.actors[owned[1]].activation.health &&
          !g->score && wr(g,0)->hits[9]==hits+1 && !wr(g,1)->hits[6] && !overlay_count(g));
    ++cannon_contacts;ssa_native_game_free(g);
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
                ssa_pc_input_runtime_focus(&s->input_runtime,1);ssa_pc_input_runtime_enable(&s->input_runtime,1);
                s->weapon_ops.event=quiet_weapon;s->projectiles.particle_rules=NULL;s->projectile_ops.particle=quiet_particle;s->projectiles.time_strike_impact_sound=0;
                CHECK(ssa_native_game_select_weapon(s,7)==1);unsigned tested=0,rendered=0;
                for(unsigned tick=0;tick<720;++tick){unsigned phase=tick/180,fire=tick%180==0;
                    if(tick%180==0){place(g,1,offset+1536+(int)phase*480,offset+256,0);place(s,0,offset+1536+(int)phase*480,offset+256,0);}
                    cmd[1].weapon=tick?0:7;cmd[1].fire_pressed=cmd[1].fire_held=fire;CHECK(ssa_pc_input_runtime_button(&s->input_runtime,1,fire)==1);targets(g);targets(s);
                    if(!tick){
                        unsigned old=cmd[c->player_count-1].weapon;cmd[c->player_count-1].weapon=11;deny(g,cmd);cmd[c->player_count-1].weapon=old;
                        g->entities.fast_converted=0;deny(g,cmd);g->entities.fast_converted=1;
                        SsaPlayerGameplay *binding=g->entities.players[c->player_count-1];g->entities.players[c->player_count-1]=NULL;deny(g,cmd);g->entities.players[c->player_count-1]=binding;
                    }
                    if(!tick || tick==40){uint32_t h=prion_state(g);g->frame_game.flags|=1;uint32_t paused=prion_state(g);
                        CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && prion_state(g)==paused);g->frame_game.flags&=~1u;CHECK(prion_state(g)==h);++guards;}
                    if(!tested && overlay_count(g)){tested=1;unsigned slot=0;while(!g->projectiles.active[slot] || g->spawn.actors[slot].entity.type!=0xe2)++slot;
                        SsaProjectile *p=&g->projectiles.projectiles[slot];SsaEntity *source=p->source;
                        p->source=&g->players[0].entity;deny(g,cmd);p->source=source;
                        p->owner=1;deny(g,cmd);p->owner=0;
                        unsigned policy=g->coop_prion_controls;g->coop_prion_controls=0;deny(g,cmd);g->coop_prion_controls=policy;
                        SsaScriptActor *a=NULL;for(unsigned k=0;k<g->custom.count;++k)if(source==&g->spawn.actors[g->custom.first_slot+k].entity)a=&g->spawn.actors[g->custom.first_slot+k];CHECK(a);
                        unsigned period=a->parameter34;a->parameter34=29;deny(g,cmd);a->parameter34=period;
                    }
                    int result=ssa_coop_preview_traverse(g,tick,cmd,c->player_count);if(result!=1){fprintf(stderr,"map%u obs%u tick%u error%u\n",map,observer,tick,g->error_line);
                        for(unsigned k=0;k<100;++k)if(g->projectiles.active[k]){SsaProjectile *p=&g->projectiles.projectiles[k];SsaScriptActor *a=&g->spawn.actors[k];fprintf(stderr,"slot%u type%x effect%x state%u/%u timer%u/%u health%d anim%x/%x period%u flags%x\n",k,a->entity.type,g->projectiles.effects[k].type,p->state,a->activation.state,p->timer,a->activation.timer,a->activation.health,p->animation,a->animation,p->animation_period,a->entity.body.flags);}}
                    CHECK(result==1 && ssa_native_game_tick(s)==1);compare_weapon_path(g,s,7);++prion_steps;
                    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i],*b=&s->spawn.actors[s->custom.first_slot+i];
                        CHECK(a->owned==b->owned && a->activation.health==b->activation.health && a->activation.state==b->activation.state && a->entity.body.flags==b->entity.body.flags && g->custom.defeated[i]==s->custom.defeated[i]);
                        CHECK(a->parameter34==b->parameter34 && a->parameter36==b->parameter36 && a->animation_display_frame==b->animation_display_frame && a->animation_counter==b->animation_counter);
                        if(memcmp(&a->entity.body,&b->entity.body,sizeof(SsaBody)))fprintf(stderr,"body map%u observer%u tick%u actor%u type%x xy%d,%d/%d,%d z%d/%d flags%x/%x\n",map,observer,tick,i,a->entity.type,a->entity.body.x,a->entity.body.y,b->entity.body.x,b->entity.body.y,a->entity.body.z,b->entity.body.z,a->entity.body.flags,b->entity.body.flags);
                        CHECK(!memcmp(&a->entity.body,&b->entity.body,sizeof(SsaBody)));}
                    CHECK(!g->score && !wr(g,1)->hits[6] && !g->weapon_game.request);
                    uint32_t h=prion_state(g);if(observer)CHECK(h==agreed[tick]);else agreed[tick]=h;
                    if((!rendered && live(g)) || tick==719){rendered=1;CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                        renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                        CHECK(prion_state(g)==h);}
                }
                CHECK(g->coop_projectile_controls && g->coop_prion_controls && rendered);prion_shots+=wr(g,1)->shot_serial;
                if(map){CHECK(tested);for(unsigned i=0;i<g->custom.count;++i)CHECK(g->spawn.actors[g->custom.first_slot+i].entity.body.flags&0x400);conversions+=g->custom.count;}else{CHECK(!overlay_count(g));++empty_cases;}
                ssa_native_game_free(g);ssa_native_game_free(s);++prion_cases;
            }
        }
        team_contacts(data,n,rom,rn,c->player_count,offset);retry_conversion(data,n,rom,rn,c->player_count,offset);encounter(g,c,rom,rn,offset);capacity(g,c,rom,rn,offset);simultaneous(g,c,rom,rn,offset);mixed_projectiles(g,c,rom,rn,offset);ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(s);free(g);free(c);free(rom);
    printf("PASS co-op prion: %u observer/map cases, %u single-player baseline steps, %u shots, %u guards, %u conversions, %u empty cases, %u teammate contacts, %u live retries, %u cancellations, %u repeated conversions, %u melee cases, %u cleanups, %u full pools, %u simultaneous cases, %u cannon contacts\n",prion_cases,prion_steps,prion_shots,guards,conversions,empty_cases,teammate_checks,live_retries,retry_cancels,repeat_cases,melee_cases,cleanup_cases,full_pools,simultaneous_cases,cannon_contacts);return 0;
}
