static void difficulty_menus(SsaMenu *m,const uint8_t *rom){
    memset(m,0,sizeof *m);CHECK(ssa_menu_init(m,rom,0x800000,0)==1);
    m->page=m->draw_page=SSA_MENU_DIFFICULTY;m->fading=m->fade_volume=0;m->settings.alternate_balance=1;
    for(unsigned i=0;i<7;++i)step(m,SSA_MENU_DOWN);CHECK(m->selection==4);
    CHECK(!ssa_menu_pointer(m,120,150,1) && m->selection==4);
    m->mental_unlocked=1;step(m,SSA_MENU_DOWN);CHECK(m->selection==5);
    uint16_t *visible=malloc(38400*2);CHECK(visible);m->draw_counter=0;CHECK(ssa_menu_draw(m,visible,38400)==1);
    m->draw_counter=32;CHECK(ssa_menu_draw(m,pixels+1,38400)==1 && memcmp(visible,pixels+1,38400*2));
    CHECK(ssa_menu_pointer(m,120,150,1)==SSA_MENU_CONFIRM && m->selection==5);
    CHECK(ssa_menu_step(m,SSA_MENU_CONFIRM)==1 && m->difficulty==5 && m->leaving);
    m->page=m->draw_page=SSA_MENU_COOP_SETTINGS;m->leaving=m->done=m->fading=m->fade_volume=0;m->coop.rules=16;m->coop.difficulty=4;m->selection=0;
    SsaCoopCatalog *catalog=calloc(1,sizeof *catalog);CHECK(catalog);catalog->count=2;m->coop_catalog=catalog;
    step(m,SSA_MENU_RIGHT);CHECK(m->coop.difficulty==0);catalog->campaigns[0].mental_unlocked=1;
    m->coop.difficulty=4;step(m,SSA_MENU_RIGHT);CHECK(m->coop.difficulty==5);
    m->draw_counter=0;CHECK(ssa_menu_draw(m,visible,38400)==1);m->draw_counter=32;CHECK(ssa_menu_draw(m,pixels+1,38400)==1 && memcmp(visible,pixels+1,38400*2));
    m->coop.campaign=1;step(m,0);CHECK(m->coop.difficulty==4);
    m->coop.join=1;m->coop.difficulty=5;step(m,SSA_MENU_RIGHT);CHECK(m->coop.difficulty==5);m->coop.join=0;step(m,0);CHECK(m->coop.difficulty==4);
    m->selection=6;step(m,SSA_MENU_RIGHT);CHECK(!(m->coop.rules&16) && m->coop.difficulty==2);
    step(m,SSA_MENU_RIGHT);CHECK((m->coop.rules&16) && m->coop.difficulty==4);
    SsaModBrowser *mods=calloc(1,sizeof *mods);CHECK(mods);mods->campaign_count=2;mods->campaigns[0].count=mods->campaigns[1].count=1;
    m->mods=mods;m->custom_difficulty=1;m->custom_campaign=0;m->page=m->draw_page=SSA_MENU_DIFFICULTY;m->selection=4;
    step(m,SSA_MENU_DOWN);CHECK(m->selection==4);mods->campaigns[0].mental_unlocked=1;step(m,SSA_MENU_DOWN);CHECK(m->selection==5);
    m->custom_campaign=1;step(m,0);CHECK(m->selection==4);m->settings.alternate_balance=0;step(m,0);CHECK(m->selection==2);
    free(visible);free(catalog);free(mods);m->mods=NULL;m->coop_catalog=NULL;
}
