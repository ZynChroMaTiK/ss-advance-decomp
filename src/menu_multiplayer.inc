/* Native multiplayer pages share stable row metadata. */
#include "menu_multiplayer_rows.inc"
static void coop_choice(SsaMenu *m){
    SsaCoopSetup *c=&m->coop;
    if(c->players<1 || c->players>16)c->players=2;
    if(c->min_players<1)c->min_players=1;
    if(c->min_players>c->players)c->min_players=c->players;
    if(!m->coop_catalog || !m->coop_catalog->count){c->maps=0;c->title[0]=0;return;}
    if(c->campaign>=m->coop_catalog->count)c->campaign=0;
    const SsaBrowserCampaign *campaign=&m->coop_catalog->campaigns[c->campaign];
    c->maps=campaign->count;if(c->map>=c->maps)c->map=0;
    snprintf(c->title,sizeof c->title,"%s",campaign->title);
}
#include "menu_host_lists.inc"
static void multiplayer_commit(SsaMenu *m){
    const MultiplayerRow *row=multiplayer_row(m->net_edit_page,multiplayer_item_row(m->net_edit_page,m->net_edit_field));
    unsigned *number=multiplayer_row_number(m,row),value=0;
    if(!m->net_typed || !row || (unsigned)row->id!=m->net_edit_field || !number)return;
    unsigned max=multiplayer_maximum(m,row);
    for(const char *p=m->net_number;*p;++p)value=value*10+(unsigned)(*p-'0');
    *number=value<row->minimum?row->minimum:value>max?max:value;
    multiplayer_clamp_players(m);
    snprintf(m->net_number,sizeof m->net_number,"%u",*number);m->net_cursor=(uint8_t)strlen(m->net_number);m->net_typed=0;
}
static char *multiplayer_field(SsaMenu *m,size_t *capacity){
    return multiplayer_row_field(m,multiplayer_row(m->page,m->selection),capacity);
}
static void multiplayer_edit(SsaMenu *m){
    const MultiplayerRow *row=multiplayer_row(m->page,m->selection);unsigned id=row?row->id:MP_NONE;
    if(m->page!=m->net_edit_page || id!=m->net_edit_field){size_t cap;char *s;unsigned *number;
        multiplayer_commit(m);number=multiplayer_row_number(m,row);
        if(number)snprintf(m->net_number,sizeof m->net_number,"%u",*number);
        s=multiplayer_row_field(m,row,&cap);m->net_edit_page=m->page;m->net_edit_field=id;
        m->net_typed=0;m->net_cursor=s?(uint8_t)strlen(s):0;
    }
}
static int multiplayer_text(SsaMenu *m,unsigned c){size_t cap,n;char *s;
    multiplayer_edit(m);s=multiplayer_field(m,&cap);if(!s)return 0;
    const MultiplayerRow *row=multiplayer_row(m->page,m->selection);
    if(c!=8 && c!=127 && (c<32 || c>126))return 0;
    if(row->id!=MP_NAME && c!=8 && c!=127 && !(c>='0' && c<='9') && !(c=='.' && row->id==MP_ADDRESS))return 0;
    if(m->page==SSA_MENU_COOP)m->net_status[0]=0;
    if(!m->net_typed && c!=8 && c!=127){s[0]=0;m->net_cursor=0;}m->net_typed=1;n=strlen(s);
    if(m->net_cursor>n)m->net_cursor=(uint8_t)n;
    if(c==8){if(!m->net_cursor)return 0;--m->net_cursor;memmove(s+m->net_cursor,s+m->net_cursor+1,n-m->net_cursor);return 1;}
    if(c==127){if(m->net_cursor==n)return 0;memmove(s+m->net_cursor,s+m->net_cursor+1,n-m->net_cursor);return 1;}
    if(n+1>=cap)return 0;
    memmove(s+m->net_cursor+1,s+m->net_cursor,n-m->net_cursor+1);s[m->net_cursor++]=(char)c;return 1;
}
static unsigned multiplayer_pointer(SsaMenu *m,int x,int y,unsigned click){
    if(host_list_page(m->page))return click==2?0:host_list_pointer(m,x,y,click);
    const MultiplayerPage *layout=multiplayer_page_rows(m->page);unsigned n=multiplayer_rows(m,m->page);
    if(!layout || x<24 || x>=216)return 0;
    if(m->page==SSA_MENU_PLAYER && y>=104 && y<148){unsigned col=(unsigned)(x-24)/24,r=(unsigned)(y-104)/16,color=r*8+col;
        if(col<8 && color<multiplayer_color_count(m) && ((y-104)%16)<12){m->selection=multiplayer_item_row(m->page,MP_COLOR);if(click==1){m->multiplayer.color=color;command(m,12);}return 0;}}
    for(unsigned i=0;i<n;++i){const MultiplayerRow *row=&layout->rows[i];
        int top=multiplayer_row_top(m,m->page,i);
        if(y>=top && y<top+(int)multiplayer_hit_height(m->page,row)){
            if(multiplayer_disabled(m,row))return 0;
            size_t cap;m->selection=i;multiplayer_edit(m);
            if(click==2)return row->kind==MP_NUMBER || row->kind==MP_RULE || row->kind==MP_CHOICE || row->kind==MP_COLOR_VALUE?SSA_MENU_LEFT:0;
            return click && !multiplayer_row_field(m,row,&cap)?SSA_MENU_CONFIRM:0;
        }
    }
    return 0;
}
static void multiplayer_adjust(SsaMenu *m,const MultiplayerRow *row,unsigned backwards){
    unsigned *value=multiplayer_row_number(m,row),min=row->minimum,max=multiplayer_maximum(m,row);
    if(row->id==MP_COLOR)value=&m->multiplayer.color;
    if(!value)return;
    *value=backwards?(*value>min?*value-1:max):(*value<max?*value+1:min);
    multiplayer_clamp_players(m);
    if(row->kind==MP_NUMBER){snprintf(m->net_number,sizeof m->net_number,"%u",*value);m->net_cursor=(uint8_t)strlen(m->net_number);}
}
static void multiplayer_open_map(SsaMenu *m,const MultiplayerRow *row){
    if(row->id==MP_COOP_MAP){page(m,SSA_MENU_COOP_CAMPAIGNS);m->selection=m->coop.campaign;}
    else{page(m,SSA_MENU_HOST_MAPS);m->selection=host_map_row(m);}
}
static void multiplayer_step(SsaMenu *m,unsigned input){
    unsigned p=m->page,n=multiplayer_rows(m,p);size_t cap;char *field;
    if(host_list_page(p)){host_list_step(m,input);return;}
    const MultiplayerPage *layout=multiplayer_page_rows(p);if(!layout || !n)return;
    if(m->selection>=n)m->selection=n-1;
    move(m,input,n-1);multiplayer_edit(m);field=multiplayer_field(m,&cap);
    const MultiplayerRow *row=&layout->rows[m->selection];
    if(input&(SSA_MENU_BACK|SSA_MENU_CONFIRM))multiplayer_commit(m);
    if(input&SSA_MENU_BACK){
        if(p==SSA_MENU_LOBBY || p==SSA_MENU_COOP_LOBBY)m->net_action=SSA_MENU_NET_CANCEL;
        else{page(m,layout->back);
            if(p==SSA_MENU_HOST_SETTINGS || p==SSA_MENU_COOP_SETTINGS)m->selection=multiplayer_item_row(m->page,MP_SETTINGS);}
        command(m,16);return;
    }
    if(p==SSA_MENU_COOP_SETTINGS && m->coop.join)return;
    if(field && (row->kind!=MP_NUMBER || m->net_typed) && (input&(SSA_MENU_LEFT|SSA_MENU_RIGHT))){m->net_typed=1;
        if((input&SSA_MENU_LEFT) && m->net_cursor)--m->net_cursor;
        if((input&SSA_MENU_RIGHT) && m->net_cursor<strlen(field))++m->net_cursor;
        return;
    }
    if(input&(SSA_MENU_LEFT|SSA_MENU_RIGHT|SSA_MENU_CONFIRM)){unsigned backwards=(input&SSA_MENU_LEFT)!=0;
        if(p==SSA_MENU_COOP){
            coop_choice(m);m->net_status[0]=0;
            if(row->kind==MP_NUMBER && !(input&SSA_MENU_CONFIRM))multiplayer_adjust(m,row,backwards);
            else if(input&SSA_MENU_CONFIRM){
                if(row->kind==MP_MAP)multiplayer_open_map(m,row);
                else if(row->target)page(m,row->target);
                else if(row->id==MP_CREATE)m->net_action=SSA_MENU_COOP_READY;
                else ++m->selection;
            }
            command(m,12);return;
        }
        if(row->kind==MP_MAP){if(input&SSA_MENU_CONFIRM){multiplayer_open_map(m,row);command(m,13);}return;}
        if(row->kind==MP_RULE){*multiplayer_rule_value(m,p,row)^=multiplayer_rule_mask(row);
            if(row->id==MP_ENEMY_BALANCE)m->coop.difficulty=(m->coop.rules&SSA_COOP_ALTERNATE_BALANCE)?ssa_balance_from_base(m->coop.difficulty):ssa_balance_base(SSA_ENEMY_BALANCE_SE1,m->coop.difficulty);
            command(m,12);return;}
        if((row->kind==MP_NUMBER && !(input&SSA_MENU_CONFIRM)) || row->kind==MP_COLOR_VALUE || row->kind==MP_CHOICE){
            multiplayer_adjust(m,row,backwards);command(m,12);return;
        }
    }
    if(!(input&SSA_MENU_CONFIRM))return;
    command(m,13);
    if(row->target){
        if(row->id==MP_COOP){memcpy(m->coop.port,m->multiplayer.port,sizeof m->coop.port);m->coop.join=0;coop_choice(m);}
        page(m,row->target);
        if(p==SSA_MENU_MULTIPLAYER || p==SSA_MENU_HOST_MODE)m->net_status[0]=0;
        return;
    }
    if(field){++m->selection;return;}
    if(row->id==MP_CANCEL){m->net_action=SSA_MENU_NET_CANCEL;return;}
    if(row->id==MP_START){if(!multiplayer_disabled(m,row))m->net_action=SSA_MENU_NET_START;return;}
    if(row->id==MP_CREATE || row->id==MP_CONNECT){
        unsigned host=row->id==MP_CREATE;
        if(!(host?ssa_multiplayer_host_valid(&m->multiplayer):ssa_multiplayer_valid(&m->multiplayer))){
            snprintf(m->net_status,sizeof m->net_status,"%s",host?"Check player limits and UDP port.":"Enter a valid IPv4 address and UDP port.");command(m,17);return;
        }
        m->net_action=host?SSA_MENU_NET_HOST:SSA_MENU_NET_JOIN;
    }
}
/* Settings-aligned columns. Editable values scroll within the right column,
 * keeping the insertion point visible without shrinking the original font. */
static int multiplayer_value(SsaMenu *m,uint16_t *out,size_t pixels,const char *value,
                             int y,unsigned palette,unsigned font,unsigned editable){
    unsigned centered=m->draw_page==SSA_MENU_JOIN,limit=centered?192:80;
    char shown[SSA_PLAYER_NAME_BYTES];size_t length=strlen(value),start=0,end=length,cursor=length;

    if(editable && m->net_cursor<cursor)cursor=m->net_cursor;
    if(editable){
        while(start<cursor){size_t n=cursor-start;memcpy(shown,value+start,n);shown[n]=0;
            if(ssa_map_view_text_width(&m->canvas,shown,font)<=limit-4)break;
            ++start;}
    }
    while(end>start){size_t n=end-start;if(n>=sizeof shown){--end;continue;}
        memcpy(shown,value+start,n);shown[n]=0;
        if(ssa_map_view_text_width(&m->canvas,shown,font)<=limit)break;
        --end;}
    memcpy(shown,value+start,end-start);shown[end-start]=0;
    int left=centered?120-(int)(ssa_map_view_text_width(&m->canvas,shown,font)/2):VALUE_LEFT;
    m->canvas.glyph_count=0;(void)ssa_map_view_text_line(&m->canvas,shown,left,y,font,palette);
    if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
    if(editable){int x;size_t n=cursor-start;memcpy(shown,value+start,n);shown[n]=0;
        x=left+(int)ssa_map_view_text_width(&m->canvas,shown,font);
        for(int k=0;k<3 && x+k<224;++k)out[(y+(font?7:15))*240+x+k]=0x7fff;}
    return 1;
}
static int multiplayer_map_value(SsaMenu *m,uint16_t *out,size_t pixels,int y,unsigned palette){
    const char *name=m->net_custom_arena?"Custom arena":ssa_map_view_text(&m->canvas,60+m->multiplayer.map),*space;char first[32];size_t n;
    if(!name)return -1;

    space=strchr(name,' ');n=space?(size_t)(space-name):strlen(name);if(n>=sizeof first)return -1;
    memcpy(first,name,n);first[n]=0;m->canvas.glyph_count=0;
    (void)ssa_map_view_text_line(&m->canvas,first,VALUE_LEFT,y,1,palette);
    if(space)(void)ssa_map_view_text_line(&m->canvas,space+1,VALUE_LEFT,y+8,1,palette);
    return ssa_map_view_overlay(&m->canvas,out,pixels);
}
static int coop_map_value(SsaMenu *m,uint16_t *out,size_t pixels,int y,unsigned palette){
    const SsaCoopSetup *c=&m->coop;
    const SsaBrowserCampaign *campaign=m->coop_catalog && c->campaign<m->coop_catalog->count?&m->coop_catalog->campaigns[c->campaign]:NULL;
    const char *name=campaign && c->map<campaign->count?campaign->levels[c->map]:"Select map";
    /* Use the deathmatch map column and small two-line value font. */
    for(unsigned row=0;row<2 && *name;++row){char line[64];size_t length=strlen(name),fit;
        snprintf(line,sizeof line,"%s",name);fit=strlen(line);
        while(fit && ssa_map_view_text_width(&m->canvas,line,1)>80)line[--fit]=0;
        if(!row && fit<length){size_t word=fit;while(word && name[word]!=' ')--word;if(word)line[fit=word]=0;}
        if(row && fit<length){while(fit){snprintf(line+fit,sizeof line-fit,"...");
                if(ssa_map_view_text_width(&m->canvas,line,1)<=80)break;line[--fit]=0;}}
        m->canvas.glyph_count=0;(void)ssa_map_view_text_line(&m->canvas,line,VALUE_LEFT,y+(int)row*8,1,palette);
        if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
        name+=fit;while(*name==' ')++name;
    }
    return 1;
}
static int multiplayer_draw(SsaMenu *m,uint16_t *out,size_t pixels){unsigned p=m->draw_page,row,n=multiplayer_rows(m,p);char line[96];
    if(host_list_page(p))return host_list_draw(m,out,pixels);
    const MultiplayerPage *layout=multiplayer_page_rows(p);if(!layout)return -1;
    m->canvas.glyph_count=0;
    grid_centered(m,layout->title,layout->title_top,0,3);
    if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
    for(row=0;row<n;++row){const MultiplayerRow *entry=&layout->rows[row];
        if(entry->id==MP_CONTENT && (m->coop_content_ready || m->net_status[0]))continue;
        unsigned pal=m->selection==row?3:4,value_pal=menu_value_palette(m->selection==row);int y=multiplayer_row_top(m,p,row);const char *text=entry->label;
        if(!multiplayer_disabled(m,entry))menu_focus(out,24,y,m->selection==row && !layout->centered && entry->kind!=MP_BUTTON && p!=SSA_MENU_JOIN);
        if(entry->kind==MP_RULE || entry->kind==MP_CHOICE){
            m->canvas.glyph_count=0;menu_text(m,text,PANEL_LEFT,y,1,pal,104);
            const char *value=NULL;unsigned checked=0;
            if(entry->kind==MP_CHOICE){value=(m->coop.rules&SSA_COOP_ALTERNATE_BALANCE)?difficulty_text(m,m->coop.difficulty):ssa_map_view_text(&m->canvas,243+(m->coop.difficulty<3?m->coop.difficulty:1));
                if((m->coop.rules&SSA_COOP_ALTERNATE_BALANCE) && !difficulty_blink(m,m->coop.difficulty))value="";}
            else{unsigned bits=*multiplayer_rule_value(m,p,entry);
                checked=(entry->id==MP_FRIENDLY?bits:(bits&multiplayer_rule_mask(entry)))!=0;
                if(entry->id==MP_ENHANCED)value=checked?"Enhanced":"Original";
                else if(entry->id==MP_ENEMY_BALANCE)value=checked?"Classic":"Original";
            }
            if(value)menu_text(m,value,VALUE_LEFT,y,1,value_pal,80);
            if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
            if(!value)checkbox(out,VALUE_LEFT,y,checked,m->selection==row,0);
            continue;
        }
        if(entry->kind!=MP_BUTTON){
            const char *value=line;size_t capacity;unsigned editable=entry->kind==MP_TEXT || entry->kind==MP_NUMBER;
            if(entry->kind==MP_NUMBER){snprintf(line,sizeof line,"%u",*multiplayer_row_number(m,entry));
                if(p==m->page && row==m->selection && m->net_edit_page==p && m->net_edit_field==(unsigned)entry->id)value=m->net_number;
            }else if(entry->kind==MP_TEXT)value=multiplayer_row_field(m,entry,&capacity);
            else if(entry->kind==MP_COLOR_VALUE)value=ssa_player_color_name(m->multiplayer.color);
            m->canvas.glyph_count=0;
            if(p==SSA_MENU_JOIN)menu_center(m,text,y,entry->font,pal);
            else menu_text(m,text,PANEL_LEFT,y,entry->font,pal,104);
            if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
            if(entry->id==MP_DM_MAP){if(multiplayer_map_value(m,out,pixels,y,value_pal)!=1)return -1;}
            else if(entry->id==MP_COOP_MAP){if(coop_map_value(m,out,pixels,y,value_pal)!=1)return -1;}
            else if(multiplayer_value(m,out,pixels,value,y+(p==SSA_MENU_JOIN?16:0),value_pal,entry->font,editable && p==m->page && row==m->selection)!=1)return -1;
            continue;
        }
        if(entry->id==MP_START && !m->net_host)text="Waiting for host...";
        if(entry->id==MP_CONTENT && !m->coop_content_ready)text="Matching loaded campaign...";
        {unsigned disabled=multiplayer_disabled(m,entry);int result;
            m->canvas.glyph_count=0;
            grid_centered(m,text,y,layout->button_font,pal);
            result=menu_overlay(m,out,pixels,disabled);
            if(result!=1)return -1;
        }
    }
    m->canvas.glyph_count=0;
    if(p==SSA_MENU_LOBBY || p==SSA_MENU_COOP_LOBBY){
        if(p==SSA_MENU_COOP_LOBBY){
            snprintf(line,sizeof line,"Players: %u / %u",m->net_connected,m->coop.players);
        }else if(m->net_host){
            (void)ssa_map_view_text_centered(&m->canvas,m->net_custom_arena?"Custom arena":ssa_map_view_text(&m->canvas,60+m->multiplayer.map),24,1,4,0);
            snprintf(line,sizeof line,"Players: %u / %u",m->net_connected,m->multiplayer.players);
        }else{
            snprintf(line,sizeof line,"Players: %u / %u",m->net_connected,m->net_target_players);
        }
        (void)ssa_map_view_text_centered(&m->canvas,line,32,1,4,0);
        if(p==SSA_MENU_COOP_LOBBY && m->coop_content_ready && m->coop_catalog && m->coop.campaign<m->coop_catalog->count){
            const SsaBrowserCampaign *campaign=&m->coop_catalog->campaigns[m->coop.campaign];
            if(m->coop.map<campaign->count)menu_center(m,campaign->levels[m->coop.map],40,1,4);}
        if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
        for(unsigned i=0;i<m->net_roster_count && i<SSA_MAX_PLAYERS;++i){
            char name[SSA_PLAYER_NAME_BYTES];int x=8+(int)(i/8)*120,y=48+(int)(i%8)*8;
            size_t length;memcpy(name,m->net_names[i],sizeof name);name[sizeof name-1]=0;length=strlen(name);
            if(ssa_map_view_text_width(&m->canvas,name,1)>88){
                do{if(length)--length;name[length]=0;}while(length && (length>sizeof name-4 || ssa_map_view_text_width(&m->canvas,name,1)>80));
                memcpy(name+length,"...",4);
            }
            m->canvas.glyph_count=0;(void)ssa_map_view_text_line(&m->canvas,name,x+16,y,1,4);
            if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
            for(unsigned dy=0;dy<7;++dy)for(unsigned dx=0;dx<8;++dx)
                out[(y+dy)*240+x+dx]=!dx || dx==7 || !dy || dy==6?0x5294:ssa_player_color(m->net_colors[i]);
        }
        m->canvas.glyph_count=0;
    }
    if(m->net_status[0]){
        unsigned lobby=p==SSA_MENU_LOBBY || p==SSA_MENU_COOP_LOBBY;
        menu_notice(m,m->net_status,lobby?112:p==SSA_MENU_HOST?24:144,p==SSA_MENU_HOST?1:2);
    }
    else if(p==SSA_MENU_COOP && m->coop_catalog && m->coop.campaign<m->coop_catalog->count){
        menu_center(m,m->coop_catalog->campaigns[m->coop.campaign].title,144,1,4);}
    else if(m->net_arena_title[0] && (p==SSA_MENU_MULTIPLAYER || p==SSA_MENU_HOST || p==SSA_MENU_JOIN)){
        menu_center(m,m->net_arena_title,p==SSA_MENU_HOST?24:152,1,4);}
    if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
    if(p==SSA_MENU_PLAYER){unsigned c,x,y,count=multiplayer_color_count(m);for(c=0;c<count;++c)for(y=0;y<12;++y)for(x=0;x<20;++x){
        unsigned edge=!x || x==19 || !y || y==11;
        out[(104+(c/8)*16+y)*240+24+(c%8)*24+x]=edge?(c==m->multiplayer.color?0x7fff:0x294a):ssa_player_color(c);}}
    return 1;
}
