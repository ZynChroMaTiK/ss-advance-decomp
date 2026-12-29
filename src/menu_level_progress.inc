/* Base and custom Select Level share the same two-column row. Reserve enough
 * space for every localized difficulty so names never run into the result. */
static const char *level_difficulty_text(SsaMenu *m,unsigned difficulty){
    return m->settings.alternate_balance?difficulty_text(m,difficulty):ssa_map_view_text(&m->canvas,243+difficulty);
}
static int level_progress_row(SsaMenu *m,uint16_t *out,size_t pixels,const char *name,unsigned best,int y,unsigned selected,unsigned locked){
    unsigned width=0,classic=m->settings.alternate_balance!=0;
    for(unsigned d=0;d<(classic?6u:3u);++d){const char *text=level_difficulty_text(m,d);
        if(!text)return -1;
        unsigned current=ssa_map_view_text_width(&m->canvas,text,1);if(current>width)width=current;}
    if(width>88)width=88;
    if(best>(classic?6u:3u))best=0;
    const char *value=best?level_difficulty_text(m,best-1):"-";
    if(!name || !value)return -1;
    m->canvas.glyph_count=0;
    menu_text(m,name,24,y,1,selected?3:4,184-width);
    if(menu_overlay(m,out,pixels,locked)!=1)return -1;
    m->canvas.glyph_count=0;
    int x=216-(int)ssa_map_view_text_width(&m->canvas,value,1);
    (void)ssa_map_view_text_line(&m->canvas,value,x,y,1,menu_value_palette(selected));
    return menu_overlay(m,out,pixels,locked);
}
