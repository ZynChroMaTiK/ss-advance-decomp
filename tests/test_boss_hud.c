#include "vulkan_renderer.h"
#include "ssa/native_game.h"
#include "ssa/pc_scene.h"
#include "ssa/enemy_balance.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks,cases,resident;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"boss HUD line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint32_t rgb(unsigned c){unsigned r=c&31,g=(c>>5)&31,b=(c>>10)&31;
    return ((r*8+r/4)<<16)|((g*8+g/4)<<8)|(b*8+b/4);}
static void capture(const char *directory,unsigned id,const char *renderer,const uint32_t *pixels){
    char path[1024];CHECK(snprintf(path,sizeof path,"%s/boss-%02u-%s.ppm",directory,id,renderer)>0);
    FILE *f=fopen(path,"wb");CHECK(f);CHECK(fprintf(f,"P6\n240 160\n255\n")>0);
    for(unsigned i=0;i<38400;++i){uint8_t p[3]={(uint8_t)(pixels[i]>>16),(uint8_t)(pixels[i]>>8),(uint8_t)pixels[i]};CHECK(fwrite(p,1,3,f)==3);}
    CHECK(!fclose(f));
}
int main(int argc,char **argv){
    CHECK(argc==4);FILE *f=fopen(argv[1],"rb");uint8_t *rom=malloc(0x800000);SsaNativeGame *g=calloc(1,sizeof *g);
    CHECK(f && rom && g && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    CHECK(ssa_native_game_init(g,rom,0x800000,5)==1);g->damage.god_mode=1;
    /* A real encounter loads the Original HUD's initially hidden sprite frames.
     * Revision 11 holds infected HP constant for exact color-boundary samples. */
    CHECK(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1_PRION_OLD,2,0)==1);
    CHECK(ssa_level_script_queue(&g->level_runtime.script,&g->level_runtime.data,5,10)==1);
    for(unsigned i=0;i<120;++i)CHECK(ssa_native_game_tick(g)==1);
    SsaScriptActor *boss=NULL;
    for(unsigned i=0;i<100;++i)if(g->spawn.actors[i].owned && &g->spawn.actors[i].entity==g->spawn.game.boss)boss=&g->spawn.actors[i];
    CHECK(boss);
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(!!vk==!!atoi(argv[3]));
    SsaPcRenderer cpu={0},gpu={0};CHECK(ssa_pc_renderer_resize(&cpu,240,160)==1);
    if(vk){CHECK(ssa_pc_renderer_resize(&gpu,240,160)==1);gpu.hardware=ssa_vulkan_backend(vk);}
    static uint8_t zero[14400],canvas[38400];static uint16_t black[256],white[256],a[38400],b[38400];
    for(unsigned i=0;i<256;++i)white[i]=32767;
    for(unsigned style=0;style<2;++style)for(unsigned armor=0;armor<2;++armor)
    for(unsigned max=3000;max<=6000;max+=3000)for(int edge=1;edge>=-1;--edge){
        CHECK(ssa_native_game_hud_style(g,style)==1);g->players[0].inventory.stat_c4=(int16_t)(armor?50:0);
        boss->activation.health=(int16_t)(max/4+edge);
        if(max==6000)boss->entity.body.flags|=0x400;else boss->entity.body.flags&=UINT16_C(0xfbff);
        CHECK(ssa_native_game_tick(g)==1);
        CHECK(g->hud.boss_present && g->hud.boss_max_health==max && g->hud.boss_health==max/4+edge);
        CHECK(ssa_hud_boss_low(&g->hud)==(edge<0));
        CHECK(ssa_native_game_draw(g)==1 && ssa_pc_renderer_draw(&cpu,g)==1);
        if(vk){gpu.device_present=1;CHECK(ssa_pc_renderer_draw(&gpu,g)==1);
            CHECK(gpu.device_frame==SSA_PC_FRAME_DEVICE);++resident;CHECK(ssa_pc_renderer_readback(&gpu)==1);}
        unsigned lit=0;
        if(style==SSA_HUD_ORIGINAL){
            /* Original HUD must retain the recovered compositor's colors,
             * including below the Classic warning threshold. */
            CHECK(ssa_display_compose_gameplay(&g->registers,zero,sizeof zero,black,g->sprite_assets.palette,&g->oam,g->cache.tiles,sizeof g->cache.tiles,a,38400,100,g->hud.armor)==1);
            CHECK(ssa_display_compose_gameplay(&g->registers,zero,sizeof zero,white,g->sprite_assets.palette,&g->oam,g->cache.tiles,sizeof g->cache.tiles,b,38400,100,g->hud.armor)==1);
        }else{CHECK(ssa_native_game_classic_hud(g,canvas,sizeof canvas)==1);
            unsigned c=g->sprite_assets.palette[canvas[29*240+101]];
            CHECK(edge<0?(c&31)>((c>>5)&31):((c>>5)&31)>(c&31));}
        for(unsigned i=0;i<38400;++i){unsigned visible=style==SSA_HUD_ORIGINAL?a[i]==b[i]:canvas[i]!=0;
            if(!visible)continue;uint32_t expected=rgb(style==SSA_HUD_ORIGINAL?a[i]:g->sprite_assets.palette[canvas[i]]);
            CHECK((g->rgb888[i]&0xffffff)==expected && (cpu.pixels[i]&0xffffff)==expected);
            if(vk)CHECK((gpu.pixels[i]&0xffffff)==expected);++lit;}
        CHECK(lit>100);capture(argv[2],cases,"gba",g->rgb888);capture(argv[2],cases,"software",cpu.pixels);
        if(vk)capture(argv[2],cases,"vulkan",gpu.pixels);++cases;
    }
    if(vk)CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
    ssa_pc_renderer_free(&cpu);ssa_pc_renderer_free(&gpu);ssa_native_game_free(g);free(g);free(rom);
    printf("PASS boss HUD: %u checks, %u cases, %u resident Vulkan frames; unchanged Original/Classic alert, armor on/off, normal/infected maxima, below/at/above25%%\n",checks,cases,resident);return 0;
}
