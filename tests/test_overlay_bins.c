#include <stdint.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "../src/pc_overlay_bins.inc"
#include "../include/ssa/ui_overlay.h"
static unsigned checks,random_state=12345;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"bins line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned next_random(void){random_state=random_state*1664525u+1013904223u;return random_state;}
static void overlay_pixels(void){
    SsaUiOverlay o={0};
    for(unsigned i=0;i<38400;++i)o.pixels[i]=(i%7)?(0x1000000|(next_random()&0xffffff)):0;
    for(unsigned sample=0;sample<150;++sample){
        unsigned width=sample==0?1920:sample==1?1:1+next_random()%401;
        unsigned height=sample==0?1080:sample==1?1:1+next_random()%601;
        size_t n=(size_t)width*height;uint32_t *a=malloc((n+2)*4),*b=malloc(n*4);CHECK(a && b);
        a[0]=a[n+1]=0xabcdef12;o.tint=sample<100?sample%2:SSA_UI_DIM;
        const SsaUiPanel panels[]={{0,0,0,0},{8,0,224,32},{37,41,59,77},{240,0,1,32},{0,0,UINT_MAX,160}};
        o.panel=panels[sample%5];
        if(o.tint){SsaUiTintRect boxes[5];CHECK(ssa_ui_overlay_tints(&o,width,height,boxes)==1);
            CHECK(boxes[0].left==0 && boxes[0].top==0 && boxes[0].right==width && boxes[0].bottom==height && boxes[0].style==o.tint);}
        for(size_t i=0;i<n;++i)a[i+1]=b[i]=next_random()&0xffffff;
        ssa_ui_overlay_draw(&o,a+1,width,height);
        unsigned w,h,left,top;
        if((uint64_t)width*160<=(uint64_t)height*240){w=width;h=width*160/240;}else{h=height;w=height*240/160;}
        if(!w)w=1;if(!h)h=1;left=(width-w)/2;top=(height-h)/2;
        for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){size_t at=(size_t)y*width+x;unsigned c=b[at];
            unsigned in=x>=left && x<left+w && y>=top && y<top+h;
            unsigned px=in?(x-left)*240/w:0,py=in?(y-top)*160/h:0;
            unsigned panel=in && (sample%5==1 || sample%5==2) && px>=o.panel.x && px<o.panel.x+o.panel.width && py>=o.panel.y && py<o.panel.y+o.panel.height;
            if(o.tint==SSA_UI_DIM)c=(((c>>16)&255)/2<<16)|(((c>>8)&255)/2<<8)|(c&255)/2;
            else if(panel || o.tint){unsigned l=(77*((c>>16)&255)+150*((c>>8)&255)+29*(c&255)+128)>>8;c=((l*18/100)<<16)|((l*48/100)<<8)|(l*25/100);}
            if(x>=left && x<left+w && y>=top && y<top+h){unsigned p=(y-top)*160/h*240+(x-left)*240/w;
                if(o.pixels[p]&0x1000000)c=o.pixels[p]&0xffffff;}
            CHECK(a[at+1]==c);
        }
        CHECK(a[0]==0xabcdef12 && a[n+1]==0xabcdef12);free(a);free(b);
    }
}
int main(void)
{
    overlay_pixels();
    OverlayBins bins={0};OverlayRect rects[100];
    for(unsigned test=0;test<200;++test){unsigned w=1+next_random()%129,h=1+next_random()%97,n=next_random()%101;
        for(unsigned i=0;i<n;++i){unsigned x=next_random()%w,y=next_random()%h;
            rects[i]=(OverlayRect){x,y,x+1+next_random()%(w-x),y+1+next_random()%(h-y),next_random(),next_random()%259,0,0};}
        CHECK(overlay_bins(&bins,rects,n,w,h,1000000));
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
            size_t at=bins.bin_offset+2*((size_t)(y/32)*bins.tiles_x+x/32);CHECK(at+1<bins.count);
            unsigned start=bins.words[at],count=bins.words[at+1],prior=0,found=0,expected=0;
            CHECK((size_t)bins.list_offset+start+count<=bins.count);
            for(unsigned j=0;j<count;++j){unsigned i=bins.words[bins.list_offset+start+j];CHECK(i<n && (!j || i>prior));prior=i;
                const OverlayRect *q=rects+i;found+=x>=q->left && x<q->right && y>=q->top && y<q->bottom;}
            for(unsigned i=0;i<n;++i){const OverlayRect *q=rects+i;expected+=x>=q->left && x<q->right && y>=q->top && y<q->bottom;}
            CHECK(found==expected);
        }
    }
    rects[0]=(OverlayRect){0,0,32,32,0,0,0,0};CHECK(overlay_bins(&bins,rects,1,32,32,11));
    size_t saved=bins.count;uint32_t words[11];memcpy(words,bins.words,sizeof words);
    CHECK(!overlay_bins(&bins,rects,1,32,32,10));CHECK(bins.count==saved && !memcmp(words,bins.words,sizeof words));
    CHECK(!overlay_bins(&bins,NULL,1,32,32,100));CHECK(!overlay_bins(&bins,rects,262145,32,32,100));
    CHECK(!overlay_bins(&bins,rects,1,UINT_MAX,32,100));CHECK(!overlay_bins(&bins,rects,1,32,0,100));
    rects[0].right=33;CHECK(!overlay_bins(&bins,rects,1,32,32,100));rects[0].right=32;
    rects[0].mode=258;CHECK(overlay_bins(&bins,rects,1,32,32,100));
    rects[0].mode=259;CHECK(!overlay_bins(&bins,rects,1,32,32,100));
    CHECK(overlay_bins(&bins,NULL,0,1,1,2));CHECK(bins.count==2 && !bins.words[0] && !bins.words[1]);
    free(bins.words);printf("PASS overlay bins: %u checks, 200 deterministic random frames and capacity/input guards\n",checks);return 0;
}
