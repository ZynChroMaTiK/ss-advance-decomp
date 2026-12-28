#include "vulkan_renderer.h"
#include "ssa/native_game.h"
#include "ssa/pc_scene.h"
#include "ssa/enemy_balance.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"blood spray line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
typedef struct Impact {SsaNativeGame *g;unsigned id;} Impact;
static int particle(void *v,unsigned id,int32_t x,int32_t y,int32_t z){
    Impact *c=v;c->id=id;return ssa_projectile_runtime_particle(&c->g->projectiles,id,x,y,z,&c->g->combat_ops);
}
static unsigned source_index(SsaNativeGame *g,const SsaEntity *e){
    for(unsigned i=0;i<g->spawn.pool.active_count;++i)if(g->sources[i].entity==e)return i;
    CHECK(0);return 0;
}
static void policy(SsaNativeGame *g){
    /* Real hit selection distinguishes chainsaw blood before rendering. */
    Impact c={g,99};SsaWeaponImpactOps ops={particle,&c};
    for(unsigned weapon=1;weapon<=10;++weapon){
        CHECK(ssa_weapon_impact(&g->impact,&g->players[0].entity,0,(uint16_t)weapon,1,
            g->players[0].entity.body.x,g->players[0].entity.body.y,g->players[0].entity.body.z+64*65536,&ops)==0);
        CHECK(c.id==(weapon==1?6u:2u));
    }
    /* Explicit particle slots also cover sparks, explosions and muzzle flashes. */
    for(unsigned id=0;id<16;++id)CHECK(particle(&c,id,g->players[0].entity.body.x,g->players[0].entity.body.y,g->players[0].entity.body.z+64*65536)>=0);
    SsaEntityPool pool=g->spawn.pool;SsaWeaponImpactState impact=g->impact;
    for(unsigned classic=0;classic<2;++classic)for(unsigned difficulty=0;difficulty<(classic?6u:3u);++difficulty)
    for(unsigned enhanced=0;enhanced<2;++enhanced){
        CHECK(ssa_native_game_balance(g,classic?SSA_ENEMY_BALANCE_SE1:0,difficulty,0)==1);
        CHECK(ssa_native_game_alternate_weapons(g,enhanced,0)==1);
        CHECK(ssa_native_game_prepare_view(g)==1);
        CHECK(!memcmp(&pool,&g->spawn.pool,sizeof pool) && !memcmp(&impact,&g->impact,sizeof impact));
        for(unsigned i=0;i<g->spawn.pool.active_count;++i){const SsaActorSource *s=&g->sources[i];
            unsigned expected=classic && s->entity->type==0x96 && s->animation==g->particle_rules.animation[2];
            CHECK(s->double_size==expected);
        }
        /* Co-op's detached snapshots must use the same admitted balance. */
        g->coop_visuals.count=16;
        for(unsigned id=0;id<16;++id){SsaCoopParticle *p=&g->coop_visuals.particles[id];
            memset(p,0,sizeof *p);p->id=id;p->entity.type=0x96;p->entity.sector=g->players[0].entity.sector;
            p->animation.animation=g->particle_rules.animation[id];
        }
        CHECK(ssa_native_game_prepare_view(g)==1);
        for(unsigned id=0;id<16;++id){const SsaActorSource *s=&g->sources[g->spawn.pool.active_count+g->static_prop_count+g->corpse_count+id];
            CHECK(s->render_only && s->double_size==(classic && id==2));
        }
        CHECK(!memcmp(&pool,&g->spawn.pool,sizeof pool));g->coop_visuals.count=0;
    }
}
typedef struct Bounds {unsigned count;int left,top,right,bottom;} Bounds;
static Bounds bounds(const uint32_t *pixels,unsigned w,unsigned h){
    Bounds b={0,(int)w,(int)h,-1,-1};
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)if((pixels[y*w+x]&0xffffff)==0xff00ff){
        ++b.count;if((int)x<b.left)b.left=(int)x;if((int)x>b.right)b.right=(int)x;
        if((int)y<b.top)b.top=(int)y;if((int)y>b.bottom)b.bottom=(int)y;
    }return b;
}
static void geometry(SsaNativeGame *g,SsaVulkanRenderer *vk){
    SsaPcRenderer cpu={0},gpu={0};CHECK(ssa_pc_renderer_resize(&cpu,320,240)==1);
    if(vk){CHECK(ssa_pc_renderer_resize(&gpu,320,240)==1);gpu.hardware=ssa_vulkan_backend(vk);}
    CHECK(ssa_native_game_draw(g)==1);
    int32_t sine,cosine;ssa_sincos(&g->math,g->pc_camera.heading,&sine,&cosine);
    int32_t x=g->pc_camera.x+sine*128,y=g->pc_camera.y+cosine*128,z=g->pc_camera.z;
    SsaEntityPool before=g->spawn.pool;
    CHECK(ssa_projectile_runtime_particle(&g->projectiles,2,x,y,z,&g->combat_ops)>=0);
    unsigned slot=0;while(slot<100 && (before.occupied[slot] || !g->spawn.pool.occupied[slot]))++slot;CHECK(slot<100);
    SsaScriptActor *a=&g->spawn.actors[slot];a->animation_display_frame=0;
    /* A solid diagnostic quad makes dimensions independent of sprite shape,
     * filtering and mip artwork. It never enters a saved asset or game binary. */
    uint8_t texels[16*16];memset(texels,255,sizeof texels);
    SsaActorImage image={0,-8,-8,16,16,texels};
    SsaActorResource original=g->actor_assets.resources[a->animation];
    g->actor_assets.resources[a->animation]=(SsaActorResource){0,0,1,1,2,1,&image};
    g->palette_effect.colors[255]=0x7c1f;g->hud_suppressed=1;
    Bounds pc[2];SsaActorProjection projected[2];
    SsaEntity body=a->entity;SsaEntityPool pool=g->spawn.pool;
    for(unsigned classic=0;classic<2;++classic){
        CHECK(ssa_native_game_balance(g,classic?SSA_ENEMY_BALANCE_SE1:0,classic?2:1,0)==1);
        CHECK(ssa_native_game_draw(g)==1);
        unsigned index=source_index(g,&a->entity);CHECK(g->sources[index].double_size==classic);
        unsigned p=0;while(p<g->actor_scene.queue.projection_count && g->actor_scene.queue.projections[p].animation!=a->animation)++p;
        CHECK(p<g->actor_scene.queue.projection_count);projected[classic]=g->actor_scene.queue.projections[p];
        CHECK(ssa_pc_scene_draw(&cpu,g)==1);pc[classic]=bounds(cpu.pixels,cpu.width,cpu.height);CHECK(pc[classic].count>10);
        if(vk){CHECK(ssa_pc_scene_draw(&gpu,g)==1);CHECK(ssa_pc_renderer_readback(&gpu)==1);
            Bounds b=bounds(gpu.pixels,gpu.width,gpu.height);CHECK(!memcmp(&b,&pc[classic],sizeof b));
            for(unsigned i=0;i<cpu.width*cpu.height;++i)CHECK(((cpu.pixels[i]&0xffffff)==0xff00ff)==((gpu.pixels[i]&0xffffff)==0xff00ff));
        }
        CHECK(!memcmp(&body,&a->entity,sizeof body) && !memcmp(&pool,&g->spawn.pool,sizeof pool));
    }
    CHECK(abs(projected[1].width-2*projected[0].width)<=1 && abs(projected[1].height-2*projected[0].height)<=1);
    CHECK(abs((pc[1].right-pc[1].left+1)-2*(pc[0].right-pc[0].left+1))<=1);
    CHECK(abs((pc[1].bottom-pc[1].top+1)-2*(pc[0].bottom-pc[0].top+1))<=1);
    printf("blood dimensions GBA %dx%d -> %dx%d; PC %dx%d -> %dx%d; Vulkan %s\n",projected[0].width,projected[0].height,projected[1].width,projected[1].height,
        pc[0].right-pc[0].left+1,pc[0].bottom-pc[0].top+1,pc[1].right-pc[1].left+1,pc[1].bottom-pc[1].top+1,vk?"matched":"unavailable");
    g->actor_assets.resources[a->animation]=original;ssa_pc_renderer_free(&cpu);ssa_pc_renderer_free(&gpu);
}
int main(int argc,char **argv){
    CHECK(argc==2);FILE *f=fopen(argv[1],"rb");uint8_t *rom=malloc(0x800000);SsaNativeGame *g=calloc(1,sizeof *g);CHECK(f && rom && g);
    CHECK(fread(rom,1,0x800000,f)==0x800000);fclose(f);
    CHECK(ssa_native_game_init_campaign(g,rom,0x800000,0,1,NULL)==1);policy(g);ssa_native_game_free(g);
    CHECK(ssa_native_game_init_campaign(g,rom,0x800000,0,1,NULL)==1);SsaVulkanRenderer *vk=ssa_vulkan_open();geometry(g,vk);
    if(vk)CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);ssa_native_game_free(g);free(g);free(rom);
    printf("PASS blood spray: %u checks; Classic/Original, all difficulties, both weapon modes, detached co-op and renderer dimensions\n",checks);return 0;
}
