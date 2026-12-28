#include "ssa/coop_session.h"
#include "ssa/pc_scene.h"
#ifdef _WIN32
#include "vulkan_renderer.h"
#include <wchar.h>
typedef wchar_t PathChar;
#define main wmain
#define open_input(path) _wfopen(path,L"rb")
#else
typedef char PathChar;
#define open_input(path) fopen(path,"rb")
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop advance line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
static uint32_t state(SsaNativeGame *g){uint32_t h=ssa_native_game_arena_checksum(g);
#define H(v) bytes(&h,&(v),sizeof(v))
    H(g->score);H(g->coop_weapon_controls);H(g->pickup.game.collected);H(g->custom.activated);H(g->custom.ankh_collected);H(g->custom.armed_at);H(g->lava_ticks);H(g->custom.ticks);H(g->custom.events_fired);H(g->custom.event_armed);H(g->custom.mover_wait);H(g->custom.unlocked_movers);H(g->custom.switches_on);
    H(g->coop_teleport_cooldowns);H(g->frame_game);H(g->decoration_ticks);bytes(&h,g->map.data,g->map.size);
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerRuntime *r=i==g->local_player?&g->player:&g->remote_players[i];SsaPlayerSpawn *p=&g->players[i];
        H(p->motion);H(p->vertical);H(p->inventory);H(p->entity.body);H(r->camera);H(r->jump);H(r->pose);H(r->frame.timer);H(r->contact_impulse);}
#undef H
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];bytes(&h,&a->owned,sizeof a->owned);bytes(&h,&a->animation,6);}
    return h;
}
static void place(SsaNativeGame *g,unsigned i,int x,int y,unsigned heading){SsaPlayerSpawn *p=&g->players[i];
    CHECK(ssa_world_remove(&g->world,&p->entity)==1);p->entity.body.x=x*65536;p->entity.body.y=y*65536;
    p->entity.body.velocity_x=p->entity.body.velocity_y=p->entity.body.velocity_z=0;
    CHECK(ssa_world_insert(&g->world,&p->entity)==1);p->entity.body.z=p->entity.body.floor*65536;p->motion.velocity_z=0;
    p->motion.x=p->entity.body.x;p->motion.y=p->entity.body.y;p->motion.z=p->entity.body.z;
    p->motion.movement.heading=(uint16_t)heading;p->motion.facing=(uint8_t)(heading>>8);
}

static SsaPlayerRuntime *runtime(SsaNativeGame *g,unsigned i){return i==g->local_player?&g->player:&g->remote_players[i];}
static SsaPlayerGameplay *gameplay(SsaNativeGame *g,unsigned i){return i==g->local_player?&g->gameplay:&g->remote_gameplay[i];}
static void configure(SsaNativeGame *g,unsigned slot,unsigned lane){
    SsaPlayerSpawn *p=&g->players[slot];SsaWeaponControl *w=&gameplay(g,slot)->weapon;
    p->inventory.health=p->entity_health=(int16_t)(70+lane);p->inventory.stat_c4=(int16_t)(10+lane);p->inventory.stat_c6=(int16_t)(20+lane);
    p->inventory.ammo[2]=(int16_t)(10+lane);p->inventory.ammo[4]=(int16_t)(3+lane);
    if(lane%3==0){CHECK(ssa_inventory_queue_weapon(&p->inventory,4)==1 && ssa_inventory_queue_weapon(&p->inventory,5)==1);}
    else if(lane%3==1)p->inventory.ammo[2]=0;
    else{p->inventory.weapons|=1u<<5;p->inventory.ammo[5]=(int16_t)(7+lane);w->requested=6;w->flags|=0x2100;}
    p->motion.movement.weapon_flags=w->flags;runtime(g,slot)->view.third_person=(uint8_t)(lane%2);g->score=314159;
}
typedef struct Budget {SsaCoopSession **session;SsaNativeGame *old;uint32_t hash;unsigned calls,stop,status;} Budget;
static int proceed(void *v){Budget *b=v;SsaCoopSessionInfo info;SsaCoopMoveCommand cmd[16]={0};++b->calls;
    CHECK(ssa_coop_session_info(*b->session,&info)==1 && info.status==b->status);
    CHECK(!ssa_coop_session_game(*b->session) && !ssa_coop_session_at_exit(*b->session) && state(b->old)==b->hash);
    CHECK(ssa_coop_session_advance(*b->session,info.generation,info.tick,NULL)==-1);
    CHECK(ssa_coop_session_retry(*b->session,info.generation,info.tick,NULL)==-1);
    CHECK(ssa_coop_session_step(*b->session,info.generation,info.tick,cmd,info.players)==-1);
    CHECK(ssa_coop_session_friendly_fire_set(*b->session,info.generation,info.tick,!info.friendly_fire)==-1);
    CHECK(ssa_coop_session_close(b->session)==-1);return b->calls<b->stop;
}
static void unchanged(SsaCoopSession *s,SsaNativeGame *g,const SsaCoopSessionInfo *before,uint32_t hash){SsaCoopSessionInfo after;
    CHECK(ssa_coop_session_game(s)==g && state(g)==hash && ssa_coop_session_info(s,&after)==1 && !memcmp(before,&after,sizeof after));}
static unsigned policy_cases,policy_cancellations;
static void policy(const void *data,size_t n,const uint8_t *rom,size_t rn,unsigned observer,int offset){
    SsaCoopSession *s=NULL;SsaCoopSessionInfo info;SsaCoopMoveCommand cmd[16]={0};
    CHECK(ssa_coop_session_open(&s,data,n,0,observer,rom,rn,NULL)==1);
    SsaNativeGame *g=ssa_coop_session_game(s);CHECK(ssa_coop_session_info(s,&info)==1 && !info.friendly_fire && !g->combat.coop_friendly_fire);
    uint32_t hash=state(g);
    CHECK(ssa_coop_session_friendly_fire_set(s,1,0,0)==1);unchanged(s,g,&info,hash);
    CHECK(ssa_coop_session_friendly_fire_set(s,0,0,1)==-1 && ssa_coop_session_friendly_fire_set(s,1,1,1)==-1 && ssa_coop_session_friendly_fire_set(s,1,0,2)==-1);unchanged(s,g,&info,hash);
    g->combat.updating=1;CHECK(ssa_coop_session_friendly_fire_set(s,1,0,1)==-1);g->combat.updating=0;
    g->combat.explosion.updating=1;CHECK(ssa_coop_session_friendly_fire_set(s,1,0,1)==-1);g->combat.explosion.updating=0;
    g->damage.updating=1;CHECK(ssa_coop_session_friendly_fire_set(s,1,0,1)==-1);g->damage.updating=0;
    g->spawn.updating=1;CHECK(ssa_coop_session_friendly_fire_set(s,1,0,1)==-1);g->spawn.updating=0;
    g->error_line=1;CHECK(ssa_coop_session_friendly_fire_set(s,1,0,1)==-1);g->error_line=0;unchanged(s,g,&info,hash);
    CHECK(ssa_coop_session_friendly_fire_set(s,1,0,1)==1 && state(g)==hash && g->combat.coop_friendly_fire==1);
    CHECK(ssa_coop_session_info(s,&info)==1 && info.generation==2 && !info.tick && info.friendly_fire==1);
    CHECK(ssa_coop_session_step(s,1,0,cmd,info.players)==-1 && ssa_coop_session_friendly_fire_set(s,1,0,0)==-1);unchanged(s,g,&info,hash);
    g->frame_game.flags|=1;hash=state(g);
    CHECK(ssa_coop_session_friendly_fire_set(s,2,0,0)==1 && state(g)==hash && !g->combat.coop_friendly_fire);
    CHECK(ssa_coop_session_step(s,3,0,cmd,info.players)==0 && state(g)==hash);
    CHECK(ssa_coop_session_friendly_fire_set(s,3,0,1)==1 && state(g)==hash && g->combat.coop_friendly_fire==1);g->frame_game.flags&=~1u;
    for(unsigned i=0;i<info.players;++i)cmd[i].controls_enabled=1;
    place(g,1,offset+3500,offset+512,0);CHECK(ssa_coop_session_step(s,4,0,cmd,info.players)==1 && ssa_coop_session_at_exit(s));
    CHECK(ssa_coop_session_info(s,&info)==1);hash=state(g);
    for(unsigned stop=1;stop<=2;++stop){Budget b={&s,g,hash,0,stop,SSA_COOP_SESSION_ACTIVE};SsaLoadControl control={proceed,&b};
        CHECK(ssa_coop_session_advance(s,4,1,&control)==-1);unchanged(s,g,&info,hash);CHECK(g->combat.coop_friendly_fire==1);++policy_cancellations;}
    CHECK(ssa_coop_session_advance(s,4,1,NULL)==1);g=ssa_coop_session_game(s);
    CHECK(ssa_coop_session_info(s,&info)==1 && info.generation==5 && !info.tick && info.friendly_fire==1 && g->combat.coop_friendly_fire==1);
    CHECK(ssa_coop_session_step(s,5,0,cmd,info.players)==1);
    g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;
    CHECK(ssa_coop_session_step(s,5,1,cmd,info.players)==SSA_COOP_TRAVERSE_FATAL);
    CHECK(ssa_coop_session_info(s,&info)==1);hash=state(g);
    CHECK(ssa_coop_session_friendly_fire_set(s,5,2,0)==-1);unchanged(s,g,&info,hash);
    for(unsigned stop=1;stop<=2;++stop){Budget b={&s,g,hash,0,stop,SSA_COOP_SESSION_FATAL};SsaLoadControl control={proceed,&b};
        CHECK(ssa_coop_session_retry(s,5,2,&control)==-1);unchanged(s,g,&info,hash);CHECK(g->combat.coop_friendly_fire==1);++policy_cancellations;}
    CHECK(ssa_coop_session_retry(s,5,2,NULL)==1);g=ssa_coop_session_game(s);
    CHECK(ssa_coop_session_info(s,&info)==1 && info.generation==6 && !info.tick && info.friendly_fire==1 && g->combat.coop_friendly_fire==1);
    place(g,1,offset+1536,offset+512,0);cmd[1].keys=0x40;
    CHECK(ssa_coop_session_step(s,6,0,cmd,info.players)==1 && ssa_coop_session_step(s,6,1,cmd,info.players)==1 && ssa_coop_session_at_exit(s));
    CHECK(ssa_coop_session_advance(s,6,2,NULL)==2 && ssa_coop_session_info(s,&info)==1 && info.friendly_fire==1);hash=state(g);
    CHECK(ssa_coop_session_friendly_fire_set(s,7,2,0)==-1 && ssa_coop_session_friendly_fire_set(s,7,2,1)==-1);unchanged(s,g,&info,hash);
    CHECK(ssa_coop_session_close(&s)==1);++policy_cases;
}
int main(int argc,PathChar **argv){size_t rn,n;unsigned views=0,baselines=0,advances=0,retries=0,completions=0,cancels=0,faults=0;
    CHECK(argc==9);uint8_t *rom=readfile(argv[1],&rn),*borrowed=malloc(rn);CHECK(rn==0x800000 && borrowed);memcpy(borrowed,rom,rn);
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *single=calloc(1,sizeof(*single)),*next=calloc(1,sizeof(*next));
    SsaPcRenderer renderer={0};CHECK(c && single && next && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);int offset=c->starts[0][0].x-128;
        SsaInventory expected[16];unsigned selected[16],flags[16];
        if(file!=8)for(unsigned i=0;i<c->player_count;++i){
            CHECK(ssa_native_game_init_room(single,rom,rn,c->campaign.maps[0],c->campaign.map_sizes[0])==1);
            place(single,0,offset+3500,offset+512,0);CHECK(ssa_native_game_tick(single)==1);configure(single,0,i);
            SsaCampaignPreview oracle=c->campaign;oracle.active=single;
            CHECK(ssa_campaign_preview_advance(&oracle,single,next)==1);
            expected[i]=next->players[0].inventory;selected[i]=next->gameplay.weapon.requested;flags[i]=next->gameplay.weapon.flags;
            CHECK(next->score==314159 && next->player.view.third_person==i%2);
            ssa_native_game_free(single);ssa_native_game_free(next);++baselines;
        }
        for(unsigned observer=0;observer<c->player_count;++observer){
            SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,0,observer,borrowed,rn,NULL)==1);
            SsaNativeGame *g=ssa_coop_session_game(s);SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(s,&info)==1);
            uint32_t before=state(g);CHECK(ssa_coop_session_advance(s,1,0,NULL)==0);unchanged(s,g,&info,before);
            CHECK(ssa_coop_session_advance(s,0,0,NULL)==-1 && ssa_coop_session_advance(s,1,1,NULL)==-1);unchanged(s,g,&info,before);
            place(g,1,offset+3500,offset+512,0);CHECK(ssa_coop_session_step(s,1,0,cmd,c->player_count)==1 && ssa_coop_session_at_exit(s));
            for(unsigned i=0;i<c->player_count;++i)configure(g,i,i);
            CHECK(ssa_coop_session_info(s,&info)==1);before=state(g);
            if(file==8){CHECK(ssa_coop_session_advance(s,1,1,NULL)==-1);unchanged(s,g,&info,before);CHECK(ssa_coop_session_close(&s)==1);continue;}
            g->frame_game.flags|=1;uint32_t paused=state(g);CHECK(ssa_coop_session_advance(s,1,1,NULL)==0 && state(g)==paused);g->frame_game.flags&=~1u;
            unsigned last=c->player_count-1;int16_t ammo=g->players[last].inventory.ammo[4];g->players[last].inventory.ammo[4]=-1;
            uint32_t invalid=state(g);CHECK(ssa_coop_session_advance(s,1,1,NULL)==-1 && state(g)==invalid);g->players[last].inventory.ammo[4]=ammo;
            for(unsigned stop=1;stop<=2;++stop){Budget budget={&s,g,before,0,stop,SSA_COOP_SESSION_ACTIVE};SsaLoadControl control={proceed,&budget};
                CHECK(ssa_coop_session_advance(s,1,1,&control)==-1 && budget.calls==stop);unchanged(s,g,&info,before);++cancels;}
            if(!observer){memset(borrowed,0,rn);CHECK(ssa_coop_session_advance(s,1,1,NULL)==-1);memcpy(borrowed,rom,rn);unchanged(s,g,&info,before);++faults;}
            uintptr_t old=(uintptr_t)g;Budget budget={&s,g,before,0,3,SSA_COOP_SESSION_ACTIVE};SsaLoadControl control={proceed,&budget};
            CHECK(ssa_coop_session_advance(s,1,1,&control)==1 && budget.calls==2);++advances;g=ssa_coop_session_game(s);
            CHECK((uintptr_t)g!=old && ssa_coop_session_info(s,&info)==1 && info.map==1 && info.generation==2 && !info.tick && info.status==SSA_COOP_SESSION_ACTIVE);
            CHECK(!ssa_coop_session_at_exit(s) && g->score==314159 && !g->pickup.game.collected && !g->custom.ankh_collected && !g->coop_teleport_cooldowns[0]);
            for(unsigned i=0;i<c->player_count;++i){
                if(memcmp(&g->players[i].inventory,&expected[i],sizeof expected[i]))fprintf(stderr,"carry%u player%u inventory differs\n",c->campaign.inventory_carry,i);
                CHECK(!memcmp(&g->players[i].inventory,&expected[i],sizeof expected[i]));
                CHECK(gameplay(g,i)->weapon.current==selected[i] && gameplay(g,i)->weapon.requested==selected[i] && gameplay(g,i)->weapon.flags==flags[i]);
                CHECK(g->players[i].entity_health==g->players[i].inventory.health && runtime(g,i)->view.third_person==i%2 && !runtime(g,i)->contact_impulse);
                CHECK(g->players[i].motion.x==c->starts[1][i].x*65536 && g->players[i].motion.y==c->starts[1][i].y*65536);
            }
            uint32_t entry=state(g);CHECK(ssa_coop_session_step(s,1,0,cmd,c->player_count)==-1 && ssa_coop_session_advance(s,1,0,NULL)==-1 && state(g)==entry);
            CHECK(ssa_native_game_tick(g)==-1);SsaNativeCarry carry={0};CHECK(ssa_native_game_carry_capture(&carry,g)==-1);
            CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
            renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
            CHECK(state(g)==entry);
            /* A failed attempt must restore its accepted entry, not its newer
             * score/inventory or the destination's default loadout in carry mode. */
            CHECK(ssa_coop_session_step(s,2,0,cmd,c->player_count)==1);g->score+=77;
            g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;
            CHECK(ssa_coop_session_step(s,2,1,cmd,c->player_count)==SSA_COOP_TRAVERSE_FATAL);
            CHECK(ssa_coop_session_info(s,&info)==1);before=state(g);CHECK(ssa_coop_session_advance(s,2,2,NULL)==-1);unchanged(s,g,&info,before);
            for(unsigned stop=1;stop<=2;++stop){Budget b={&s,g,before,0,stop,SSA_COOP_SESSION_FATAL};SsaLoadControl cancel={proceed,&b};
                CHECK(ssa_coop_session_retry(s,2,2,&cancel)==-1 && b.calls==stop);unchanged(s,g,&info,before);++cancels;}
            CHECK(ssa_coop_session_retry(s,2,2,NULL)==1);++retries;g=ssa_coop_session_game(s);CHECK(state(g)==entry);
            CHECK(ssa_coop_session_info(s,&info)==1 && info.generation==3 && !info.tick && info.map==1);
            CHECK(ssa_coop_session_advance(s,3,0,NULL)==0);
            place(g,1,offset+1536,offset+512,0);cmd[1].keys=0x40;
            CHECK(ssa_coop_session_step(s,3,0,cmd,c->player_count)==1 && !ssa_coop_session_at_exit(s));
            CHECK(ssa_coop_session_step(s,3,1,cmd,c->player_count)==1 && ssa_coop_session_at_exit(s));
            CHECK(ssa_coop_session_info(s,&info)==1);before=state(g);
            Budget b={&s,g,before,0,1,SSA_COOP_SESSION_ACTIVE};SsaLoadControl cancel={proceed,&b};
            CHECK(ssa_coop_session_advance(s,3,2,&cancel)==-1 && b.calls==1);unchanged(s,g,&info,before);++cancels;
            CHECK(ssa_coop_session_advance(s,3,2,NULL)==2);++completions;
            CHECK(ssa_coop_session_game(s)==g && state(g)==before && ssa_coop_session_info(s,&info)==1 && info.generation==4 && info.tick==2 && info.map==1 && info.status==SSA_COOP_SESSION_COMPLETE);
            CHECK(!ssa_coop_session_at_exit(s) && ssa_coop_session_step(s,4,2,cmd,c->player_count)==-1 && ssa_coop_session_retry(s,4,2,NULL)==-1 && ssa_coop_session_advance(s,4,2,NULL)==-1);
            CHECK(state(g)==before && ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1 && state(g)==before);
            CHECK(ssa_coop_session_close(&s)==1);++views;
            policy(data,n,rom,rn,observer,offset);
        }ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(single);free(next);free(c);free(borrowed);free(rom);
    printf("PASS co-op advancement: %u observer/campaign cases, %u single-player inventory baselines, %u atomic advances, %u accepted-entry retries, %u terminal completions, %u cancellations, %u construction failures, 2 unsupported-destination rejections; %u friendly-fire policy lifecycle cases and %u policy cancellations; carry/reset, pending settlement, stale tokens, fatal/paused guards and Original/Software/Vulkan\n",views,baselines,advances,retries,completions,cancels,faults,policy_cases,policy_cancellations);return 0;
}
