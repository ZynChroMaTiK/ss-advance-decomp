/* Stable row identities serve drawing, hit testing, editing and activation.
 * Row order is presentation only; it never identifies a field or rule bit. */
typedef enum MultiplayerItem {
    MP_NONE,MP_JOIN,MP_HOST,MP_PLAYER,MP_ARENAS,MP_DEATHMATCH,MP_COOP,
    MP_DM_MAP,MP_DM_MIN,MP_DM_MAX,MP_KILLS,MP_DM_PORT,
    MP_COOP_MAP,MP_COOP_MIN,MP_COOP_MAX,MP_COOP_PORT,
    MP_ADDRESS,MP_NAME,MP_COLOR,MP_SETTINGS,MP_CREATE,MP_CONNECT,
    MP_VERTICAL,MP_THIRDPERSON,MP_JUMP,MP_ENHANCED,MP_FRIENDLY,
    MP_CONTENT,MP_START,MP_CANCEL,MP_DIFFICULTY,MP_ENEMY_BALANCE
} MultiplayerItem;
typedef enum MultiplayerRowKind {MP_BUTTON,MP_NUMBER,MP_TEXT,MP_MAP,MP_COLOR_VALUE,MP_RULE,MP_CHOICE} MultiplayerRowKind;
typedef struct MultiplayerRow {
    MultiplayerItem id;MultiplayerRowKind kind;int top;const char *label;
    unsigned font,minimum,maximum,target,mask;
} MultiplayerRow;
typedef struct MultiplayerPage {
    unsigned id;const char *title;const MultiplayerRow *rows;unsigned count,back;
    int title_top;unsigned button_font,hit_height,centered;
} MultiplayerPage;
#define MP_BUTTON_ROW(id,y,label,target) {id,MP_BUTTON,y,label,0,0,0,target,0}
#define MP_NUMBER_ROW(id,y,label,max) {id,MP_NUMBER,y,label,1,1,max,0,0}
#define MP_VALUE_ROW(id,kind,y,label,font) {id,kind,y,label,font,0,0,0,0}
#define MP_RULE_ROW(id,y,label,mask) {id,MP_RULE,y,label,1,0,0,0,mask}
static const MultiplayerRow multiplayer_main_rows[]={
    MP_BUTTON_ROW(MP_JOIN,40,"Join",SSA_MENU_JOIN),MP_BUTTON_ROW(MP_HOST,56,"Host",SSA_MENU_HOST_MODE),
    MP_BUTTON_ROW(MP_PLAYER,80,"Player config",SSA_MENU_PLAYER),MP_BUTTON_ROW(MP_ARENAS,96,"Arena selection",SSA_MENU_ARENAS)
};
static const MultiplayerRow multiplayer_mode_rows[]={
    MP_BUTTON_ROW(MP_DEATHMATCH,56,"Deathmatch",SSA_MENU_HOST),MP_BUTTON_ROW(MP_COOP,80,"Co-op",SSA_MENU_COOP)
};
static const MultiplayerRow multiplayer_host_rows[]={
    MP_VALUE_ROW(MP_DM_MAP,MP_MAP,32,"Map",1),MP_NUMBER_ROW(MP_DM_MIN,56,"Min players",0),
    MP_NUMBER_ROW(MP_DM_MAX,72,"Max players",16),MP_NUMBER_ROW(MP_KILLS,88,"Kill limit",100),
    MP_VALUE_ROW(MP_DM_PORT,MP_TEXT,104,"UDP port",1),
    MP_BUTTON_ROW(MP_SETTINGS,120,"Settings",SSA_MENU_HOST_SETTINGS),MP_BUTTON_ROW(MP_CREATE,136,"Create lobby",0)
};
static const MultiplayerRow multiplayer_coop_rows[]={
    MP_VALUE_ROW(MP_COOP_MAP,MP_MAP,32,"Map",1),MP_NUMBER_ROW(MP_COOP_MIN,56,"Min players",0),
    MP_NUMBER_ROW(MP_COOP_MAX,72,"Max players",16),MP_VALUE_ROW(MP_COOP_PORT,MP_TEXT,88,"UDP port",1),
    MP_BUTTON_ROW(MP_SETTINGS,104,"Settings",SSA_MENU_COOP_SETTINGS),MP_BUTTON_ROW(MP_CREATE,120,"Create lobby",0)
};
static const MultiplayerRow multiplayer_join_rows[]={
    MP_VALUE_ROW(MP_ADDRESS,MP_TEXT,40,"Address",1),MP_VALUE_ROW(MP_DM_PORT,MP_TEXT,80,"UDP port",1),
    MP_BUTTON_ROW(MP_CONNECT,120,"Connect",0)
};
static const MultiplayerRow multiplayer_player_rows[]={
    MP_VALUE_ROW(MP_NAME,MP_TEXT,48,"Username",1),{MP_COLOR,MP_COLOR_VALUE,80,"Appearance",1,0,15,0,0}
};
#define MP_COMMON_RULE_ROWS(y) \
    MP_RULE_ROW(MP_ENHANCED,y,"Weapons",SSA_ARENA_ENHANCED_WEAPONS), \
    MP_RULE_ROW(MP_VERTICAL,y+16,"Vertical aim",SSA_ARENA_VERTICAL_AIM), \
    MP_RULE_ROW(MP_JUMP,y+32,"Jump",SSA_ARENA_JUMP), \
    MP_RULE_ROW(MP_THIRDPERSON,y+48,"Third-person",SSA_ARENA_THIRDPERSON)
static const MultiplayerRow multiplayer_rule_rows[]={MP_COMMON_RULE_ROWS(40)};
static const MultiplayerRow multiplayer_coop_rule_rows[]={
    {MP_DIFFICULTY,MP_CHOICE,40,"Difficulty",1,0,2,0,0},
    MP_RULE_ROW(MP_FRIENDLY,56,"Friendly fire",0),MP_COMMON_RULE_ROWS(72),
    MP_RULE_ROW(MP_ENEMY_BALANCE,136,"Gameplay",SSA_COOP_ALTERNATE_BALANCE)};
static const MultiplayerRow multiplayer_lobby_rows[]={
    MP_BUTTON_ROW(MP_START,128,"Start game",0),MP_BUTTON_ROW(MP_CANCEL,144,"Cancel",0)
};
static const MultiplayerRow multiplayer_coop_lobby_rows[]={
    MP_BUTTON_ROW(MP_CONTENT,120,"Campaign ready",0),MP_BUTTON_ROW(MP_START,128,"Start game",0),MP_BUTTON_ROW(MP_CANCEL,144,"Cancel",0)
};
#define MP_PAGE(id,title,rows,back,y,font,height,center) {id,title,rows,sizeof rows/sizeof *rows,back,y,font,height,center}
static const MultiplayerPage multiplayer_pages[]={
    MP_PAGE(SSA_MENU_MULTIPLAYER,"Multiplayer",multiplayer_main_rows,SSA_MENU_MAIN,8,0,16,1),
    MP_PAGE(SSA_MENU_HOST_MODE,"Host game",multiplayer_mode_rows,SSA_MENU_MULTIPLAYER,8,0,16,1),
    MP_PAGE(SSA_MENU_HOST,"Host deathmatch",multiplayer_host_rows,SSA_MENU_HOST_MODE,8,0,16,0),
    MP_PAGE(SSA_MENU_COOP,"Host co-op",multiplayer_coop_rows,SSA_MENU_HOST_MODE,8,0,16,0),
    MP_PAGE(SSA_MENU_JOIN,"Join game",multiplayer_join_rows,SSA_MENU_MULTIPLAYER,8,0,16,0),
    MP_PAGE(SSA_MENU_PLAYER,"Player config",multiplayer_player_rows,SSA_MENU_MULTIPLAYER,8,0,16,0),
    MP_PAGE(SSA_MENU_HOST_SETTINGS,"Game settings",multiplayer_rule_rows,SSA_MENU_HOST,8,0,16,0),
    MP_PAGE(SSA_MENU_COOP_SETTINGS,"Game settings",multiplayer_coop_rule_rows,SSA_MENU_COOP,8,0,16,0),
    MP_PAGE(SSA_MENU_LOBBY,"Multiplayer lobby",multiplayer_lobby_rows,0,8,1,12,0),
    MP_PAGE(SSA_MENU_COOP_LOBBY,"Co-op lobby",multiplayer_coop_lobby_rows,0,8,1,8,0)
};
#undef MP_PAGE
#undef MP_COMMON_RULE_ROWS
#undef MP_RULE_ROW
#undef MP_VALUE_ROW
#undef MP_NUMBER_ROW
#undef MP_BUTTON_ROW
static const MultiplayerPage *multiplayer_page_rows(unsigned p){
    for(unsigned i=0;i<sizeof multiplayer_pages/sizeof *multiplayer_pages;++i)
        if(multiplayer_pages[i].id==p)return &multiplayer_pages[i];
    return NULL;
}
static unsigned multiplayer_rows(const SsaMenu *m,unsigned p){
    const MultiplayerPage *page=multiplayer_page_rows(p);if(!page)return 0;
    return page->count-(p==SSA_MENU_MULTIPLAYER && !(m->mods && (m->mods->arena_count || m->net_arena_choice)));
}
/* Center the button group in the body below the fixed title. The optional
 * Arena entry participates in the height; pointer and drawing use this origin. */
static int multiplayer_row_top(const SsaMenu *m,unsigned page,unsigned row){
    const MultiplayerPage *layout=multiplayer_page_rows(page);
    if(page==SSA_MENU_MULTIPLAYER || page==SSA_MENU_HOST_MODE){
        unsigned n=multiplayer_rows(m,page);int height=(int)n*24-8;
        return ((32+(112-height)/2+4)/8)*8+(int)row*24;
    }
    return layout->rows[row].top;
}
static unsigned multiplayer_hit_height(unsigned page,const MultiplayerRow *row){
    if(page==SSA_MENU_JOIN)return row->kind==MP_TEXT?24:16;
    return multiplayer_page_rows(page)->hit_height;
}
static const MultiplayerRow *multiplayer_row(unsigned p,unsigned row){
    const MultiplayerPage *page=multiplayer_page_rows(p);
    return page && row<page->count?&page->rows[row]:NULL;
}
static unsigned multiplayer_item_row(unsigned p,unsigned id){
    const MultiplayerPage *page=multiplayer_page_rows(p);
    if(page)for(unsigned i=0;i<page->count;++i)if((unsigned)page->rows[i].id==id)return i;
    return 0;
}
static unsigned *multiplayer_row_number(SsaMenu *m,const MultiplayerRow *row){
    if(!row)return NULL;
    switch(row->id){
    case MP_DM_MIN:return &m->multiplayer.min_players;case MP_DM_MAX:return &m->multiplayer.players;
    case MP_KILLS:return &m->multiplayer.kills;
    case MP_COOP_MIN:return &m->coop.min_players;case MP_COOP_MAX:return &m->coop.players;
    case MP_DIFFICULTY:return &m->coop.difficulty;
    default:return NULL;
    }
}
static unsigned multiplayer_color_count(const SsaMenu *m){
    return SSA_PLAYER_SHIRTLESS+ssa_achievement_shirtless_unlocked(m->achievements);
}
static unsigned multiplayer_maximum(const SsaMenu *m,const MultiplayerRow *row){
    if(row->id==MP_COLOR)return multiplayer_color_count(m)-1;
    return row->id==MP_DIFFICULTY?coop_difficulty_count(m)-1:row->id==MP_DM_MIN?m->multiplayer.players:row->id==MP_COOP_MIN?m->coop.players:row->maximum;
}
static void multiplayer_clamp_players(SsaMenu *m){
    if(m->coop.min_players>m->coop.players)m->coop.min_players=m->coop.players;
    if(m->multiplayer.min_players>m->multiplayer.players)m->multiplayer.min_players=m->multiplayer.players;
}
static char *multiplayer_row_field(SsaMenu *m,const MultiplayerRow *row,size_t *capacity){
    if(!row)return NULL;
    if(row->kind==MP_NUMBER){*capacity=sizeof m->net_number;return m->net_number;}
    switch(row->id){
    case MP_DM_PORT:*capacity=sizeof m->multiplayer.port;return m->multiplayer.port;
    case MP_COOP_PORT:*capacity=sizeof m->coop.port;return m->coop.port;
    case MP_ADDRESS:*capacity=sizeof m->multiplayer.address;return m->multiplayer.address;
    case MP_NAME:*capacity=sizeof m->multiplayer.name;return m->multiplayer.name;
    default:return NULL;
    }
}
static unsigned multiplayer_disabled(const SsaMenu *m,const MultiplayerRow *row){
    return row->id==MP_CONTENT || (row->id==MP_START && (!m->net_host || !m->net_can_start));
}
static unsigned *multiplayer_rule_value(SsaMenu *m,unsigned p,const MultiplayerRow *row){
    return row->id==MP_FRIENDLY?&m->coop.friendly_fire:p==SSA_MENU_COOP_SETTINGS?&m->coop.rules:&m->multiplayer.rules;
}
static unsigned multiplayer_rule_mask(const MultiplayerRow *row){return row->id==MP_FRIENDLY?1:row->mask;}
