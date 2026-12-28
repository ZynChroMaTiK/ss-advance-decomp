#include "ssa/native_game.h"
#include "ssa/room_preview.h"
#include "ssa/pc_scene.h"
#ifdef _WIN32
#include "vulkan_renderer.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"arena items line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=16*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void place(SsaNativeGame *g,unsigned index,int x,int y){SsaPlayerSpawn *p=&g->players[index];
    CHECK(ssa_world_remove(&g->world,&p->entity));p->entity.body.x=p->motion.x=x*65536;p->entity.body.y=p->motion.y=y*65536;
    CHECK(ssa_world_insert(&g->world,&p->entity));p->entity.body.z=p->motion.z=p->entity.body.floor*65536;
    p->motion.movement.heading=0;p->motion.facing=0;}
static unsigned items(SsaNativeGame *g){unsigned n=0;for(unsigned i=0;i<100;++i)n+=g->spawn.actors[i].owned && g->spawn.actors[i].entity.type==0xe1;return n;}
static SsaScriptActor *at(SsaNativeGame *g,int x,int y){for(unsigned i=0;i<100;++i){SsaScriptActor *a=&g->spawn.actors[i];
    if(a->owned && a->entity.type==0xe1 && a->entity.body.x==x*65536 && a->entity.body.y==y*65536)return a;}return NULL;}
static void step(SsaNativeGame **g){for(unsigned v=0;v<2;++v){CHECK(ssa_native_game_tick(g[v])==1);}
    CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));}
int main(int argc,char **argv){size_t rn,n;uint8_t *rom;SsaNativeGame *g[2];SsaRoomPreview *p=calloc(1,sizeof(*p));SsaPcRenderer renderer={0};
    CHECK(argc>=10 && p);rom=readfile(argv[1],&rn);CHECK(rn==0x800000);g[0]=calloc(1,sizeof(*g[0]));g[1]=calloc(1,sizeof(*g[1]));CHECK(g[0] && g[1]);
    CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(unsigned file=2;file<10;++file){uint8_t *bytes=readfile(argv[file],&n);unsigned count=file%3==0?1:file%3==1?4:16;SsaMultiplayerContent content={0};
        CHECK(ssa_arena_preview_load(p,bytes,n)==1 && p->arena_pickups && p->arena_pad_count==2 && p->gameplay.count==2);
        CHECK(ssa_arena_preview_content(&content,bytes,n)==1 && content.capabilities==(SSA_MP_MAP|SSA_MP_ARENA_ITEMS));
        CHECK(p->arena_pickup_schedule==12+(file-2)%4);
        for(unsigned v=0;v<2;++v){int r=ssa_native_game_init_arena_preview(g[v],rom,rn,bytes,n,count,v?count-1:0,20);
            if(r!=1)fprintf(stderr,"init line %u\n",g[v]->error_line);CHECK(r==1);
            CHECK(g[v]->pickup_respawn.arena_schedule==p->arena_pickup_schedule && g[v]->plan.teleport_count==2 && items(g[v])==2);
            CHECK(at(g[v],128,192)->entity.body.flags==0 && at(g[v],128,192)->entity.body.z==at(g[v],128,192)->entity.body.floor*65536);
            for(unsigned i=0;i<count;++i)g[v]->arena_input[i].enabled=1;
        }
        /* Movement contact, including canonical slot 15 observed from player 0. */
        for(unsigned item=0;item<2;++item){unsigned index=item?count-1:0;int x=item?896:128,y=item?832:192;
            for(unsigned v=0;v<2;++v){place(g[v],index,x,y-16);g[v]->players[index].inventory.health=50;g[v]->players[index].entity_health=50;g[v]->arena_input[index].keys=0x40;}
            for(unsigned t=0;t<8;++t)step(g);
            for(unsigned v=0;v<2;++v){if(at(g[v],x,y) || g[v]->players[index].inventory.health!=75)
                    fprintf(stderr,"file%u count%u item%u view%u health%d position%d,%d item%p animation%u flags%u\n",file,count,item,v,g[v]->players[index].inventory.health,
                        g[v]->players[index].entity.body.x/65536,g[v]->players[index].entity.body.y/65536,(void*)at(g[v],x,y),at(g[v],x,y)?at(g[v],x,y)->animation:0,at(g[v],x,y)?at(g[v],x,y)->entity.body.flags:0);
                CHECK(!at(g[v],x,y) && g[v]->players[index].inventory.health==75);g[v]->arena_input[index].keys=0;
                place(g[v],index,p->arena_starts[index].x,p->arena_starts[index].y);}
        }
        for(unsigned v=0;v<2;++v)CHECK(items(g[v])==0 && !g[v]->custom.ticks);
        for(unsigned tick=16;tick<925;++tick){
            if(tick==280)for(unsigned v=0;v<2;++v){CHECK(ssa_combat_runtime_damage(&g[v]->combat,&g[v]->players[0].entity,&g[v]->players[count-1].entity,NULL,1000,&g[v]->combat_ops)==0);CHECK(!g[v]->players[0].inventory.health);}
            step(g);
            for(unsigned v=0;v<2;++v){unsigned completed=tick+1;
                if(completed==300)CHECK(items(g[v])==0 && g[v]->pickup_respawn.state.elapsed==300);
                if(completed==301){SsaScriptActor *a=at(g[v],256,256);CHECK(a && !g[v]->players[0].inventory.health && a->animation==g[v]->pickup_data.schedule[p->arena_pickup_schedule-12][1]);
                    CHECK(a->entity.body.z==a->entity.body.floor*65536 && a->script.z==a->entity.body.z);
                    CHECK(a->entity.body.flags&0x80);CHECK(g[v]->pickup_respawn.state.marker==1 && g[v]->pickup_respawn.state.sequence==2);}
                if(completed==370)CHECK(at(g[v],256,256) && !(at(g[v],256,256)->entity.body.flags&0x80));
                if(completed==602)CHECK(items(g[v])==2 && at(g[v],768,768) && g[v]->pickup_respawn.state.marker==0 && g[v]->pickup_respawn.state.sequence==4);
                if(completed==903)CHECK(items(g[v])==2 && g[v]->pickup_respawn.state.marker==1 && g[v]->pickup_respawn.state.sequence==6);
            }
        }
        for(unsigned v=0;v<2;++v){CHECK(ssa_native_game_draw(g[v])==1 && ssa_pc_scene_draw(&renderer,g[v])==1);
#ifdef _WIN32
            renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g[v])==1);renderer.hardware=NULL;
#endif
            ssa_native_game_free(g[v]);}
        ssa_room_preview_free(p);free(bytes);
    }
    for(int file=10;file<argc;++file){uint8_t *bytes=readfile(argv[file],&n);SsaMultiplayerContent c={0},before=c;
        CHECK(ssa_arena_preview_load(p,bytes,n)==-1 && !p->loaded && !p->map.data);
        CHECK(ssa_arena_preview_content(&c,bytes,n)==-1 && !memcmp(&c,&before,sizeof c));
        CHECK(ssa_native_game_init_arena_preview(g[0],rom,rn,bytes,n,1,0,20)==-1 && !g[0]->rom);free(bytes);}
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(p);free(g[0]);free(g[1]);free(rom);
    puts("PASS BSP/convex original arena pickups; 1/4/16-player local-view agreement; movement collection including slot 15; all four ROM schedules; replenishment while player 0 dead; original hide delay and occupied-pad skip; Original/Software/Vulkan; malformed admission");return 0;
}
