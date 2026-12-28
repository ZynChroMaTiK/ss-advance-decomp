#ifndef SSA_UI_OVERLAY_H
#define SSA_UI_OVERLAY_H
#include <stdint.h>
#include <stddef.h>
/* Synchronous 240x160 overlay. Bit24 marks opaque RGB, including black.
 * tint1 applies the NETRICSA dossier green to the whole frame. An optional
 * native-coordinate panel uses that same tint locally when global tint is off.
 * Zero-init; no game or renderer ownership. */
typedef struct SsaUiPanel { unsigned x,y,width,height; } SsaUiPanel;
typedef struct SsaUiOverlay { uint32_t pixels[38400]; unsigned tint; SsaUiPanel panel; } SsaUiOverlay;
typedef struct SsaUiTintRect { unsigned left,top,right,bottom,style; } SsaUiTintRect;
static inline uint32_t ssa_ui_green(uint32_t c,unsigned dossier){
    unsigned l=(77*((c>>16)&255)+150*((c>>8)&255)+29*(c&255)+(dossier?128:0))>>8;
    return ((l*18/100)<<16)|((l*(dossier?48:40)/100)<<8)|(l*(dossier?25:22)/100);
}
static inline void ssa_ui_overlay_bounds(unsigned width,unsigned height,unsigned *w,unsigned *h,unsigned *left,unsigned *top){
    if((uint64_t)width*160<=(uint64_t)height*240){*w=width;*h=(unsigned)((uint64_t)width*160/240);}
    else {*h=height;*w=(unsigned)((uint64_t)height*240/160);}
    if(!*w)*w=1;if(!*h)*h=1;*left=(width-*w)/2;*top=(height-*h)/2;
}
/* Shared CPU/GPU tint placement. A full-screen tint subsumes a local panel,
 * so a scoreboard plus notification needs one rectangle and never tints twice.
 * Invalid/empty panels are ignored. */
static inline unsigned ssa_ui_overlay_tints(const SsaUiOverlay *o,unsigned width,unsigned height,SsaUiTintRect boxes[5]){
    const SsaUiPanel *p=&o->panel;unsigned n=0,w,h,left,top,x1=0,y1=0,x2=0,y2=0;
    if(!width || !height)return 0;
    if(o->tint){boxes[0]=(SsaUiTintRect){0,0,width,height,1};return 1;}
    if(p->width && p->height && p->x<240 && p->y<160 && p->width<=240-p->x && p->height<=160-p->y){
        ssa_ui_overlay_bounds(width,height,&w,&h,&left,&top);
        x1=left+(unsigned)(((uint64_t)p->x*w+239)/240);x2=left+(unsigned)(((uint64_t)(p->x+p->width)*w+239)/240);
        y1=top+(unsigned)(((uint64_t)p->y*h+159)/160);y2=top+(unsigned)(((uint64_t)(p->y+p->height)*h+159)/160);
    }
    if(x1>=x2 || y1>=y2)return 0;
    boxes[n++]=(SsaUiTintRect){x1,y1,x2,y2,1};return n;
}
static inline void ssa_ui_overlay_draw(const SsaUiOverlay *o,uint32_t *pixels,unsigned width,unsigned height){
    unsigned w,h,left,top;if(!width || !height)return;
    SsaUiTintRect boxes[5];unsigned count=ssa_ui_overlay_tints(o,width,height,boxes);
    for(unsigned i=0;i<count;++i){const SsaUiTintRect *b=&boxes[i];
        for(unsigned y=b->top;y<b->bottom;++y)for(unsigned x=b->left;x<b->right;++x){size_t at=(size_t)y*width+x;
            pixels[at]=ssa_ui_green(pixels[at],b->style);}}
    ssa_ui_overlay_bounds(width,height,&w,&h,&left,&top);
    for(unsigned y=0;y<160;++y)for(unsigned x=0;x<240;){
        uint32_t c=o->pixels[y*240+x];unsigned end=x+1;
        while(end<240 && o->pixels[y*240+end]==c)++end;
        if(c&0x1000000){unsigned x1=left+(unsigned)(((uint64_t)x*w+239)/240),x2=left+(unsigned)(((uint64_t)end*w+239)/240);
            unsigned y1=top+(unsigned)(((uint64_t)y*h+159)/160),y2=top+(unsigned)(((uint64_t)(y+1)*h+159)/160);
            for(unsigned yy=y1;yy<y2;++yy)for(unsigned xx=x1;xx<x2;++xx)pixels[(size_t)yy*width+xx]=c&0xffffff;}
        x=end;
    }
}
#endif
