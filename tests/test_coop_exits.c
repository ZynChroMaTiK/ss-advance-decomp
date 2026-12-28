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
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop exits line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
static uint32_t state(SsaNativeGame *g){uint32_t h=ssa_native_game_arena_checksum(g);
#define H(v) bytes(&h,&(v),sizeof(v))
    H(g->pickup.game.collected);H(g->custom.activated);H(g->custom.ankh_collected);H(g->custom.armed_at);H(g->lava_ticks);H(g->custom.ticks);H(g->custom.events_fired);H(g->custom.event_armed);H(g->custom.mover_wait);H(g->custom.unlocked_movers);H(g->custom.switches_on);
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
static void denied(SsaNativeGame *g,SsaCoopMoveCommand *cmd,unsigned tick){uint32_t hash=state(g);
    CHECK(ssa_coop_preview_traverse(g,tick,cmd,g->player_count)==-1 && !g->error_line && state(g)==hash);}

static int ready(SsaCoopSession *s){SsaNativeGame *g=ssa_coop_session_game(s);uint32_t before=state(g);
    int result=ssa_coop_session_at_exit(s);CHECK(state(g)==before);return result;}
static int cancelled(void *v){SsaCoopSession *s=v;CHECK(!ssa_coop_session_at_exit(s));return 0;}
int main(int argc,PathChar **argv){size_t rn,n;unsigned views=0,steps=0,slots=0,contentions=0;
    CHECK(argc==5);uint8_t *rom=readfile(argv[1],&rn);CHECK(rn==0x800000);
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *single=calloc(1,sizeof(*single));
    SsaPcRenderer renderer={0};CHECK(c && single && ssa_pc_renderer_resize(&renderer,320,240)==1);
    CHECK(!ssa_coop_session_at_exit(NULL));
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);int offset=c->starts[0][0].x-128;
        uint32_t expected[40];
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<c->player_count;++observer){
            SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,map,observer,rom,rn,NULL)==1);
            SsaNativeGame *g=ssa_coop_session_game(s);SsaCoopMoveCommand cmd[16]={0};
            for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            CHECK(ssa_native_game_init_room(single,rom,rn,c->campaign.maps[map],c->campaign.map_sizes[map])==1);
            /* Borrowed oracle metadata only; never free this shallow view. */
            SsaCampaignPreview oracle=c->campaign;oracle.active=single;oracle.index=map;
            ssa_pc_input_runtime_focus(&single->input_runtime,1);ssa_pc_input_runtime_enable(&single->input_runtime,1);
            CHECK(g->custom.count==1 && g->custom.actors[0].type==48 && g->custom.exit_ankh==map);
            SsaInventory initial=g->players[0].inventory;unsigned slot=g->custom.first_slot;
            CHECK(!ready(s));
#define DENY(v,n) do{unsigned saved=(v);(v)=(n);denied(g,cmd,0);CHECK(!ready(s));(v)=saved;}while(0)
            DENY(g->custom.exit_ankh,2);DENY(g->custom.ankh_collected,1);DENY(g->custom.ankh_collected,2);
            DENY(g->custom.actors[0].type,49);DENY(g->spawn.actors[slot].script.trigger,256);
#undef DENY
            for(unsigned tick=0;tick<40;++tick){
                if(tick==0 || tick==15){place(g,1,offset+3500,offset+512,0);place(single,0,offset+3500,offset+512,0);}
                if(tick==1 || tick==4 || tick==10 || tick==16){place(g,1,offset+128,offset+896,0);place(single,0,offset+128,offset+896,0);}
                if(map && tick==2){place(g,1,offset+48,offset+256,49152);place(single,0,offset+48,offset+256,49152);cmd[1].keys=0x10000;CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'E',1,0)==1);}
                if(map && tick==3){cmd[1].keys=0;CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'E',0,0)==1);place(g,1,offset+2304,offset+512,0);place(single,0,offset+2304,offset+512,0);}
                if(tick==8){place(g,1,offset+1536,offset+512,0);place(single,0,offset+1536,offset+512,0);cmd[1].keys=0x40;CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'W',1,0)==1);}
                if(tick==10){cmd[1].keys=0;CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'W',0,0)==1);}
                if(tick==4 || tick==9 || tick==15){
                    if(tick==9)CHECK(!g->spawn.actors[slot].owned && !g->custom.ankh_collected);
                    cmd[c->player_count-1].keys|=1;denied(g,cmd,tick);cmd[c->player_count-1].keys&=~1u;
                    g->frame_game.flags|=1;uint32_t paused=state(g);CHECK(!ready(s));
                    CHECK(ssa_coop_session_step(s,1,tick,cmd,c->player_count)==0 && state(g)==paused);g->frame_game.flags&=~1u;
                }
                CHECK(ssa_coop_session_step(s,1,tick,cmd,c->player_count)==1 && ssa_native_game_tick(single)==1);++steps;
                CHECK(ready(s)==ssa_campaign_preview_at_exit(&oracle,single));
                CHECK(g->custom.ankh_collected==single->custom.ankh_collected && g->pickup.game.collected==single->pickup.game.collected);
                CHECK(g->spawn.actors[slot].owned==single->spawn.actors[single->custom.first_slot].owned);
                CHECK(!memcmp(g->custom.activated,single->custom.activated,sizeof g->custom.activated));
                CHECK(!memcmp(g->custom.armed_at,single->custom.armed_at,sizeof g->custom.armed_at));
                CHECK(!g->sound_serial && !g->score && !g->finished);
                for(unsigned i=0;i<c->player_count;++i)CHECK(!memcmp(&g->players[i].inventory,&initial,sizeof initial));
                if(tick==0)CHECK(ready(s)==!map);
                if(tick==8)CHECK(g->pickup.game.collected==1 && !g->custom.ankh_collected && !ready(s));
                if(tick==9)CHECK(g->custom.ankh_collected==1 && ready(s)==(int)map);
                if(tick==16)CHECK(ready(s)==(int)map);
                uint32_t hash=state(g);if(observer)CHECK(hash==expected[tick]);else expected[tick]=hash;
                if(tick==7 || tick==39){CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(state(g)==hash);}
            }
            CHECK(g->pickup.game.collected==1 && g->custom.ankh_collected==1);
            SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(s,&info)==1 && info.map==map && info.generation==1 && info.status==SSA_COOP_SESSION_ACTIVE);
            SsaCampaignPreview blocked=c->campaign;blocked.active=g;blocked.index=map;
            CHECK(!ssa_campaign_preview_at_exit(&blocked,g) && !ssa_campaign_preview_advance(&blocked,g,NULL));
            unsigned tick=40;
            /* Every canonical player, independently of the observer, can
             * occupy the original sector exit. It remains an occupancy query. */
            if(!map)for(unsigned i=0;i<c->player_count;++i){
                CHECK(!ready(s));place(g,i,offset+3500,offset+512,0);
                CHECK(ssa_coop_session_step(s,1,tick++,cmd,c->player_count)==1 && ready(s));++slots;
                place(g,i,c->starts[map][i].x,c->starts[map][i].y,0);
            }
            /* Fatal beats completion, even after a collected Ankh or while a
             * surviving teammate stands at the sector exit. Retry is fresh. */
            place(g,1,offset+3500,offset+512,0);CHECK(ready(s));
            g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;
            CHECK(ssa_coop_session_step(s,1,tick++,cmd,c->player_count)==SSA_COOP_TRAVERSE_FATAL && !ready(s));
            CHECK(ssa_coop_session_step(s,1,tick,cmd,c->player_count)==-1 && !ready(s));
            SsaLoadControl control={cancelled,s};uint32_t before=state(g);
            CHECK(ssa_coop_session_retry(s,1,tick,&control)==-1 && state(g)==before && !ready(s));
            CHECK(ssa_coop_session_retry(s,1,tick,NULL)==1);g=ssa_coop_session_game(s);
            CHECK(!ready(s) && !g->custom.ankh_collected && !g->pickup.game.collected && g->spawn.actors[g->custom.first_slot].owned);
            CHECK(ssa_coop_session_info(s,&info)==1 && info.map==map && info.generation==2 && !info.tick);
            CHECK(ssa_coop_session_close(&s)==1);ssa_native_game_free(single);++views;
        }
        for(unsigned observer=0;observer<c->player_count;++observer){
            SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,0,observer,rom,rn,NULL)==1);
            SsaNativeGame *g=ssa_coop_session_game(s);SsaCoopMoveCommand cmd[16]={0};
            for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            place(g,0,offset+1526,offset+512,0);place(g,c->player_count-1,offset+1546,offset+512,0);
            cmd[0].keys=cmd[c->player_count-1].keys=0x40;
            CHECK(ssa_coop_session_step(s,1,0,cmd,c->player_count)==1);
            CHECK(g->pickup.game.collected==1 && g->pickup.player==0 && !g->custom.ankh_collected && !ready(s));
            CHECK(ssa_coop_session_step(s,1,1,cmd,c->player_count)==1 && g->custom.ankh_collected==1 && g->pickup.game.collected==1 && !ready(s));
            CHECK(ssa_coop_session_close(&s)==1);++contentions;
        }
        ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(single);free(c);free(rom);
    printf("PASS co-op original exits: %u observer/map cases, %u single-player baseline steps, %u canonical exit-slot cases, %u shared Ankh contention cases, 44 fatal/retry and cancellation cases, pause/rejection, original progression isolation and Original/Software/Vulkan\n",views,steps,slots,contentions);return 0;
}
