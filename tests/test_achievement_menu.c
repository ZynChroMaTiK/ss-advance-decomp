#define _CRT_SECURE_NO_WARNINGS
#include "ssa/menu.h"
#include "ssa/netricsa.h"
#include "ssa/map_assets.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks,captures;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"achievement menu line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint16_t pixels[38402];
static void capture(SsaMenu *m,const char *directory,const char *name,unsigned id){
    unsigned selected=m->selection,scroll=m->level_scroll,page=m->page;uint16_t pal[256];memcpy(pal,m->canvas.palette,sizeof pal);
    pixels[0]=123;pixels[38401]=456;CHECK(ssa_menu_draw(m,pixels+1,38400)==1);CHECK(pixels[0]==123 && pixels[38401]==456);
    CHECK(selected==m->selection && scroll==m->level_scroll && page==m->page && !memcmp(pal,m->canvas.palette,sizeof pal));
    for(unsigned i=152*240;i<38400;++i)CHECK(pixels[i+1]==m->canvas.palette[m->canvas.background[i]]);
    if(directory){char path[1024];snprintf(path,sizeof path,"%s/%s-%u.ppm",directory,name,id);FILE *f=fopen(path,"wb");CHECK(f);fprintf(f,"P6\n240 160\n255\n");
        for(unsigned i=1;i<=38400;++i){unsigned c=pixels[i];unsigned char rgb[3]={(c&31)*255/31,((c>>5)&31)*255/31,((c>>10)&31)*255/31};CHECK(fwrite(rgb,1,3,f)==3);}CHECK(!fclose(f));++captures;}
}
static void hidden_progress(SsaMenu *m){
    SsaMenu *saved=malloc(sizeof *saved);uint16_t *before=malloc(38400*sizeof *before),*after=malloc(38400*sizeof *after);CHECK(saved && before && after);*saved=*m;
    SsaAchievements a={0};m->achievements=&a;m->selection=m->achievement_selection=SSA_ACH_COUNT-1;m->level_scroll=SSA_ACH_COUNT-5;
    for(unsigned detail=0;detail<2;++detail){
        m->page=m->draw_page=detail?SSA_MENU_ACHIEVEMENT_DETAIL:SSA_MENU_ACHIEVEMENTS;
        a.time_strike_blanks=0;CHECK(ssa_menu_draw(m,before,38400)==1);
        a.time_strike_blanks=9;CHECK(ssa_menu_draw(m,after,38400)==1);
        CHECK(!memcmp(before,after,38400*sizeof *before)); /* Hidden counters reveal no clues. */
    }
    *m=*saved;free(after);free(before);free(saved);
}
static void animation(SsaMenu *m,const char *directory){
    SsaMenu *saved=malloc(sizeof *saved);SsaUiOverlay *foreground=malloc(sizeof *foreground),*out=malloc(sizeof *out),*previous=malloc(sizeof *previous);
    CHECK(saved && foreground && out && previous);*saved=*m;
    CHECK(ssa_menu_achievement_toast(m,SSA_ACH_THOUSAND,foreground));
    CHECK(!memcmp(saved,m,sizeof *m));
    for(unsigned phase=0;phase<8;++phase){
        CHECK(ssa_menu_achievement_animate(m,foreground,phase*64,out));
        CHECK(!memcmp(saved,m,sizeof *m));
        CHECK(!out->tint && !out->panel.width && !out->panel.height);
        unsigned filled=0,changed=0;
        for(unsigned y=0;y<160;++y)for(unsigned x=0;x<240;++x){unsigned at=y*240+x,expected=foreground->pixels[at];
            if(x>=8 && x<232 && y<32 && !(expected&0x1000000)){
                /* Original menu atlas addressing, independent of the shared helper. */
                unsigned sx=(x+phase*64)&511,ty=y/8,tile=(64-(ty/8)*8+(ty&7)*64+sx/8)&511;
                unsigned index=m->grid[(y&7)*8+(x&7)];
                if(!index)index=m->tiles[tile*64+(y&7)*8+(sx&7)];
                unsigned c=m->canvas.palette[index];
                expected=0x1000000|((c&31)*255/31<<16)|(((c>>5)&31)*255/31<<8)|((c>>10)&31)*255/31;++filled;
            }
            CHECK(out->pixels[at]==expected);
            if(phase)changed+=out->pixels[at]!=previous->pixels[at];
        }
        CHECK(filled>3000 && (!phase || changed>100));*previous=*out;
        if(directory){char path[1024];snprintf(path,sizeof path,"%s/animation-%u.ppm",directory,phase);FILE *f=fopen(path,"wb");CHECK(f);fprintf(f,"P6\n240 160\n255\n");
            for(unsigned i=0;i<38400;++i){unsigned c=out->pixels[i];unsigned char rgb[3]={(c>>16)&255,(c>>8)&255,c&255};CHECK(fwrite(rgb,1,3,f)==3);}CHECK(!fclose(f));++captures;}
    }
    CHECK(!ssa_menu_achievement_animate(NULL,foreground,0,out));
    CHECK(!ssa_menu_achievement_animate(m,NULL,0,out));
    CHECK(!ssa_menu_achievement_animate(m,foreground,0,NULL));
    CHECK(!ssa_menu_achievement_animate(m,foreground,0,foreground));
    CHECK(!memcmp(previous,out,sizeof *out));
    free(previous);free(out);free(foreground);free(saved);
}
int main(int argc,char **argv){
    CHECK(argc==2 || argc==3);const char *directory=argc==3?argv[2]:NULL;
    FILE *f=fopen(argv[1],"rb");uint8_t *rom=malloc(0x800000);SsaMenu *m=calloc(1,sizeof *m);CHECK(f && rom && m);CHECK(fread(rom,1,0x800000,f)==0x800000);fclose(f);
    CHECK(ssa_menu_init(m,rom,0x800000,0)==1);m->fade_volume=m->fading=0;m->offset=0;
    SsaAchievements a={0};m->achievements=&a;m->page=m->draw_page=SSA_MENU_EXTRA;
    SsaMenu *before_popups=malloc(sizeof *before_popups);CHECK(before_popups);*before_popups=*m;
    CHECK(m->settings.achievement_popups);
    CHECK(ssa_menu_pointer(m,120,146,1)==SSA_MENU_CONFIRM && m->selection==11);
    CHECK(ssa_menu_step(m,SSA_MENU_CONFIRM)==1 && !m->settings.achievement_popups && m->page==SSA_MENU_EXTRA);
    capture(m,directory,"extras-popups-off",0);
    CHECK(ssa_menu_pointer(m,120,146,2)==SSA_MENU_LEFT && m->selection==11);
    CHECK(ssa_menu_step(m,SSA_MENU_LEFT)==1 && m->settings.achievement_popups);
    CHECK(ssa_menu_step(m,SSA_MENU_UP)==1 && m->selection==10);
    CHECK(ssa_menu_step(m,SSA_MENU_DOWN)==1 && m->selection==11);
    CHECK(ssa_menu_step(m,SSA_MENU_DOWN)==1 && m->selection==11);
    for(unsigned language=0;language<3;++language){m->language=language;capture(m,directory,"extras-popups-on",language);}
    /* Keep the earlier capture sequence at its original animation phase. */
    *m=*before_popups;free(before_popups);
    CHECK(ssa_menu_pointer(m,120,138,1)==SSA_MENU_CONFIRM && m->selection==10);
    CHECK(ssa_menu_step(m,SSA_MENU_CONFIRM)==1 && m->page==SSA_MENU_ACHIEVEMENTS);CHECK(ssa_menu_step(m,0)==1);capture(m,directory,"locked",0);
    for(unsigned gap=0;gap<4;++gap)for(unsigned dy=0;dy<8;++dy){
        unsigned y=48+gap*24+dy;
        for(unsigned x=8;x<224;++x)CHECK(pixels[1+y*240+x]==m->canvas.palette[m->canvas.background[y*240+x]]);
        CHECK(!ssa_menu_pointer(m,40,(int)y,1) && m->selection==0);
        CHECK(!ssa_menu_pointer(m,40,(int)y,0) && m->selection==0);
    }
    CHECK(ssa_menu_pointer(m,40,143,1)==SSA_MENU_CONFIRM && m->selection==4);m->selection=0;
    for(unsigned i=1;i<SSA_ACH_COUNT;++i){CHECK(ssa_menu_step(m,SSA_MENU_DOWN)==1 && m->selection==i);CHECK(m->level_scroll==(i<5?0:i-4));}
    CHECK(ssa_menu_step(m,0)==1);capture(m,directory,"locked",1);
    CHECK(ssa_menu_step(m,SSA_MENU_CONFIRM)==1 && m->page==SSA_MENU_ACHIEVEMENT_DETAIL);CHECK(ssa_menu_step(m,SSA_MENU_BACK)==1 && m->page==SSA_MENU_ACHIEVEMENTS && m->selection==SSA_ACH_COUNT-1 && m->level_scroll==SSA_ACH_COUNT-5);
    CHECK(ssa_menu_step(m,0)==1); /* Apply the normal deferred draw-page handoff. */
    CHECK(ssa_menu_scroll(m,-100)==1 && m->level_scroll==0);CHECK(!ssa_menu_pointer(m,227,141,1) && m->page==SSA_MENU_ACHIEVEMENTS && m->level_scroll==SSA_ACH_COUNT-5);
    CHECK(!ssa_menu_pointer(m,120,153,1));CHECK(ssa_menu_step(m,SSA_MENU_BACK)==1 && m->page==SSA_MENU_EXTRA && m->selection==10);
    CHECK(ssa_menu_step(m,0)==1);capture(m,directory,"extras",0);
    uint64_t icon_hash[SSA_ACH_COUNT];static SsaUiOverlay overlay;uint32_t colors[8];unsigned color_count=0;
    for(unsigned state=0;state<2;++state){a.unlocked=state?ssa_achievement_mask():0;
        for(unsigned row=0;row<SSA_ACH_COUNT;++row){unsigned id=ssa_achievement_at(row)->id;m->page=m->draw_page=SSA_MENU_ACHIEVEMENT_DETAIL;m->achievement_selection=row;
            CHECK(ssa_map_view_text_width(&m->canvas,ssa_achievement_definition(id)->name,1)<=176);
            capture(m,directory,state?"unlocked-detail":"locked-detail",id);
            uint64_t saved_unlocks=a.unlocked;
            if(!state && ssa_achievement_definition(id)->hidden){
                CHECK(!ssa_menu_achievement_toast(m,id,&overlay));
                static uint16_t concealed[38400];static unsigned hidden_seen;
                if(!hidden_seen++)memcpy(concealed,pixels+1,sizeof concealed);
                else CHECK(!memcmp(concealed,pixels+1,sizeof concealed));
                a.unlocked|=UINT64_C(1)<<id;
            }
            CHECK(ssa_menu_achievement_toast(m,id,&overlay));a.unlocked=saved_unlocks;unsigned colored=0,inner_rim_open=0;uint64_t hash=14695981039346656037ULL;
            CHECK(!overlay.tint && !overlay.panel.width && !overlay.panel.height);
            for(unsigned i=0;i<38400;++i){unsigned x=i%240,y=i/240;
                if(x<SSA_ACH_TOAST_X || x>=SSA_ACH_TOAST_X+SSA_ACH_TOAST_WIDTH || y>=SSA_ACH_TOAST_Y+SSA_ACH_TOAST_HEIGHT)CHECK(!overlay.pixels[i]);
                if(x>=16 && x<32 && y>=8 && y<24){hash=(hash^overlay.pixels[i])*1099511628211ULL;if((overlay.pixels[i]&0xffffff)!=0x080808)++colored;
                    unsigned found=0;while(found<color_count && colors[found]!=overlay.pixels[i])++found;
                    if(found==color_count){CHECK(color_count<8);colors[color_count++]=overlay.pixels[i];}
                    if(x==16 || x==31 || y==8 || y==23)CHECK(overlay.pixels[i]==(x==16 || y==8?0x1e6a431u:0x1834a20u));
                    else if(x==17 || x==30 || y==9 || y==22)inner_rim_open+=overlay.pixels[i]!=0x1e6a431u && overlay.pixels[i]!=0x1834a20u;
                    if(state)for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx){
                        unsigned c=pixels[1+(40+(y-8)*2+dy)*240+104+(x-16)*2+dx];
                        CHECK((overlay.pixels[i]&0xffffff)==((c&31)*255/31<<16|((c>>5)&31)*255/31<<8|(c>>10)*255/31));}}}
            for(unsigned y=1;y<31;++y)CHECK(overlay.pixels[y*240+224]&0x1000000);
            for(unsigned y=8;y<=24;y+=8)for(unsigned x=225;x<231;++x)CHECK(overlay.pixels[y*240+x]&0x1000000);
            CHECK(!overlay.pixels[9*240+225]);
            if(directory && !state){char path[1024];snprintf(path,sizeof path,"%s/toast-%u.ppm",directory,id);FILE *toast=fopen(path,"wb");CHECK(toast);fprintf(toast,"P6\n240 160\n255\n");
                for(unsigned i=0;i<38400;++i){unsigned c=overlay.pixels[i];unsigned char rgb[3]={(c>>16)&255,(c>>8)&255,c&255};CHECK(fwrite(rgb,1,3,toast)==3);}CHECK(!fclose(toast));++captures;}
            CHECK(colored>50 && inner_rim_open>0);if(!state){icon_hash[row]=hash;for(unsigned j=0;j<row;++j)CHECK(icon_hash[j]!=hash);}else CHECK(hash==icon_hash[row]);
        }
        m->page=m->draw_page=SSA_MENU_ACHIEVEMENTS;m->selection=m->level_scroll=0;capture(m,directory,state?"unlocked":"locked",2);
    }
    hidden_progress(m);animation(m,directory);
    CHECK(color_count==8);CHECK(!ssa_menu_achievement_toast(m,SSA_ACH_ID_LIMIT,&overlay));
    for(unsigned id=0;id<SSA_ACH_ID_LIMIT;++id)if(!ssa_achievement_definition(id))CHECK(!ssa_menu_achievement_toast(m,id,&overlay));
    /* Exact original atlas pixels, safe rejection, and no full dossier allocation. */
    uint8_t frame[3456];CHECK(ssa_lz77_decode(rom+0xaaf38,0x800000-0xaaf38,frame,sizeof frame,NULL));
    for(unsigned i=0;i<38402;++i)pixels[i]=0x41a7;
    CHECK(ssa_netricsa_frame_box(rom,0x800000,pixels+1,38400,8,0,28,4)==1);
    unsigned transparent=0;
    for(unsigned y=0;y<160;++y)for(unsigned x=0;x<240;++x){unsigned expected=0x41a7;
        if(x>=8 && x<232 && y<32){
            if(x==8 || x==231 || !y || y==31)expected=0x1fe0;
            else{unsigned color=frame[32*64+(y%8)*8+x%8];
                if(color)expected=rom[0xa8168+color*2]|(unsigned)rom[0xa8169+color*2]<<8;else ++transparent;}}
        CHECK(pixels[1+y*240+x]==expected);}
    CHECK(transparent>4000 && pixels[0]==0x41a7 && pixels[38401]==0x41a7);
    uint16_t *copy=malloc(sizeof pixels);CHECK(copy);memcpy(copy,pixels,sizeof pixels);
    CHECK(ssa_netricsa_frame_box(rom,0x800000,pixels+1,38400,239,159,2,2)==-1);
    CHECK(ssa_netricsa_frame_box(rom,0x800000,pixels+1,38400,8,0,UINT32_MAX,4)==-1);
    CHECK(ssa_netricsa_frame_box(rom,0x800000,pixels+1,38399,8,0,28,4)==-1);
    CHECK(ssa_netricsa_frame_box(rom,0x800000-1,pixels+1,38400,8,0,28,4)==-1);
    uint8_t header=rom[0xaaf38];rom[0xaaf38]=0;
    CHECK(ssa_netricsa_frame_box(rom,0x800000,pixels+1,38400,8,0,28,4)==-1);rom[0xaaf38]=header;
    CHECK(!memcmp(copy,pixels,sizeof pixels));free(copy);
    free(m);free(rom);printf("PASS achievement menus: %u checks, %u captures, %u shared icons, eight identical hidden placeholders, navigation and margins\n",checks,captures,SSA_ACH_COUNT);return 0;
}
