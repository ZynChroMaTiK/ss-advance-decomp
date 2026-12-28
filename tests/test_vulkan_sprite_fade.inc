#include "ssa/sprite_fade.h"
static void sprite_fade_gpu(SsaVulkanRenderer *v){
    SsaPcRenderer r={0};r.hardware=ssa_vulkan_backend(v);CHECK(ssa_pc_renderer_resize(&r,32,32)==1);
    uint32_t palette[256]={0};palette[7]=0xff00ff;uint8_t pixel=7;
    const SsaPcHardware *hw=r.hardware;
    for(unsigned fade=0;fade<=255;fade+=17){const SsaPcSample *samples=NULL;
        /* begin retains the caller's prepared background, just like a scene. */
        memset(r.pixels,0,32*32*sizeof *r.pixels);
        CHECK(hw->begin(hw->context,&r,palette,16,0,32)==1);
        for(unsigned half=0;half<2;++half){double left=half?0:-1,right=half?1:0;SsaPcMaterial material={0};
            material.pixels=&pixel;material.width=material.height=1;material.transparent=material.actor=1;material.fade=half?255-fade:fade;
            SsaPcVertex a={left,-1,1,.5,.5},b={right,-1,1,.5,.5},c={right,1,1,.5,.5},d={left,1,1,.5,.5};
            SsaPcVertex one[]={a,b,c},two[]={a,c,d};CHECK(hw->triangle(hw->context,one,&material)==1 && hw->triangle(hw->context,two,&material)==1);}
        CHECK(hw->end(hw->context,&r,&samples)==1 && samples);
        for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x){unsigned visible=ssa_sprite_fade_visible(x<16?fade:255-fade,x,y);
            if((r.pixels[y*32+x]&0xffffff)!=(visible?0xff00ff:0))fprintf(stderr,"fade quad: fade%u x%u y%u pixel%08x code%u expected%08x\n",fade,x,y,r.pixels[y*32+x],(unsigned)samples[y*32+x].code,visible?0xff00ff:0);
            CHECK((r.pixels[y*32+x]&0xffffff)==(visible?0xff00ff:0));}
    }
    ssa_pc_renderer_free(&r);
}
