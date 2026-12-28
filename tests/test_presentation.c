#include "ssa/native_game.h"
#include "ssa/pc_renderer.h"
#include "ssa/coop_digest.h"
#include "ssa/coop_session.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef _WIN32
#include "vulkan_renderer.h"
#endif
static unsigned checks;
#define CHECK(x) do {++checks;if(!(x)){fprintf(stderr,"presentation line %d: %s\n",__LINE__,#x);exit(1);}} while(0)
static void exercise(SsaNativeGame *g,const SsaPcHardware *hardware)
{
    SsaPcRenderer r={0},reference={0};r.hardware=reference.hardware=hardware;
    CHECK(ssa_pc_renderer_resize(&r,321,217)==1 && ssa_pc_renderer_resize(&reference,321,217)==1);
    CHECK(ssa_native_game_prepare_view(g)==1);
    SsaRenderCamera start=g->pc_camera;int32_t pitch=g->render_pitch;
    unsigned index=0;
    while(index<g->spawn.pool.active_count && (g->sources[index].entity->type<0xcd || g->sources[index].entity->type>0xd8))++index;
    CHECK(index<g->spawn.pool.active_count);
    const SsaEntity *identity=g->sources[index].entity;SsaEntity body=*identity,old=body;
    g->sources[index].entity=&body;
    g->pc_camera.heading=65520;g->render_pitch=256;
    CHECK(ssa_pc_renderer_interpolate(&r,g,0,1)==1);
    ++g->frame_game.counter;g->pc_camera.z+=2*65536;g->pc_camera.heading=16;g->render_pitch=512;
    body.body.x+=8*65536;
    SsaRenderCamera current=g->pc_camera;
    for(unsigned i=0;i<=4;++i){double alpha=i/4.0;
        uint32_t digest=ssa_native_game_arena_checksum(g);SsaEntity saved=body;
        CHECK(ssa_pc_renderer_interpolate(&r,g,alpha,1)==1 && ssa_pc_renderer_draw(&r,g)==1);
        CHECK(ssa_native_game_arena_checksum(g)==digest && !memcmp(&body,&saved,sizeof body));
        CHECK(!memcmp(&current,&g->pc_camera,sizeof current) && g->render_pitch==512);
        CHECK(fabs(r.motion.origin[2]-(start.z/65536.0+2*alpha))<0.001);
        g->pc_camera.z=start.z+(int32_t)(alpha*2*65536);
        g->pc_camera.heading=(uint16_t)(65520+(int)(alpha*32));g->render_pitch=256+(int32_t)(alpha*256);
        body.body.x=old.body.x+(int32_t)(alpha*8*65536);
        CHECK(ssa_pc_renderer_draw(&reference,g)==1);
        CHECK(!memcmp(r.pixels,reference.pixels,321*217*4));
        CHECK(!memcmp(r.depth,reference.depth,321*217*sizeof(float)));
        g->pc_camera=current;g->render_pitch=512;body=saved;
    }
    /* Explicit epoch cut, observer/camera-mode cut, missing ticks, pause,
     * and teleports snap to the current state instead of streaking. */
    for(unsigned cut=0;cut<6;++cut){
        CHECK(ssa_pc_renderer_interpolate(&r,NULL,1,0)==1);
        CHECK(ssa_pc_renderer_interpolate(&r,g,1,10)==1);
        ++g->frame_game.counter;g->pc_camera.z+=65536;
        uint64_t epoch=10;
        if(cut==0)++epoch;
        if(cut==1)g->player.pose.third_person^=1;
        if(cut==2)++g->frame_game.counter;
        if(cut==3)g->frame_game.flags|=1;
        if(cut==4)g->pc_camera.z+=100*65536;
        if(cut==5)g->fov_offset^=1;
        CHECK(ssa_pc_renderer_interpolate(&r,g,0,epoch)==1 && ssa_pc_renderer_draw(&r,g)==1);
        CHECK(fabs(r.motion.origin[2]-g->pc_camera.z/65536.0)<0.001);
        if(cut==1)g->player.pose.third_person^=1;
        if(cut==3)g->frame_game.flags&=~1u;
        if(cut==5)g->fov_offset^=1;
    }
    CHECK(ssa_pc_renderer_interpolate(&r,g,-1,0)==-1 && ssa_pc_renderer_interpolate(&r,g,2,0)==-1);
    g->sources[index].entity=identity;g->pc_camera=start;g->render_pitch=pitch;
    ssa_pc_renderer_free(&r);ssa_pc_renderer_free(&reference);
}
static void coop(const char *path,const uint8_t *rom,const SsaPcHardware *hardware)
{
    FILE *f=fopen(path,"rb");CHECK(f && !fseek(f,0,SEEK_END));long size=ftell(f);CHECK(size>0);rewind(f);
    uint8_t *data=malloc((size_t)size);CHECK(data && fread(data,1,(size_t)size,f)==(size_t)size);fclose(f);
    for(unsigned ff=0;ff<2;++ff){SsaCoopDigest expected[13];
        for(unsigned observer=0;observer<2;++observer){SsaCoopSession *session=NULL;SsaPcRenderer r={0};
            CHECK(ssa_coop_session_open(&session,data,(size_t)size,0,observer,rom,0x800000,NULL)==1);
            CHECK(ssa_coop_session_lifecycle_start(session,1,0)==1 && ssa_coop_session_friendly_fire_set(session,2,0,ff)==1);
            r.hardware=hardware;r.device_present=hardware!=NULL;CHECK(ssa_pc_renderer_resize(&r,321,217)==1);
            for(unsigned tick=0;tick<=12;++tick){SsaCoopSessionInfo info;SsaCoopDigest before,after;
                CHECK(ssa_coop_session_info(session,&info)==1 && info.players==2);
                CHECK(ssa_coop_session_digest(session,info.generation,info.tick,&before)==1);
                if(!observer)expected[tick]=before;else CHECK(!memcmp(&expected[tick],&before,sizeof before));
                SsaNativeGame *world=ssa_coop_session_game(session);CHECK(ssa_native_game_prepare_view(world)==1);
                /* Observer-only visual choices must not enter canonical state. */
                world->godrays_enabled=world->water_reflections=observer;
                for(unsigned sub=0;sub<4;++sub){
                    CHECK(ssa_pc_renderer_interpolate(&r,world,sub/3.0,info.generation)==1 && ssa_pc_renderer_draw(&r,world)==1);
                    CHECK(ssa_coop_session_digest(session,info.generation,info.tick,&after)==1 && !memcmp(&before,&after,sizeof before));
                }
                if(tick<12){SsaCoopMoveCommand commands[2]={0};
                    for(unsigned i=0;i<2;++i){commands[i].controls_enabled=1;commands[i].yaw_delta=64;}
                    CHECK(ssa_coop_session_step(session,info.generation,info.tick,commands,2)==1);}
            }
            ssa_pc_renderer_free(&r);CHECK(ssa_coop_session_close(&session)==1);
        }
    }
    free(data);
}
int main(int argc,char **argv)
{
    CHECK(argc==2 || argc==3);FILE *f=fopen(argv[1],"rb");uint8_t *rom=malloc(0x800000);SsaNativeGame *g=calloc(1,sizeof(*g));
    CHECK(f && rom && g && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    CHECK(ssa_native_game_init(g,rom,0x800000,0)==1 && ssa_native_game_step(g)==1);
    exercise(g,NULL);
    if(argc==3)coop(argv[2],rom,NULL);
#ifdef _WIN32
    SsaVulkanRenderer *v=ssa_vulkan_open();
    if(v){exercise(g,ssa_vulkan_backend(v));
        if(argc==3)coop(argv[2],rom,ssa_vulkan_backend(v));
        CHECK(!ssa_vulkan_validation_errors(v));ssa_vulkan_close(v);}
#endif
    ssa_native_game_free(g);free(g);free(rom);
    printf("{\"result\":\"pass\",\"checks\":%u,\"scope\":\"camera and actor pixel/depth parity, gameplay checksum isolation, discontinuities\"}\n",checks);return 0;
}
