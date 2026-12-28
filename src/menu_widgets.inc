/* Shared 240x160 menu presentation. Original fonts/palettes, vertical tile grid.
 * Text fitting is measured in pixels; it never changes the source/catalogue. */
static unsigned menu_value_palette(unsigned selected){return selected?3:0;}
static void menu_fit(const SsaMenu *m,const char *text,char *out,size_t cap,unsigned font,unsigned width){
    size_t n=0;while(text[n] && text[n]!='\n' && n+1<cap){out[n]=text[n];++n;}out[n]=0;
    if(text[n] || ssa_map_view_text_width(&m->canvas,out,font)>width){
        while(n){out[--n]=0;
            if(n+4<=cap){memcpy(out+n,"...",4);if(ssa_map_view_text_width(&m->canvas,out,font)<=width)return;}}
        out[0]=0;
    }
}
static void menu_text(SsaMenu *m,const char *text,int x,int y,unsigned font,unsigned palette,unsigned width){
    char fit[128];menu_fit(m,text,fit,sizeof fit,font,width);
    (void)ssa_map_view_text_line(&m->canvas,fit,x,y,font,palette);
}
static void menu_center(SsaMenu *m,const char *text,int y,unsigned font,unsigned palette){
    char fit[128];menu_fit(m,text,fit,sizeof fit,font,208);
    int x=120-(int)(ssa_map_view_text_width(&m->canvas,fit,font)/2);
    (void)ssa_map_view_text_line(&m->canvas,fit,x,y,font,palette);
}
/* Status occupies reserved rows, never the last selectable row. Wrap at words
 * before fitting the final line so useful connection errors remain readable. */
static void menu_notice(SsaMenu *m,const char *text,int y,unsigned rows){
    while(rows>1 && ssa_map_view_text_width(&m->canvas,text,1)>208){
        char line[128];size_t n=0,word=0;
        while(text[n] && n+1<sizeof line){line[n]=text[n];line[n+1]=0;
            if(ssa_map_view_text_width(&m->canvas,line,1)>208)break;
            if(text[n]==' ')word=n;++n;}
        if(word)n=word;if(!n)break;line[n]=0;
        menu_center(m,line,y,1,0);text+=n;while(*text==' ')++text;y+=8;--rows;
    }
    menu_center(m,text,y,1,0);
}
/* A small solid focus marker supplements color on dense lists and forms. */
static void menu_focus(uint16_t *out,int x,int y,unsigned selected){
    if(!selected)return;
    for(int dy=1;dy<6;++dy)for(int dx=0;dx<3;++dx)
        if(dx<=(dy<3?dy-1:5-dy))out[(y+dy)*240+x+dx]=0x7fff;
}
static int menu_overlay(SsaMenu *m,uint16_t *out,size_t pixels,unsigned disabled){
    uint16_t saved[80];if(disabled){memcpy(saved,m->canvas.palette,sizeof saved);
        for(unsigned bank=0;bank<5;++bank)for(unsigned i=1;i<8;++i)
            m->canvas.palette[bank*16+i]=(uint16_t)((saved[48+i]&0x7bde)>>1);}
    int result=ssa_map_view_overlay(&m->canvas,out,pixels);
    if(disabled)memcpy(m->canvas.palette,saved,sizeof saved);return result;
}
static void checkbox(uint16_t *out,int x,int y,unsigned checked,unsigned selected,unsigned disabled){
    unsigned u,v;uint16_t c=disabled?0x4210:selected?0x7fff:0x03ff;
    for(v=0;v<7;++v)for(u=0;u<7;++u)
        if(!u || !v || u==6 || v==6 || (checked && u>=2 && u<=4 && v>=2 && v<=4))
            out[(y+(int)v)*240+x+u]=(checked && u>=2 && u<=4 && v>=2 && v<=4 && !disabled)?0x03ff:c;
}
/* Shared Settings/Controls range style; values are normalized to zero. */
static void range_bar_at(uint16_t *out,int left,int top,unsigned value,unsigned maximum,unsigned selected,unsigned disabled){
    for(unsigned y=0;y<=BAR_HEIGHT;++y)for(unsigned x=0;x<=BAR_SPAN;++x){unsigned c;
        if(!y || y==BAR_HEIGHT || !x || x==BAR_SPAN)c=!disabled && selected?0x7fff:0x4210;
        else c=x*maximum<=value*BAR_SPAN?0x03e0:0x1084;
        if(disabled)c=(c&0x7bde)>>1;
        out[(top+y)*240+left+x]=(uint16_t)c;
    }
}
static void range_bar(uint16_t *out,int top,unsigned value,unsigned maximum,unsigned selected,unsigned disabled){
    range_bar_at(out,PANEL_LEFT,top,value,maximum,selected,disabled);
}
