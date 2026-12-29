/* Mod ordering and scrolling content lists share the original menu canvas. */
static int mod_page(unsigned p){return p>=SSA_MENU_MODS_LOADING && p<=SSA_MENU_ARENAS;}
static unsigned mod_rows_page(const SsaMenu *m,unsigned p){
    unsigned n=0,i;
    if(!m->mods)return 0;
    if(p==SSA_MENU_MODS)return m->mods->mod_count;
    if(p==SSA_MENU_ARENAS){n=1;for(i=0;i<m->mods->arena_count;++i)if(m->mods->mods[m->mods->arenas[i].mod].enabled)++n;return n;}
    if(p==SSA_MENU_CUSTOM_LEVELS)return m->custom_campaign<m->mods->campaign_count?m->mods->campaigns[m->custom_campaign].count:0;
    if(p==SSA_MENU_CUSTOM_CAMPAIGNS)for(i=0;i<m->mods->campaign_count;++i)
        if(m->mods->mods[m->mods->campaigns[i].mod].enabled)++n;
    return n;
}
static unsigned mod_rows(const SsaMenu *m){return mod_rows_page(m,m->page);}
static unsigned mod_campaign_index(const SsaMenu *m,unsigned row){
    unsigned i;for(i=0;i<m->mods->campaign_count;++i)if(m->mods->mods[m->mods->campaigns[i].mod].enabled){if(!row--)return i;}
    return SSA_MOD_BROWSER_CAMPAIGNS;
}
static unsigned mod_arena_choice(const SsaMenu *m,unsigned row){
    if(!row)return 0;
    for(unsigned i=0;i<m->mods->arena_count;++i)if(m->mods->mods[m->mods->arenas[i].mod].enabled && !--row)return i+1;
    return (unsigned)-1;
}
static unsigned mod_pointer(SsaMenu *m,int x,int y,unsigned click){
    unsigned row,n=mod_rows(m),first=list_sync(m,n);
    if(list_bar_pointer(m,n,x,y,click))return 0;
    if(m->page==SSA_MENU_MODS && x>=8 && x<224 && y>=LIST_TOP && y<LIST_TOP+LIST_HEIGHT){
        row=first+(unsigned)(y-LIST_TOP)/16;if(row>=n)return 0;m->selection=row;
        return !click?0:x>=200 && x<208?SSA_MENU_RIGHT:x>=192 && x<200?SSA_MENU_LEFT:SSA_MENU_CONFIRM;}
    if(m->page==SSA_MENU_MODS || x<16 || x>=224 || y<LIST_TOP || y>=LIST_TOP+LIST_HEIGHT)return 0;
    row=first+(unsigned)(y-LIST_TOP)/16;if(row>=n)return 0;
    m->selection=row;return click?SSA_MENU_CONFIRM:0;
}
static void mod_step(SsaMenu *m,unsigned input){
    unsigned n=mod_rows(m),p=m->page;
    if(p==SSA_MENU_MODS_LOADING)return;
    if(input&SSA_MENU_BACK){command(m,16);page(m,p==SSA_MENU_ARENAS?SSA_MENU_MULTIPLAYER:p==SSA_MENU_MODS?SSA_MENU_OPTIONS:p==SSA_MENU_CUSTOM_LEVELS?SSA_MENU_CUSTOM_CAMPAIGNS:SSA_MENU_SINGLE);
        if(p==SSA_MENU_MODS)m->selection=3;else if(p==SSA_MENU_CUSTOM_CAMPAIGNS)m->selection=3;return;}
    if(!n){m->selection=m->level_scroll=0;return;}
    if(m->selection>=n)m->selection=n-1;
    move(m,input,n-1);
    if(p==SSA_MENU_MODS && (input&(SSA_MENU_LEFT|SSA_MENU_RIGHT))){
        list_sync(m,n);
        int delta=input&SSA_MENU_LEFT?-1:1;
        if((delta<0 && m->selection) || (delta>0 && m->selection+1<n)){m->mod_move=delta;command(m,12);}
        return;}
    if(input&SSA_MENU_LEFT){m->selection=m->selection>=LIST_ROWS?m->selection-LIST_ROWS:0;command(m,12);}
    if(input&SSA_MENU_RIGHT){m->selection=m->selection+LIST_ROWS<n?m->selection+LIST_ROWS:n-1;command(m,12);}
    list_sync(m,n);
    if(!(input&SSA_MENU_CONFIRM))return;
    if(p==SSA_MENU_ARENAS){m->net_arena_choice=mod_arena_choice(m,m->selection);m->net_arena_changed=1;page(m,SSA_MENU_MULTIPLAYER);command(m,13);}
    else if(p==SSA_MENU_MODS){SsaBrowserMod *mod=&m->mods->mods[m->selection];
        if(!mod->available){command(m,17);return;}mod->enabled^=1;m->mod_changed=m->selection+1;command(m,13);}
    else if(p==SSA_MENU_CUSTOM_CAMPAIGNS){m->custom_campaign=mod_campaign_index(m,m->selection);page(m,SSA_MENU_CUSTOM_LEVELS);command(m,13);}
    else{SsaBrowserCampaign *c=&m->mods->campaigns[m->custom_campaign];
        if(m->selection && !(c->completed&(1u<<(m->selection-1)))){command(m,17);return;}
        m->custom_level=m->selection;
        if(m->settings.alternate_balance){m->custom_difficulty=1;page(m,SSA_MENU_DIFFICULTY);m->selection=SSA_DIFFICULTY_NORMAL;}
        else{m->custom_difficulty=0;m->custom_start=1;}command(m,13);}
}
static void mod_sort_arrow(uint16_t *out,int x,int y,unsigned down,unsigned selected){
    static const uint8_t rows[7]={8,28,62,8,8,8,8};unsigned u,v;
    uint16_t color=selected?0x7fff:0x03e0;
    for(v=0;v<7;++v)for(u=0;u<7;++u)
        if(rows[down?6-v:v]&(1u<<(6-u)))out[(y+(int)v)*240+x+u]=color;
}
static int mod_draw(SsaMenu *m,uint16_t *out,size_t pixels){
    unsigned p=m->draw_page,n=mod_rows_page(m,p),first=list_first(m,n),i;
    const SsaLevelRecord *record=NULL;
    if(p==SSA_MENU_CUSTOM_LEVELS && m->mods && m->custom_campaign<m->mods->campaign_count){
        const SsaBrowserCampaign *c=&m->mods->campaigns[m->custom_campaign];
        record=ssa_level_progress_find(m->level_progress,c->identity,c->count);
    }
    const char *title=p==SSA_MENU_ARENAS?"Arena selection":p==SSA_MENU_MODS_LOADING?"Loading mods":p==SSA_MENU_MODS?"Mods":p==SSA_MENU_CUSTOM_CAMPAIGNS?"Custom campaigns":
        m->mods && m->custom_campaign<m->mods->campaign_count?m->mods->campaigns[m->custom_campaign].title:"Campaign";
    char text[64];
    m->canvas.glyph_count=0;grid_centered(m,title,p==SSA_MENU_MODS_LOADING?32:8,p==SSA_MENU_CUSTOM_LEVELS?1:0,3);
    if(p==SSA_MENU_MODS_LOADING){const SsaModLoadingProgress *v=&m->mod_loading;
        if(v->stage==1 || v->stage==2)snprintf(text,sizeof text,"%s %u / %u",v->stage==1?"Preparing":"Loading",v->current,v->total);
        else snprintf(text,sizeof text,"%s",v->stage==3?"Mods ready":v->stage==4?"Loading failed":"Scanning mods");
        (void)ssa_map_view_text_centered(&m->canvas,text,64,1,4,0);
        snprintf(text,sizeof text,"%.32s",v->stage==3 && !v->total?"No installed mods":v->title);
        (void)ssa_map_view_text_centered(&m->canvas,text,80,1,3,0);
        if(v->resources)snprintf(text,sizeof text,"%u%%   %u resources",v->percent>100?100:v->percent,v->resources);
        else snprintf(text,sizeof text,"%u%%",v->percent>100?100:v->percent);
        (void)ssa_map_view_text_centered(&m->canvas,text,136,1,0,0);
        snprintf(text,sizeof text,"%.34s",v->stage==3?"Ready to play":v->stage==4?"Check the mods folder":v->detail);
        (void)ssa_map_view_text_centered(&m->canvas,text,112,1,4,0);
    }
    else if(!n)(void)ssa_map_view_text_centered(&m->canvas,p==SSA_MENU_MODS?"Place mods in the mods folder":"No enabled campaigns",64,1,4,0);
    if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
    if(p==SSA_MENU_MODS_LOADING){unsigned x,y,percent=m->mod_loading.percent>100?100:m->mod_loading.percent;
        for(y=0;y<9;++y)for(x=0;x<192;++x){uint16_t color;
            if(!y || y==8 || !x || x==191)color=0x03e0;
            else color=x<=190*percent/100?(y==1?0x7fff:0x03e0):0;
            out[(96+y)*240+24+x]=color;
        }
    }
    for(i=first;i<n && i<first+LIST_ROWS;++i){unsigned locked=0;int y=LIST_TOP+(int)(i-first)*16;const char *name;
        if(p==SSA_MENU_ARENAS){unsigned choice=mod_arena_choice(m,i);name=choice?m->mods->arenas[choice-1].title:"Original arenas";}
        else if(p==SSA_MENU_MODS)name=m->mods->mods[i].title;
        else if(p==SSA_MENU_CUSTOM_CAMPAIGNS)name=m->mods->campaigns[mod_campaign_index(m,i)].title;
        else{SsaBrowserCampaign *c=&m->mods->campaigns[m->custom_campaign];name=c->levels[i];locked=i && !(c->completed&(1u<<(i-1)));}
        if(p==SSA_MENU_CUSTOM_LEVELS){
            unsigned best=ssa_level_progress_best(record,i,m->settings.alternate_balance!=0);
            if(level_progress_row(m,out,pixels,name,best,y,m->selection==i,locked)!=1)return -1;
        }else{
            m->canvas.glyph_count=0;
            menu_text(m,name,24,y,1,m->selection==i?3:4,p==SSA_MENU_MODS?160:192);
            if(p==SSA_MENU_MODS){snprintf(text,sizeof text,"%u",i+1);(void)ssa_map_view_text_line(&m->canvas,text,8,y,1,4);}
            if(menu_overlay(m,out,pixels,locked || (p==SSA_MENU_MODS && !m->mods->mods[i].available))!=1)return -1;
        }
        menu_focus(out,16,y,m->selection==i);
        if(p==SSA_MENU_ARENAS)checkbox(out,8,y,m->net_arena_choice==mod_arena_choice(m,i),m->selection==i,0);
        if(locked){static const uint8_t lock[7]={14,10,10,31,27,27,31};unsigned u,v;
            for(v=0;v<7;++v)for(u=0;u<5;++u)if(lock[v]&(1u<<(4-u)))out[(y+v)*240+8+u]=0x4210;}
        if(p==SSA_MENU_MODS){
            if(i)mod_sort_arrow(out,192,y,0,m->selection==i);
            if(i+1<n)mod_sort_arrow(out,200,y,1,m->selection==i);
            checkbox(out,208,y,m->mods->mods[i].enabled,m->selection==i,!m->mods->mods[i].available);}
    }
    if(n && p!=SSA_MENU_MODS_LOADING){const char *status="";
        char arena_status[64];
        if(p==SSA_MENU_ARENAS){unsigned choice=mod_arena_choice(m,m->selection);
            if(choice){snprintf(arena_status,sizeof arena_status,"Up to %u players",m->mods->arenas[choice-1].player_limit);status=arena_status;}else status="Choose the original map when hosting";}
        else if(p==SSA_MENU_MODS)status=m->mods->mods[m->selection].status[0]?m->mods->mods[m->selection].status:"Left/Right: load order";
        else if(p==SSA_MENU_CUSTOM_LEVELS && m->selection && !(m->mods->campaigns[m->custom_campaign].completed&(1u<<(m->selection-1))))status="Locked";
        snprintf(text,sizeof text,"%.34s",status);m->canvas.glyph_count=0;
        menu_center(m,text,LIST_FOOTER,1,0);if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
    }
    if(p!=SSA_MENU_MODS_LOADING)list_bar_draw(m,n,out);
    return 1;
}
