int ssa_netricsa_scoreboard_layer(const SsaNetricsa *s,const SsaNetricsaScore *rows,unsigned count,
                      unsigned local,unsigned winner,unsigned coop,SsaUiOverlay *out)
{
    uint16_t layer[38400]={0};uint8_t mask[38400]={0};unsigned order[SSA_MAX_PLAYERS];
    unsigned i,j,x,y;size_t at;
    if(!s || !s->loaded || !rows || !count || count>SSA_MAX_PLAYERS || local>=count ||
       !out || coop>1 || winner>count)return -1;
    for(i=0;i<count;++i){if(!memchr(rows[i].name,0,sizeof rows[i].name) || rows[i].color>=SSA_PLAYER_COLORS)return -1;order[i]=i;}
    for(i=1;!coop && i<count;++i){unsigned n=order[i];j=i;
        while(j){const SsaNetricsaScore *a=&rows[n],*b=&rows[order[j-1]];
            if(a->kills<b->kills || (a->kills==b->kills && (a->deaths>b->deaths || (a->deaths==b->deaths && a->player>=b->player))))break;
            order[j]=order[j-1];--j;}order[j]=n;}
    if(winner){char title[64];const char *name=NULL;
        for(i=0;i<count;++i)if(rows[i].player==winner-1)name=rows[i].name;
        if(!name)return -1;
        snprintf(title,sizeof title,"WINNER: %s",name);text_label(s,layer,mask,title,8,1,1,16);
    }
    text_label(s,layer,mask,"PLAYER",24,13,2,16);
    text_label(s,layer,mask,coop?"HEALTH":"KILLS",133,13,2,16);
    text_label(s,layer,mask,coop?"ARMOR":"DEATHS",169,13,2,16);
    text_label(s,layer,mask,"PING",210,13,2,16);
    for(x=8;x<232;++x){layer[22*240+x]=0x1280;mask[22*240+x]=255;
        if(!winner){layer[154*240+x]=0x1280;mask[154*240+x]=255;}}
    for(i=0;i<count;++i){const SsaNetricsaScore *r=&rows[order[i]];char name[SSA_PLAYER_NAME_BYTES],number[16];unsigned used=0,palette=r->player==local?1:2;
        memcpy(name,r->name,sizeof name);
        for(j=0;name[j];++j){unsigned c=(uint8_t)name[j],glyph=s->rom[0x44c264+c];
            unsigned glyph_width=glyph<126?s->rom[0xb7ea9+2*glyph]:0;used+=c==32?4:glyph<126?(glyph_width==0xcd?1:glyph_width)+1:0;if(used>102){name[j]=0;break;}}
        y=(winner?24:25)+i*8;
        for(j=0;j<5;++j)for(x=9;x<17;++x){at=(y+j)*240+x;layer[at]=ssa_player_color(r->color);mask[at]=255;}
        text_label(s,layer,mask,name,24,(int)y,palette,16);
        if(coop && r->health<=0)memcpy(number,"DEAD",5);
        else snprintf(number,sizeof number,"%u",coop?(unsigned)(r->health>999?999:r->health):r->kills>999?999:r->kills);
        text_label(s,layer,mask,number,137,(int)y,palette,16);
        snprintf(number,sizeof number,"%u",coop?(unsigned)(r->armor<0?0:r->armor>999?999:r->armor):r->deaths>999?999:r->deaths);
        text_label(s,layer,mask,number,177,(int)y,palette,16);
        if(r->ping_valid)snprintf(number,sizeof number,r->ping_ms>999?"999+":"%u",r->ping_ms);
        else memcpy(number,"--",3);text_label(s,layer,mask,number,210,(int)y,palette,16);
    }
    if(winner)text_label(s,layer,mask,"ENTER/ESC: MULTIPLAYER",8,152,1,16);
    memset(out,0,sizeof *out);out->tint=1;
    for(at=0;at<38400;++at)if(mask[at]){unsigned c=layer[at];
        out->pixels[at]=0x1000000|((c&31)*255/31<<16)|(((c>>5)&31)*255/31<<8)|((c>>10)&31)*255/31;}
    return 1;
}
const SsaUiOverlay *ssa_netricsa_scoreboard_cached(SsaScoreboardCache *cache,const SsaNetricsa *s,
    const SsaNetricsaScore *rows,unsigned count,unsigned local,unsigned winner,unsigned coop)
{
    if(!cache || !s || !s->loaded || !s->rom || s->rom_size!=0x800000 ||
       !rows || !count || count>SSA_MAX_PLAYERS)return NULL;
    const uint8_t *glyphs=s->rom+0x44c264,*metrics=s->rom+0xb7ea8;
    size_t bytes=count*sizeof *rows;
    if(cache->count==count && cache->local==local && cache->winner==winner && cache->coop==coop &&
       !memcmp(cache->rows,rows,bytes) && !memcmp(cache->fonts,s->fonts,sizeof cache->fonts) &&
       !memcmp(cache->palette,s->palette,sizeof cache->palette) &&
       !memcmp(cache->glyphs,glyphs,sizeof cache->glyphs) && !memcmp(cache->metrics,metrics,sizeof cache->metrics))
        return &cache->layer;
    cache->count=0;
    if(ssa_netricsa_scoreboard_layer(s,rows,count,local,winner,coop,&cache->layer)!=1)return NULL;
    memcpy(cache->rows,rows,bytes);
    memcpy(cache->fonts,s->fonts,sizeof cache->fonts);
    memcpy(cache->palette,s->palette,sizeof cache->palette);
    memcpy(cache->glyphs,glyphs,sizeof cache->glyphs);
    memcpy(cache->metrics,metrics,sizeof cache->metrics);
    cache->local=local;cache->winner=winner;cache->coop=coop;cache->count=count;
    return &cache->layer;
}
static int scoreboard(const SsaNetricsa *s,const SsaNetricsaScore *rows,unsigned count,
    unsigned local,unsigned winner,uint32_t *pixels,unsigned width,unsigned height){
    SsaUiOverlay layer;
    if(!pixels || !width || !height || (uint64_t)width*height>SIZE_MAX/sizeof(*pixels) ||
       ssa_netricsa_scoreboard_layer(s,rows,count,local,winner,0,&layer)!=1)return -1;
    ssa_ui_overlay_draw(&layer,pixels,width,height);return 1;
}
int ssa_netricsa_scoreboard(const SsaNetricsa *s,const SsaNetricsaScore *rows,unsigned count,
                          unsigned local,uint32_t *pixels,unsigned width,unsigned height)
{return scoreboard(s,rows,count,local,0,pixels,width,height);}
int ssa_netricsa_match_results(const SsaNetricsa *s,const SsaNetricsaScore *rows,unsigned count,
                             unsigned local,unsigned winner,uint32_t *pixels,unsigned width,unsigned height)
{return winner && winner<=count?scoreboard(s,rows,count,local,winner,pixels,width,height):-1;}
