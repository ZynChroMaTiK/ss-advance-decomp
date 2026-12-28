/* Shared visible rows; browsing never changes an admitted host selection. */
static int host_list_page(unsigned p){return p>=SSA_MENU_COOP_CAMPAIGNS && p<=SSA_MENU_HOST_MAPS;}
static unsigned host_maps(const SsaMenu *m){unsigned n=4;
    if(m->mods)for(unsigned i=0;i<m->mods->arena_count;++i)
        if(m->mods->arenas[i].mod<m->mods->mod_count && m->mods->mods[m->mods->arenas[i].mod].enabled)++n;
    return n;}
static unsigned host_map_choice(const SsaMenu *m,unsigned row){
    if(row<4)return 0;row-=4;
    if(m->mods)for(unsigned i=0;i<m->mods->arena_count;++i)
        if(m->mods->arenas[i].mod<m->mods->mod_count && m->mods->mods[m->mods->arenas[i].mod].enabled && !row--)return i+1;
    return (unsigned)-1;}
static unsigned host_map_row(const SsaMenu *m){
    if(!m->net_arena_choice)return m->multiplayer.map<4?m->multiplayer.map:0;
    unsigned row=4;
    if(m->mods)for(unsigned i=0;i<m->mods->arena_count;++i)
        if(m->mods->arenas[i].mod<m->mods->mod_count && m->mods->mods[m->mods->arenas[i].mod].enabled){
            if(i+1==m->net_arena_choice)return row;
            ++row;
        }
    return 0;}
static unsigned host_list_rows(const SsaMenu *m,unsigned p){
    if(p==SSA_MENU_HOST_MAPS)return host_maps(m);
    if(!m->coop_catalog)return 0;
    if(p==SSA_MENU_COOP_CAMPAIGNS)return m->coop_catalog->count;
    return m->net_campaign_choice<m->coop_catalog->count?m->coop_catalog->campaigns[m->net_campaign_choice].count:0;}
static unsigned host_list_pointer(SsaMenu *m,int x,int y,unsigned click){
    unsigned n=host_list_rows(m,m->page),first=list_sync(m,n);
    if(list_bar_pointer(m,n,x,y,click))return 0;
    if(x<16 || x>=224 || y<LIST_TOP || y>=LIST_TOP+LIST_HEIGHT)return 0;
    unsigned row=first+(unsigned)(y-LIST_TOP)/16;if(row>=n)return 0;
    m->selection=row;return click?SSA_MENU_CONFIRM:0;}
static void host_list_step(SsaMenu *m,unsigned input){
    unsigned p=m->page,n=host_list_rows(m,p);
    if(input&SSA_MENU_BACK){
        if(p==SSA_MENU_COOP_LEVELS){page(m,SSA_MENU_COOP_CAMPAIGNS);m->selection=m->net_campaign_choice;}
        else page(m,p==SSA_MENU_HOST_MAPS?SSA_MENU_HOST:SSA_MENU_COOP);
        command(m,16);return;}
    if(!n){m->selection=0;return;}
    if(m->selection>=n)m->selection=n-1;
    move(m,input,n-1);
    if(input&SSA_MENU_LEFT)m->selection=m->selection>=LIST_ROWS?m->selection-LIST_ROWS:0;
    if(input&SSA_MENU_RIGHT)m->selection=m->selection+LIST_ROWS<n?m->selection+LIST_ROWS:n-1;
    list_sync(m,n);
    if(!(input&SSA_MENU_CONFIRM))return;
    if(p==SSA_MENU_COOP_CAMPAIGNS){
        m->net_campaign_choice=m->selection;page(m,SSA_MENU_COOP_LEVELS);
        m->selection=m->net_campaign_choice==m->coop.campaign?m->coop.map:0;
    }else if(p==SSA_MENU_COOP_LEVELS){
        m->coop.campaign=m->net_campaign_choice;m->coop.map=m->selection;coop_choice(m);page(m,SSA_MENU_COOP);
    }else{
        unsigned choice=host_map_choice(m,m->selection);if(choice==(unsigned)-1)return;
        if(!choice)m->multiplayer.map=m->selection;
        m->net_arena_choice=choice;m->net_arena_changed=1;page(m,SSA_MENU_HOST);
    }
    m->net_status[0]=0;command(m,13);
}
static int host_list_draw(SsaMenu *m,uint16_t *out,size_t pixels){
    unsigned p=m->draw_page,n=host_list_rows(m,p),first=list_first(m,n);
    const char *title=p==SSA_MENU_HOST_MAPS?"Deathmatch maps":p==SSA_MENU_COOP_CAMPAIGNS?"Co-op campaigns":"Campaign levels";
    m->canvas.glyph_count=0;grid_centered(m,title,8,0,3);
    if(!n)(void)ssa_map_view_text_centered(&m->canvas,"No loaded campaigns",64,1,4,0);
    if(p==SSA_MENU_COOP_LEVELS && n)menu_center(m,m->coop_catalog->campaigns[m->net_campaign_choice].title,24,1,4);
    if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
    for(unsigned row=first;row<n && row<first+LIST_ROWS;++row){const char *name;
        if(p==SSA_MENU_HOST_MAPS){unsigned choice=host_map_choice(m,row);name=choice?m->mods->arenas[choice-1].title:ssa_map_view_text(&m->canvas,60+row);}
        else if(p==SSA_MENU_COOP_CAMPAIGNS)name=m->coop_catalog->campaigns[row].title;
        else name=m->coop_catalog->campaigns[m->net_campaign_choice].levels[row];
        m->canvas.glyph_count=0;int y=LIST_TOP+(int)(row-first)*16;
        menu_focus(out,16,y,row==m->selection);
        menu_text(m,name?name:"",24,y,1,row==m->selection?3:4,192);
        if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
    }
    list_bar_draw(m,n,out);
    return 1;
}
