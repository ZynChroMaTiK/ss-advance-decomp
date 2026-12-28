#include "ssa/pc_renderer.h"
#include "ssa/pc_hardware.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks,calls;
static int outcome;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"frame line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static int readback(void *context,SsaPcRenderer *r)
{
    CHECK(context==&calls);++calls;
    if(outcome==1){r->pixels[0]=0x123456;r->device_frame=SSA_PC_FRAME_READBACK;}
    return outcome<0?-1:1;
}
int main(void)
{
    SsaPcRenderer r={0};SsaPcFrame f={0},saved={0};
    SsaPcHardware hardware={0};hardware.readback=readback;
    CHECK(ssa_pc_renderer_frame(NULL,&f)==-1);
    CHECK(ssa_pc_renderer_frame(&r,NULL)==-1);
    CHECK(ssa_pc_renderer_frame(&r,&f)==-1);
    CHECK(ssa_pc_renderer_resize(&r,321,217)==1);
    CHECK(ssa_pc_renderer_frame(&r,&f)==1);
    CHECK(f.owner==&r && f.width==321 && f.height==217 && f.pixels==r.pixels && f.state==SSA_PC_FRAME_CPU && !f.device_faded);
    saved=f;r.updating=1;CHECK(ssa_pc_renderer_frame(&r,&f)==-1 && !memcmp(&f,&saved,sizeof f));r.updating=0;
    r.device_frame=SSA_PC_FRAME_COMPOSING;
    CHECK(ssa_pc_renderer_frame(&r,&f)==-1 && !memcmp(&f,&saved,sizeof f));
    CHECK(ssa_pc_renderer_readback(&r)==-1);
    r.device_frame=(SsaPcFrameState)99;CHECK(ssa_pc_renderer_frame(&r,&f)==-1 && !memcmp(&f,&saved,sizeof f));
    r.device_frame=SSA_PC_FRAME_DEVICE;r.frame_fade_applied=1;r.device_fade_scale=0;
    CHECK(ssa_pc_renderer_frame(&r,&f)==1 && !f.pixels && f.device_faded && f.owner==&r);
    CHECK(ssa_pc_renderer_readback(&r)==-1);
    r.hardware=&hardware;hardware.context=&calls;outcome=-1;
    CHECK(ssa_pc_renderer_readback(&r)==-1 && calls==1);
    CHECK(ssa_pc_renderer_frame(&r,&f)==1 && !f.pixels);
    outcome=0;CHECK(ssa_pc_renderer_readback(&r)==1 && calls==2);
    CHECK(ssa_pc_renderer_frame(&r,&f)==1 && !f.pixels); /* A lying backend cannot expose stale storage. */
    outcome=1;CHECK(ssa_pc_renderer_readback(&r)==1 && calls==3);
    CHECK(ssa_pc_renderer_frame(&r,&f)==1 && f.pixels==r.pixels && f.pixels[0]==0x123456 && f.device_faded && f.state==SSA_PC_FRAME_READBACK);
    r.device_fade_scale=128;CHECK(ssa_pc_renderer_readback(&r)==1 && calls==3);
    CHECK(ssa_pc_renderer_frame(&r,&f)==1 && f.device_faded);
    CHECK(ssa_pc_renderer_resize(&r,640,359)==1);
    CHECK(ssa_pc_renderer_frame(&r,&f)==1 && f.width==640 && f.height==359 && f.state==SSA_PC_FRAME_CPU && !f.device_faded);
    ssa_pc_renderer_free(&r);saved=f;
    CHECK(ssa_pc_renderer_frame(&r,&f)==-1 && !memcmp(&f,&saved,sizeof f));
    printf("{\"result\":\"pass\",\"checks\":%u}\n",checks);return 0;
}
