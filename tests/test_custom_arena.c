#include "ssa/native_game.h"
#include "ssa/room_preview.h"
#include "ssa/pc_scene.h"
#ifdef _WIN32
#include "vulkan_renderer.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"custom arena line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=16*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void draw(SsaNativeGame *g,SsaPcRenderer *r){CHECK(ssa_native_game_draw(g)==1);CHECK(ssa_pc_scene_draw(r,g)==1);}
int main(int argc,char **argv){size_t rn,n;uint8_t *rom;SsaPcRenderer renderer={0};SsaNativeGame *g[2];SsaRoomPreview *preview=calloc(1,sizeof(*preview));
    CHECK(argc>=5 && preview);rom=readfile(argv[1],&rn);CHECK(rn==0x800000);g[0]=calloc(1,sizeof(*g[0]));g[1]=calloc(1,sizeof(*g[1]));CHECK(g[0] && g[1]);
    CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(unsigned file=2;file<4;++file){uint8_t *bytes=readfile(argv[file],&n);
        CHECK(ssa_room_preview_load(preview,bytes,n)==-1 && !preview->loaded);
        CHECK(ssa_arena_preview_load(preview,bytes,n)==1 && preview->arena_start_count==16 && preview->arena_player_limit==16);
        for(unsigned count=1;count<=16;count*=4){
            for(unsigned v=0;v<2;++v){int result=ssa_native_game_init_arena_preview(g[v],rom,rn,bytes,n,count,v?count-1:0,3);
                if(result!=1)fprintf(stderr,"init file%u count%u view%u line%u\n",file,count,v,g[v]->error_line);CHECK(result==1);
                CHECK(g[v]->room_preview && g[v]->arena_mode && g[v]->plan.player_count==16 && !g[v]->reload_map);
                for(unsigned i=0;i<count;++i){const SsaPlayerSpawn *p=&g[v]->players[i];const SsaSpawnMarker *s=&preview->arena_starts[i];
                    CHECK(p->entity.body.x==s->x*65536 && p->entity.body.y==s->y*65536 && p->entity.body.z==s->z*65536 && p->motion.movement.heading==(unsigned)s->heading*256);}
                draw(g[v],&renderer);
            }
            for(unsigned t=0;t<420;++t){for(unsigned v=0;v<2;++v){
                if(t==30){g[v]->damage.credit_player=1;g[v]->damage.credited_kills=&g[v]->frags[count-1];
                    CHECK(ssa_combat_runtime_damage(&g[v]->combat,&g[v]->players[0].entity,&g[v]->players[count-1].entity,NULL,1000,&g[v]->combat_ops)==0);
                    g[v]->damage.credit_player=0;g[v]->damage.credited_kills=NULL;CHECK(!g[v]->players[0].inventory.health);}
                if(t==345)CHECK(g[v]->players[0].inventory.health==100 && g[v]->deaths[0]==1);
                for(unsigned i=0;i<count;++i){SsaPcInputSample *s=&g[v]->arena_input[i];memset(s,0,sizeof(*s));s->enabled=1;
                    s->keys=t<20 || t>360?0x40:0;s->yaw_delta=(int)(i+1);}
                CHECK(ssa_native_game_tick(g[v])==1);
                if(t==65 || t==340)draw(g[v],&renderer);
            }CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));}
            CHECK(g[0]->decoration_ticks==420 && g[1]->decoration_ticks==420);
#ifdef _WIN32
            renderer.hardware=ssa_vulkan_backend(vk);draw(g[1],&renderer);renderer.hardware=NULL;
#endif
            for(unsigned v=0;v<2;++v)ssa_native_game_free(g[v]);
        }
        /* Real Colt combat and frag-limit completion on authored geometry. */
        CHECK(ssa_native_game_init_arena_preview(g[0],rom,rn,bytes,n,2,0,1)==1);
        {SsaPlayerSpawn *target=&g[0]->players[1];CHECK(ssa_world_remove(&g[0]->world,&target->entity));
            target->entity.body.x=target->motion.x=g[0]->players[0].entity.body.x;target->entity.body.y=target->motion.y=g[0]->players[0].entity.body.y+128*65536;
            CHECK(ssa_world_insert(&g[0]->world,&target->entity));target->entity.body.z=target->motion.z=target->entity.body.floor*65536;
            g[0]->players[0].motion.movement.heading=0;g[0]->players[0].motion.facing=0;g[0]->players[0].inventory.weapons=3;g[0]->players[0].inventory.ammo[1]=999;g[0]->arena_weapon[0]=2;
            for(unsigned t=0;t<1200 && !g[0]->frags[0];++t){g[0]->arena_input[0].enabled=g[0]->arena_input[1].enabled=1;g[0]->arena_input[0].held=1;g[0]->arena_input[0].pressed=t==0;CHECK(ssa_native_game_tick(g[0])==1);}
            CHECK(g[0]->frags[0]==1 && !target->inventory.health);CHECK(ssa_native_game_tick(g[0])==1 && g[0]->finished);}
        ssa_native_game_free(g[0]);ssa_room_preview_free(preview);free(bytes);
    }
    {uint8_t *bytes=readfile(argv[4],&n);CHECK(ssa_arena_preview_load(preview,bytes,n)==1 && preview->arena_player_limit==1);
        CHECK(ssa_native_game_init_arena_preview(g[0],rom,rn,bytes,n,2,0,20)==-1 && !g[0]->rom);
        CHECK(ssa_native_game_init_arena_preview(g[0],rom,rn,bytes,n,0,0,20)==-1 && !g[0]->rom);
        CHECK(ssa_native_game_init_arena_preview(g[0],rom,rn,bytes,n,17,0,20)==-1 && !g[0]->rom);
        CHECK(ssa_native_game_init_arena_preview(g[0],rom,rn,bytes,n,1,1,20)==-1 && !g[0]->rom);
        CHECK(ssa_native_game_init_arena_preview(g[0],rom,rn,bytes,n,1,0,0)==-1 && !g[0]->rom);
        CHECK(ssa_native_game_init_arena_preview(g[0],rom,rn,bytes,n,1,0,20)==1);ssa_native_game_free(g[0]);ssa_room_preview_free(preview);free(bytes);}
    for(int i=5;i<argc;++i){uint8_t *bytes=readfile(argv[i],&n);
        CHECK(ssa_arena_preview_load(preview,bytes,n)==-1 && !preview->loaded && !preview->map.data);
        CHECK(ssa_native_game_init_arena_preview(g[0],rom,rn,bytes,n,1,0,20)==-1 && !g[0]->rom);free(bytes);}
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(preview);free(g[0]);free(g[1]);free(rom);
    puts("PASS custom arena BSP/convex admission; exact 16 starts; 1/4/16-player viewpoint agreement; death/respawn; Colt PvP/frag limit; scenery and material clocks; Original/Software/Vulkan; malformed and single-player isolation");return 0;
}
