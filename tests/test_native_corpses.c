#include "ssa/native_game.h"
#include "ssa/settings.h"
#include "ssa/pc_scene.h"
#include "ssa/pc_renderer.h"
#include "ssa/coop_session.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include "vulkan_renderer.h"
#endif
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"corpses line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static SsaCoopSession *session;
static unsigned session_tick;
static void tick(SsaNativeGame *g,unsigned n){while(n--){
    if(session){SsaCoopMoveCommand cmd[2]={0};int result=ssa_coop_session_step(session,2,session_tick,cmd,2);
        if(result!=1)fprintf(stderr,"co-op corpse tick%u result%d native_error%d\n",session_tick,result,g->error_line);
        CHECK(result==1);++session_tick;}
    else CHECK(ssa_native_game_tick(g)==1);
    CHECK(g->spawn.pool.active_count+g->spawn.scenery_count==g->world.entity_count);
}}
static void audio_noop(void *context,unsigned id){(void)context;(void)id;}
static void bind_audio(SsaNativeGame *g){
    SsaNativeAudioOps ops={0};ops.play=ops.stop=audio_noop;
    CHECK(ssa_native_game_bind_audio(g,&ops)==1 && g->spawn.before_release);
    CHECK(ssa_native_game_bind_audio(g,NULL)==1 && g->spawn.before_release);
    CHECK(ssa_native_game_bind_audio(g,&ops)==1 && g->spawn.before_release);
}
int main(int argc,char **argv){SsaNativeGame *solo=calloc(1,sizeof(*solo)),*g=solo;uint8_t *rom=malloc(0x800000),*package=NULL;size_t package_size=0;FILE *f;
    SsaSettings prefs=SSA_SETTINGS_DEFAULT;unsigned i,slot,enabled;SsaPcRenderer r={0};uint32_t *pixels=malloc(480*320*4);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();
#endif
    CHECK(argc==2 && g && rom && pixels);f=fopen(argv[1],"rb");CHECK(f && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    CHECK(ssa_pc_renderer_resize(&r,480,320)==1);
    CHECK(ssa_coop_preview_original(rom,0x800000,2,&package,&package_size,NULL)==1);
    for(unsigned coop=0;coop<2;++coop)for(enabled=0;enabled<2;++enabled){SsaScriptActor *a;unsigned blink_seen=0;
        if(coop){
            CHECK(ssa_coop_session_open(&session,package,package_size,10,0,rom,0x800000,NULL)==1);
            CHECK(ssa_coop_session_lifecycle_start(session,1,0)==1);
            g=ssa_coop_session_game(session);session_tick=0;
        }else{g=solo;CHECK(ssa_native_game_init(g,rom,0x800000,10)==1);}
        prefs.keep_corpses=enabled;
        CHECK(ssa_native_game_apply_view_settings(g,&prefs)==1);bind_audio(g);slot=100;
        for(i=0;i<100;++i)if(g->spawn.actors[i].owned){
            if(slot==100 && g->spawn.actors[i].entity.type>=0xcd && g->spawn.actors[i].entity.type<=0xd6)slot=i;
            else CHECK(ssa_script_spawn_release(&g->spawn,i)==0);}
        CHECK(slot<100);a=&g->spawn.actors[slot];if(!coop)a->entity.type=0xcd;g->damage.god_mode=1;
        tick(g,128);CHECK(a->activation.state);
        CHECK(ssa_combat_runtime_damage(&g->combat,&a->entity,&g->players[0].entity,NULL,30000,&g->combat_ops)==0);
        for(i=0;i<800 && a->owned;++i){tick(g,1);CHECK(ssa_native_game_prepare_view(g)==1);
            if(a->owned && (a->entity.body.flags&0x40)){
                unsigned at=g->spawn.pool.positions[slot];CHECK(at<g->spawn.pool.active_count);
                CHECK(!!(g->sources[at].flags&0x40)==!enabled);++blink_seen;}}
        CHECK(blink_seen && !a->owned && !g->spawn.pool.occupied[slot]);CHECK(g->corpse_count==enabled);
        if(enabled){SsaEntity *body=&g->corpses[0].entity;unsigned occupied=g->spawn.pool.active_count,count;
            CHECK(!body->owner && !body->block_next && !body->sector_previous && !(body->body.flags&0xc0));
            tick(g,720);CHECK(g->corpse_count==1);
            unsigned reused;CHECK(ssa_entity_pool_allocate(&g->spawn.pool,&reused)==1);
            CHECK(ssa_entity_pool_release(&g->spawn.pool,reused)==1 && g->spawn.pool.active_count==occupied);
            CHECK(ssa_native_game_prepare_view(g)==1);count=g->spawn.pool.active_count+g->static_prop_count;
            CHECK(g->sources[count].entity==body && g->sources[count].render_only);
            /* Inspect a clear corpse-facing view using the actual shared scene. */
            g->pc_camera.x=body->body.x;g->pc_camera.y=body->body.y-96*65536;g->pc_camera.z=body->body.z+48*65536;
            g->pc_camera.heading=0;g->pc_camera.sector=(int16_t)ssa_map_sector(&g->map,g->pc_camera.x,g->pc_camera.y);
            g->render_pitch=-4096;
            for(unsigned mode=0;mode<2;++mode){
#ifdef _WIN32
                r.hardware=mode?ssa_vulkan_backend(vk):NULL;if(mode && !vk)continue;
#else
                if(mode)continue;
#endif
                CHECK(ssa_pc_scene_draw(&r,g)==1);memcpy(pixels,r.pixels,480*320*4);
                g->corpse_count=0;CHECK(ssa_pc_scene_draw(&r,g)==1);g->corpse_count=1;
                CHECK(memcmp(pixels,r.pixels,480*320*4));
            }
            g->render_view.camera=g->pc_camera;g->render_view.camera.sine=0;g->render_view.camera.cosine=65536;
            CHECK(ssa_world_scene_clear(&g->world_scene,0)==1 && ssa_world_scene_draw(&g->world_scene,&g->render_view.camera,0,0)==1);
            CHECK(ssa_actor_scene_draw_offsets(&g->actor_scene,&g->render_view.camera,0,g->sources,count+1,g->source_z_offsets)==1);
            unsigned found=0;for(i=0;i<g->actor_scene.queue.projection_count;++i)found+=g->actor_scene.queue.projections[i].animation==g->corpses[0].animation;
            CHECK(found);
            prefs.keep_corpses=0;CHECK(ssa_native_game_apply_view_settings(g,&prefs)==1 && !g->corpse_count);
        }
        if(coop)CHECK(ssa_coop_session_close(&session)==1);else ssa_native_game_free(g);
    }
    g=solo;
    CHECK(ssa_native_game_init_arena(g,rom,0x800000,12,2,0,20)==1);prefs.keep_corpses=1;
    CHECK(ssa_native_game_apply_settings(g,&prefs)==1 && g->keep_corpses);bind_audio(g);
    g->players[1].inventory.health=0;tick(g,1);CHECK(g->players[1].motion.movement.flags&0x10);
    tick(g,310);CHECK(g->players[1].inventory.health==100 && !g->corpse_count);
    ssa_native_game_free(g);ssa_pc_renderer_free(&r);
#ifdef _WIN32
    if(vk)CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    free(solo);free(package);free(rom);free(pixels);printf("{\"checks\":%u,\"result\":\"pass\"}\n",checks);return 0;
}
