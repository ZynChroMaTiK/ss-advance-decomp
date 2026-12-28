#include "achievement_icons.inc"
#include "ssa/netricsa.h"
/* Bank 1 is local to this draw. Restore it even on overlay failure; graphics
 * overrides and later menus must retain their original palette. */
static int achievement_overlay(SsaMenu *m,uint16_t *out,size_t pixels){
    uint16_t saved[16];memcpy(saved,m->canvas.palette+16,sizeof saved);
    for(unsigned i=0;i<16;++i){unsigned c=m->canvas.palette[48+i];
        unsigned grey=((c&31)+((c>>5)&31)+((c>>10)&31))/6;
        m->canvas.palette[16+i]=(uint16_t)(grey|(grey<<5)|(grey<<10));}
    int result=ssa_map_view_overlay(&m->canvas,out,pixels);
    memcpy(m->canvas.palette+16,saved,sizeof saved);return result;
}
static unsigned achievement_page(unsigned p){return p==SSA_MENU_ACHIEVEMENTS || p==SSA_MENU_ACHIEVEMENT_DETAIL;}
static unsigned achievement_pointer(SsaMenu *m,int x,int y,unsigned click){
    if(m->page==SSA_MENU_ACHIEVEMENT_DETAIL)return click==1?SSA_MENU_BACK:0;
    if(list_bar_pointer(m,SSA_ACH_COUNT,x,y,click==1))return 0;
    if(x<16 || x>=224 || y<LIST_TOP || y>=LIST_FOOTER)return 0;
    unsigned height=list_row_height(m->page,0),dy=(unsigned)(y-LIST_TOP);
    if(dy%height>=list_row_extent(m->page,0))return 0;
    unsigned row=list_sync(m,SSA_ACH_COUNT)+dy/height;
    if(row>=SSA_ACH_COUNT)return 0;m->selection=row;return click==1?SSA_MENU_CONFIRM:0;
}
static void achievement_step(SsaMenu *m,unsigned input){
    if(m->page==SSA_MENU_ACHIEVEMENT_DETAIL){
        if(input&(SSA_MENU_BACK|SSA_MENU_CONFIRM)){
            unsigned row=m->achievement_selection,scroll=m->achievement_scroll;
            page(m,SSA_MENU_ACHIEVEMENTS);m->selection=row;m->level_scroll=scroll;command(m,16);
        }return;
    }
    if(m->selection>=SSA_ACH_COUNT)m->selection=SSA_ACH_COUNT-1;
    move(m,input,SSA_ACH_COUNT-1);list_sync(m,SSA_ACH_COUNT);
    if(input&SSA_MENU_BACK){page(m,SSA_MENU_EXTRA);m->selection=EXTRA_ACHIEVEMENTS;command(m,16);}
    else if(input&SSA_MENU_CONFIRM){m->achievement_selection=m->selection;m->achievement_scroll=m->level_scroll;page(m,SSA_MENU_ACHIEVEMENT_DETAIL);command(m,13);}
}
static int achievement_draw(SsaMenu *m,uint16_t *out,size_t pixels){
    char text[96];m->canvas.glyph_count=0;
    if(m->draw_page==SSA_MENU_ACHIEVEMENT_DETAIL){
        const SsaAchievementDefinition *d=ssa_achievement_at(m->achievement_selection);if(!d)return -1;unsigned id=d->id;
        unsigned unlocked=m->achievements && ((m->achievements->unlocked>>id)&1);
        if(ssa_achievement_concealed(m->achievements,id)){
            menu_center(m,"Hidden achievement",8,0,1);
            if(achievement_overlay(m,out,pixels)!=1)return -1;
            achievement_icon(out,id,104,40,2,1);m->canvas.glyph_count=0;
            menu_center(m,"Not yet unlocked",80,1,1);menu_center(m,"Unlock to reveal.",104,1,1);
            return achievement_overlay(m,out,pixels);
        }
        unsigned title_font=ssa_map_view_text_width(&m->canvas,d->name,0)>208?1:0;
        menu_center(m,d->name,8,title_font,3);
        if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
        achievement_icon(out,id,104,40,2,!unlocked);
        m->canvas.glyph_count=0;menu_center(m,unlocked?"Unlocked":"Not yet unlocked",80,1,unlocked?0:4);
        menu_notice(m,d->description,96,4);
        if(d->target>1){snprintf(text,sizeof text,"%u / %u",ssa_achievement_progress(m->achievements,id),d->target);menu_center(m,text,128,1,3);}
        if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
        if(d->target>1)range_bar_at(out,120-BAR_SPAN/2,136,ssa_achievement_progress(m->achievements,id),d->target,0,0);
        return 1;
    }
    menu_center(m,"Achievements",8,0,3);snprintf(text,sizeof text,"%u unlocked",ssa_achievement_count(m->achievements));menu_center(m,text,24,1,0);
    if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
    unsigned first=list_first_page(m,SSA_ACH_COUNT,m->draw_page);
    for(unsigned i=first;i<list_end(m->draw_page,SSA_ACH_COUNT,first);++i){
        const SsaAchievementDefinition *d=ssa_achievement_at(i);unsigned id=d->id;
        int y=LIST_TOP+(int)(list_offset(m->draw_page,i)-list_offset(m->draw_page,first));
        unsigned unlocked=m->achievements && ((m->achievements->unlocked>>id)&1);
        unsigned hidden=ssa_achievement_concealed(m->achievements,id);
        achievement_icon(out,id,16,y,1,!unlocked);m->canvas.glyph_count=0;
        menu_text(m,hidden?"Hidden achievement":d->name,40,y,1,m->selection==i?3:hidden?1:unlocked?0:4,176);
        if(d->target>1 && !unlocked && !hidden){snprintf(text,sizeof text,"%u / %u",ssa_achievement_progress(m->achievements,id),d->target);menu_text(m,text,40,y+8,1,0,176);}
        else menu_text(m,hidden?"Unlock to reveal.":d->description,40,y+8,1,hidden?1:4,176);
        if(achievement_overlay(m,out,pixels)!=1)return -1;
    }
    m->canvas.glyph_count=0;list_bar_draw(m,SSA_ACH_COUNT,out);return 1;
}
int ssa_menu_achievement_toast(SsaMenu *m,unsigned id,SsaUiOverlay *out){
    const SsaAchievementDefinition *d=ssa_achievement_definition(id);if(!m || !m->canvas.loaded || !d || !out)return 0;
    if(ssa_achievement_concealed(m->achievements,id))return 0;
    uint16_t *pixels=malloc(38400*sizeof *pixels);if(!pixels)return 0;
    SsaMapGlyph glyphs[128];unsigned count=m->canvas.glyph_count;memcpy(glyphs,m->canvas.glyphs,sizeof glyphs);
    for(unsigned i=0;i<38400;++i)pixels[i]=0x8000;
    if(ssa_netricsa_frame_box(m->canvas.rom,m->canvas.rom_size,pixels,38400,
        SSA_ACH_TOAST_X,SSA_ACH_TOAST_Y,SSA_ACH_TOAST_WIDTH/8,SSA_ACH_TOAST_HEIGHT/8)!=1){free(pixels);return 0;}
    achievement_icon(pixels,id,16,8,1,0);m->canvas.glyph_count=0;
    menu_text(m,"Achievement unlocked",40,8,1,0,184);menu_text(m,d->name,40,16,1,3,184);
    int ok=ssa_map_view_overlay(&m->canvas,pixels,38400)==1;
    m->canvas.glyph_count=count;memcpy(m->canvas.glyphs,glyphs,sizeof glyphs);
    memset(out,0,sizeof *out);
    if(ok)for(unsigned i=0;i<38400;++i)if(!(pixels[i]&0x8000)){unsigned c=pixels[i];out->pixels[i]=0x1000000|((c&31)*255/31<<16)|(((c>>5)&31)*255/31<<8)|((c>>10)&31)*255/31;}
    free(pixels);return ok;
}
int ssa_menu_achievement_animate(const SsaMenu *m,const SsaUiOverlay *foreground,unsigned scroll,SsaUiOverlay *out){
    if(!m || !m->canvas.loaded || !foreground || !out || foreground==out)return 0;
    *out=*foreground;out->tint=0;out->panel=(SsaUiPanel){0};
    for(unsigned y=SSA_ACH_TOAST_Y;y<SSA_ACH_TOAST_Y+SSA_ACH_TOAST_HEIGHT;++y)
    for(unsigned x=SSA_ACH_TOAST_X;x<SSA_ACH_TOAST_X+SSA_ACH_TOAST_WIDTH;++x){unsigned at=y*240+x;
        if(!(foreground->pixels[at]&0x1000000)){
            unsigned c=m->canvas.palette[menu_background_pixel(m,x,y,scroll,1)];
            out->pixels[at]=0x1000000|((c&31)*255/31<<16)|(((c>>5)&31)*255/31<<8)|((c>>10)&31)*255/31;
        }
    }
    return 1;
}
