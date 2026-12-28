/* Exercise the shared behavior through the public menu API, including empty
 * catalogs and the longest supported campaign/level indexes. */
static void list_checks(SsaMenu *m){
    static SsaModBrowser browser;
    static SsaCoopCatalog catalog;
    static const unsigned pages[]={SSA_MENU_CUSTOM_CAMPAIGNS,SSA_MENU_CUSTOM_LEVELS,
        SSA_MENU_COOP_CAMPAIGNS,SSA_MENU_COOP_LEVELS,SSA_MENU_HOST_MAPS,SSA_MENU_ARENAS,SSA_MENU_LEVEL_SELECT,SSA_MENU_MODS};
    static const unsigned sizes[]={0,1,6,7,8,12,16,32,64};
    browser.mod_count=1;browser.mods[0].enabled=1;
    for(unsigned i=0;i<SSA_MOD_BROWSER_MODS;++i){snprintf(browser.mods[i].title,64,"Loaded mod %u",i+1);browser.mods[i].available=1;}
    for(unsigned i=0;i<64;++i){
        snprintf(browser.campaigns[i].title,64,"Loaded campaign %u",i+1);
        snprintf(browser.arenas[i].title,64,"Loaded arena %u",i+1);
        browser.arenas[i].player_limit=16;
        catalog.campaigns[i]=browser.campaigns[i];
    }
    for(unsigned i=0;i<16;++i){
        snprintf(browser.campaigns[0].levels[i],64,"Loaded level %u",i+1);
        snprintf(catalog.campaigns[0].levels[i],64,"Co-op level %u",i+1);
    }
    m->mods=&browser;m->coop_catalog=&catalog;m->custom_campaign=m->net_campaign_choice=0;
    m->completed_levels=0xfff; /* Full base list; sparse unlocks are checked below. */
    m->fading=m->fade_volume=0;m->logo_y=-64;
    SsaCoopSetup saved=m->coop;unsigned oldmap=m->multiplayer.map,oldarena=m->net_arena_choice;
    for(unsigned p=0;p<sizeof pages/sizeof pages[0];++p)for(unsigned s=0;s<sizeof sizes/sizeof sizes[0];++s){
        unsigned page_id=pages[p],n=sizes[s];
        if(page_id==SSA_MENU_MODS && n>SSA_MOD_BROWSER_MODS)continue;
        if((page_id==SSA_MENU_CUSTOM_LEVELS || page_id==SSA_MENU_COOP_LEVELS) && n>16)continue;
        if(page_id==SSA_MENU_LEVEL_SELECT && n!=12)continue;
        if((page_id==SSA_MENU_HOST_MAPS && n<4) || (page_id==SSA_MENU_ARENAS && !n))continue;
        browser.mod_count=page_id==SSA_MENU_MODS?n:1;
        browser.campaign_count=catalog.count=n;
        browser.campaigns[0].count=catalog.campaigns[0].count=n;
        if(page_id==SSA_MENU_CUSTOM_LEVELS || page_id==SSA_MENU_COOP_LEVELS)browser.campaign_count=catalog.count=1;
        browser.arena_count=page_id==SSA_MENU_HOST_MAPS?n-4:page_id==SSA_MENU_ARENAS?n-1:0;
        m->page=m->draw_page=page_id;m->selection=n?n-1:0;m->level_scroll=0;
        /* Drawing may derive the visible last page, but must not commit UI
         * navigation. A later input update owns the same normalization. */
        unsigned selection=m->selection;static uint16_t repeated[38400];
        CHECK(ssa_menu_draw(m,pixels+1,38400)==1);
        unsigned clear_bottom=1;
        for(unsigned pixel=152*240;pixel<160*240;++pixel)
            if(pixels[1+pixel]!=m->canvas.palette[m->canvas.background[pixel]])clear_bottom=0;
        CHECK(clear_bottom); /* The last tile is background only, even with a footer. */
        CHECK(m->selection==selection && !m->level_scroll && m->page==page_id && m->draw_page==page_id);
        memcpy(repeated,pixels+1,sizeof repeated);CHECK(ssa_menu_draw(m,pixels+1,38400)==1);
        CHECK(!memcmp(repeated,pixels+1,sizeof repeated) && !m->level_scroll && m->selection==selection);
        step(m,0);CHECK(m->level_scroll==(n>7?n-7:0));
        m->selection=m->level_scroll=0;step(m,0);
        CHECK(!ssa_menu_pointer(m,228,16,1)); /* No horizontal paging arrows. */
        if(n>7)CHECK(pixels[1+32*240+224]==0x4210 && pixels[1+143*240+231]==0x4210);
        else{unsigned edges=0;for(unsigned y=32;y<144;++y)edges+=pixels[1+y*240+224]==0x4210;
            CHECK(edges<112);unsigned selected=m->selection;
            CHECK(!ssa_menu_pointer(m,230,122,1) && m->selection==selected && !m->level_scroll);}
        if(!n){CHECK(ssa_menu_scroll(m,100) && !m->selection && !m->level_scroll);
            CHECK(!ssa_menu_pointer(m,230,122,1));step(m,SSA_MENU_CONFIRM);CHECK(m->page==page_id);continue;}
        if(n>=7){
            CHECK(!ssa_menu_pointer(m,120,132,0) && m->selection==6 && !m->level_scroll);
            m->selection=0;step(m,0);
        }
        for(unsigned row=1;row<n;++row){step(m,SSA_MENU_DOWN);CHECK(m->selection==row);
            if(row==7)CHECK(m->level_scroll==1); /* First scroll advances one row, not seven. */
        }
        step(m,SSA_MENU_DOWN);CHECK(m->selection==n-1);
        if(n>7){
            CHECK(pixels[1+32*240+228]==0x1084 && pixels[1+143*240+228]==0x03e0);
            CHECK(!ssa_menu_pointer(m,230,32,1));step(m,0);CHECK(!m->level_scroll && m->selection==6);
            CHECK(pixels[1+32*240+228]==0x03e0 && pixels[1+143*240+228]==0x1084);
            CHECK(!ssa_menu_pointer(m,120,36,0) && !m->selection && !m->level_scroll);
            CHECK(ssa_menu_scroll(m,1));step(m,0);CHECK(m->level_scroll==1 && m->selection==1);
            CHECK(ssa_menu_scroll(m,2147483647));step(m,0);CHECK(m->level_scroll==n-7);
            CHECK(ssa_menu_scroll(m,(-2147483647-1)));step(m,0);CHECK(!m->level_scroll);
            CHECK(!ssa_menu_pointer(m,230,143,1));step(m,0);CHECK(m->level_scroll==n-7 && m->page==page_id);
            CHECK(ssa_menu_pointer(m,120,36,0)==0 && m->selection==n-7);
        }else CHECK(!m->level_scroll);
        CHECK(!memcmp(&saved,&m->coop,sizeof saved) && oldmap==m->multiplayer.map && oldarena==m->net_arena_choice);
    }
    /* Scrollbar clicks browse without toggling mods or issuing reorder actions. */
    browser.mod_count=8;m->page=m->draw_page=SSA_MENU_MODS;m->selection=m->level_scroll=0;
    unsigned enabled=browser.mods[6].enabled;m->mod_move=0;
    CHECK(!ssa_menu_pointer(m,230,143,1));step(m,0);
    CHECK(!m->mod_move && !m->mod_changed && browser.mods[6].enabled==enabled);
    m->selection=m->level_scroll=0;step(m,ssa_menu_pointer(m,210,132,1));
    CHECK(m->selection==6 && m->mod_changed==7 && browser.mods[6].enabled==!enabled);
    step(m,ssa_menu_pointer(m,194,132,1));CHECK(m->selection==6 && m->mod_move==-1);m->mod_move=0;
    step(m,ssa_menu_pointer(m,202,132,1));CHECK(m->selection==6 && m->mod_move==1);m->mod_move=0;
    browser.mods[6].available=0;step(m,SSA_MENU_CONFIRM);
    CHECK(!m->mod_changed && browser.mods[6].enabled==!enabled);browser.mods[6].available=1;
    m->selection=7;m->level_scroll=1;browser.mod_count=1;step(m,0);CHECK(!m->selection && !m->level_scroll);
    browser.mod_count=0;step(m,0);CHECK(!m->selection && !m->level_scroll);
    browser.mod_count=1;
    /* A live catalog shrink must not leave an out-of-range selection. */
    m->page=m->draw_page=SSA_MENU_CUSTOM_CAMPAIGNS;m->selection=63;m->level_scroll=58;
    browser.campaign_count=1;CHECK(ssa_menu_scroll(m,1) && !m->selection && !m->level_scroll);step(m,0);
    browser.campaign_count=0;CHECK(ssa_menu_scroll(m,-1) && !m->selection && !m->level_scroll);step(m,0);
    /* Wheel/scrollbar browsing does not bypass custom campaign unlocks. */
    browser.campaign_count=1;browser.campaigns[0].count=12;browser.campaigns[0].completed=0;
    m->page=m->draw_page=SSA_MENU_CUSTOM_LEVELS;m->selection=m->level_scroll=0;
    CHECK(ssa_menu_scroll(m,6) && m->level_scroll==5 && m->selection==5);
    step(m,SSA_MENU_DOWN);CHECK(m->selection==6);
    step(m,SSA_MENU_CONFIRM);CHECK(!m->custom_start && m->page==SSA_MENU_CUSTOM_LEVELS);
    browser.campaigns[0].completed=1u<<5;step(m,SSA_MENU_CONFIRM);CHECK(m->custom_start && m->custom_level==6);
    /* Base campaign hides locked rows, even with gaps in saved progress.
     * Custom campaigns above deliberately retain their visible locked rows. */
    static const unsigned masks[]={0,1,1u<<5,0x555,0x7ff};
    for(unsigned mask=0;mask<sizeof masks/sizeof masks[0];++mask){
        unsigned levels[12],n=0;
        for(unsigned level=0;level<12;++level)if(!level || (masks[mask]&(1u<<(level-1))))levels[n++]=level;
        m->completed_levels=masks[mask];m->page=m->draw_page=SSA_MENU_LEVEL_SELECT;
        m->selection=m->level_scroll=0;m->selecting_level=1;m->custom_difficulty=0;m->level_limit=12;
        step(m,0);
        for(unsigned row=0;row<n;++row){
            CHECK(m->selection==row && m->level_scroll==(row<7?0:row-6));
            CHECK(ssa_menu_pointer(m,120,32+(int)(row-m->level_scroll)*16+4,1)==SSA_MENU_CONFIRM);
            step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_DIFFICULTY && m->level==levels[row]);
            step(m,SSA_MENU_BACK);CHECK(m->page==SSA_MENU_LEVEL_SELECT && m->selection==row);
            step(m,SSA_MENU_DOWN);
        }
        CHECK(m->selection==n-1);
        CHECK(ssa_menu_scroll(m,100));step(m,0);CHECK(m->level_scroll==(n>7?n-7:0));
        if(n<7)CHECK(!ssa_menu_pointer(m,120,32+(int)n*16+4,1));
        if(n<=7)CHECK(!ssa_menu_pointer(m,230,122,1) && !m->level_scroll);
        /* Clearing progress while this page is open clamps the visible row. */
        m->completed_levels=0;step(m,0);CHECK(!m->selection && !m->level_scroll);
        step(m,SSA_MENU_RIGHT);CHECK(!m->selection && !m->level_scroll);
        step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_DIFFICULTY && !m->level);
    }
    m->page=m->draw_page=SSA_MENU_GRAPHICS;CHECK(!ssa_menu_scroll(m,1));
    m->mods=NULL;m->coop_catalog=NULL;
    puts("PASS scrolling indexes: eight pages, empty/short/full catalogs, row navigation, proportional bars, track clicks, wheel bounds, locks, mod toggles/reordering and unchanged committed choices");
}
