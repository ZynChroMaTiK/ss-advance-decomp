/* Shared pixel-height viewport. Ordinary indexes retain seven 16px rows;
 * range controls add one 8px tile below their label/bar pair. Achievements
 * leave that tile between entries, without reserving a trailing gap. */
enum {LIST_ROWS=7,LIST_TOP=32,LIST_HEIGHT=LIST_ROWS*16,LIST_FOOTER=LIST_TOP+LIST_HEIGHT,LIST_BAR_X=224,LIST_BAR_WIDTH=8};
static unsigned list_row_height(unsigned page,unsigned row){
    return page==SSA_MENU_ACHIEVEMENTS || (page==SSA_MENU_CONTROLS && row==3) || (page==SSA_MENU_PAD_SETTINGS && row>=2 && row<=4)?24:16;
}
static unsigned list_row_extent(unsigned page,unsigned row){return page==SSA_MENU_ACHIEVEMENTS?16:list_row_height(page,row);}
static unsigned list_offset(unsigned page,unsigned row){
    unsigned y=0;for(unsigned i=0;i<row;++i)y+=list_row_height(page,i);return y;
}
static unsigned list_end(unsigned page,unsigned n,unsigned first){
    unsigned y=0,row=first;while(row<n && y+list_row_extent(page,row)<=LIST_HEIGHT)y+=list_row_height(page,row++);return row;
}
static unsigned list_last(unsigned page,unsigned n){
    unsigned first=n,y=0;
    while(first){unsigned height=first==n?list_row_extent(page,first-1):list_row_height(page,first-1);
        if(y+height>LIST_HEIGHT)break;y+=height;--first;}
    return first;
}
static unsigned list_first_page(const SsaMenu *m,unsigned n,unsigned page){
    unsigned last=list_last(page,n),first=m->level_scroll>last?last:m->level_scroll;
    if(n && m->selection<n){
        if(m->selection<first)first=m->selection;
        while(m->selection>=list_end(page,n,first))++first;
    }
    return first;
}
static unsigned list_first(const SsaMenu *m,unsigned n){return list_first_page(m,n,m->page);}
static unsigned list_sync(SsaMenu *m,unsigned n){return m->level_scroll=list_first(m,n);}
static unsigned list_thumb(unsigned page,unsigned n){
    unsigned total=list_offset(page,n);if(n)total-=list_row_height(page,n-1)-list_row_extent(page,n-1);
    unsigned size=total>LIST_HEIGHT?LIST_HEIGHT*LIST_HEIGHT/total:LIST_HEIGHT;
    return size<8?8:size;
}
static void list_position(SsaMenu *m,unsigned n,unsigned first){
    unsigned last=list_last(m->page,n);m->level_scroll=first>last?last:first;
    if(!n){m->selection=0;return;}
    if(m->selection>=n)m->selection=n-1;
    if(m->selection<m->level_scroll)m->selection=m->level_scroll;
    unsigned end=list_end(m->page,n,m->level_scroll);
    if(m->selection>=end)m->selection=end-1;
}
static int list_bar_pointer(SsaMenu *m,unsigned n,int x,int y,unsigned click){
    unsigned page=m->page,last=list_last(page,n);if(!last)return 0;
    if(x<LIST_BAR_X || x>=LIST_BAR_X+LIST_BAR_WIDTH || y<LIST_TOP || y>=LIST_TOP+LIST_HEIGHT)return 0;
    unsigned first=list_sync(m,n),size=list_thumb(page,n),max_offset=list_offset(page,last);
    if(click){
        unsigned top=list_offset(page,first)*(LIST_HEIGHT-size)/max_offset;int pos=y-LIST_TOP;
        if(pos<(int)top || pos>=(int)(top+size)){
            pos-=(int)size/2;if(pos<0)pos=0;if(pos>LIST_HEIGHT-(int)size)pos=LIST_HEIGHT-(int)size;
            unsigned offset=((unsigned)pos*max_offset+(LIST_HEIGHT-size)/2)/(LIST_HEIGHT-size),row=0;
            while(row<last && list_offset(page,row+1)<=offset)++row;
            if(page!=SSA_MENU_CONTROLS && page!=SSA_MENU_PAD_SETTINGS)
                row=((unsigned)pos*last+(LIST_HEIGHT-size)/2)/(LIST_HEIGHT-size);
            list_position(m,n,row);
        }
    }
    return 1; /* Clicking the bar never activates an item. */
}
static void list_bar_draw(const SsaMenu *m,unsigned n,uint16_t *out){
    unsigned page=m->draw_page,last=list_last(page,n);if(!last)return;
    unsigned first=list_first_page(m,n,page),size=list_thumb(page,n);
    unsigned top=list_offset(page,first)*(LIST_HEIGHT-size)/list_offset(page,last);
    for(unsigned y=0;y<LIST_HEIGHT;++y)for(unsigned x=0;x<LIST_BAR_WIDTH;++x){
        uint16_t color=0x1084;if(!x || x==LIST_BAR_WIDTH-1)color=0x4210;
        else if(y>=top && y<top+size)color=x==1?0x7fff:0x03e0;
        out[(LIST_TOP+y)*240+LIST_BAR_X+x]=color;
    }
}
