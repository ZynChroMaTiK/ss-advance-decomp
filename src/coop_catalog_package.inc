/* Automatic roster construction uses the authored-start validator plus a
 * short native collision walk from slot0. Never cross an unopened door,
 * hazard, moving sector, scenery collision or unreachable component. */
static int catalog_path(const SsaRoomPreview *room,SsaMapCollision *query,int x,int y,unsigned exit){
    const SsaSpawnMarker *start=&room->start;int sector=ssa_map_sector(&room->map,start->x*65536,start->y*65536);
    if(sector<0)return 0;
    const uint8_t *record=room->map.data+room->map.sectors+20*sector;
    SsaBody body={0};body.x=start->x*65536;body.y=start->y*65536;body.floor=(int16_t)s16(record);body.ceiling=(int16_t)s16(record+2);
    body.z=body.floor*65536;body.height=100*65536;body.flags=SSA_BODY_PLAYER;
    int dx=x-start->x,dy=y-start->y,steps=(abs(dx)>abs(dy)?abs(dx):abs(dy))/16+1;
    for(int step=1;step<=steps;++step){int px=start->x+dx*step/steps,py=start->y+dy*step/steps,old_floor=body.floor;
        if(ssa_map_try_move(query,&body,32*65536,px*65536,py*65536)!=1 || abs(body.floor-old_floor)>48)return 0;
        body.z=body.floor*65536;sector=ssa_map_sector(&room->map,body.x,body.y);
        if(sector<0 || (unsigned)sector==exit || room->gameplay.surfaces[sector])return 0;
        for(unsigned i=0;i<room->gameplay.mover_count;++i)if(room->gameplay.movers[i].sector==(unsigned)sector)return 0;
        for(unsigned i=0;i<room->object_count;++i){const SsaEntity *object=&room->objects[i].entity;
            int64_t ox=(int64_t)px-object->body.x/65536,oy=(int64_t)py-object->body.y/65536,radius=32+object->radius/65536;
            if(object->radius && ox*ox+oy*oy<radius*radius)return 0;}
        for(unsigned i=0;i<room->gameplay.count;++i)if(abs(px-room->gameplay.actors[i].x)<256 && abs(py-room->gameplay.actors[i].y)<256)return 0;
    }
    return 1;
}
static int catalog_starts(const SsaRoomPreview *room,SsaSpawnMarker *starts,unsigned players,unsigned exit,const SsaLoadControl *control){
    starts[0]=room->start;
    SsaMapCollision query={0};if(ssa_map_collision_init(&query,&room->map)!=1)return -1;
    unsigned count=1;
    for(int ring=1;ring<=16 && count<players;++ring){
        if(!ssa_load_continue(control)){ssa_map_collision_free(&query);return -1;}
        for(int y=-ring;y<=ring && count<players;++y)for(int x=-ring;x<=ring && count<players;++x){
            if(abs(x)!=ring && abs(y)!=ring)continue;
            int px=starts[0].x+x*96,py=starts[0].y+y*96;
            int bound=room->map.wide_coordinates?32000:8192;
            if(px< -bound || px>bound || py< -bound || py>bound)continue;
            starts[count]=(SsaSpawnMarker){0};starts[count].x=(int16_t)px;starts[count].y=(int16_t)py;
            starts[count].heading=starts[0].heading;
            if(ssa_room_preview_coop_starts(room,starts,count+1,exit)==1 && catalog_path(room,&query,px,py,exit))++count;
        }
    }
    ssa_map_collision_free(&query);return count==players;
}
static void catalog_w16(uint8_t *p,unsigned n){p[0]=(uint8_t)n;p[1]=(uint8_t)(n>>8);}
static void catalog_w32(uint8_t *p,uint32_t n){catalog_w16(p,n);catalog_w16(p+2,n>>16);}
typedef struct CatalogMember {const char *name;const uint8_t *data;size_t size,offset;uint32_t crc;} CatalogMember;
static uint8_t *catalog_zip(CatalogMember *members,unsigned count,size_t *size){
    const size_t limit=65u*1024u*1024u+SSA_SOUND_BANK_MAX+SSA_MUSIC_BANK_LIMIT;
    size_t length=22,at=0;
    for(unsigned i=0;i<count;++i){size_t extra=76+2*strlen(members[i].name);
        if(members[i].size>limit || extra>limit-members[i].size || length>limit-members[i].size-extra)return NULL;
        length+=members[i].size+extra;}
    uint8_t *data=calloc(1,length);if(!data)return NULL;
    for(unsigned i=0;i<count;++i){CatalogMember *m=&members[i];size_t n=strlen(m->name);
        m->offset=at;m->crc=ssa_preview_crc32(m->data,m->size);
        catalog_w32(data+at,0x04034b50);catalog_w16(data+at+4,20);catalog_w32(data+at+14,m->crc);
        catalog_w32(data+at+18,(uint32_t)m->size);catalog_w32(data+at+22,(uint32_t)m->size);catalog_w16(data+at+26,(unsigned)n);
        memcpy(data+at+30,m->name,n);memcpy(data+at+30+n,m->data,m->size);at+=30+n+m->size;
    }
    size_t central=at;
    for(unsigned i=0;i<count;++i){CatalogMember *m=&members[i];size_t n=strlen(m->name);
        catalog_w32(data+at,0x02014b50);catalog_w16(data+at+4,0x314);catalog_w16(data+at+6,20);
        catalog_w32(data+at+16,m->crc);catalog_w32(data+at+20,(uint32_t)m->size);catalog_w32(data+at+24,(uint32_t)m->size);
        catalog_w16(data+at+28,(unsigned)n);catalog_w32(data+at+38,0100644u<<16);catalog_w32(data+at+42,(uint32_t)m->offset);
        memcpy(data+at+46,m->name,n);at+=46+n;
    }
    catalog_w32(data+at,0x06054b50);catalog_w16(data+at+8,count);catalog_w16(data+at+10,count);
    catalog_w32(data+at+12,(uint32_t)(at-central));catalog_w32(data+at+16,(uint32_t)central);
    *size=length;return data;
}
int ssa_coop_preview_prepare(const SsaCampaignPreview *campaign,const SsaSoundBank *sounds,const SsaMusicReplacements *music,
    unsigned players,unsigned start,uint8_t **out,size_t *out_size,const SsaLoadControl *control){
    if(!campaign || !campaign->storage || !campaign->size || !campaign->count || campaign->count>16 ||
       campaign->active || campaign->has_entry || campaign->index || campaign->complete ||
       players<1 || players>16 || start>=campaign->count || !out || *out || !out_size || !ssa_load_continue(control))return -1;
    uint8_t spawns[4144]={0};SsaRoomPreview *room=calloc(1,sizeof *room);int result=-1;
    if(!room)return -1;
    memcpy(spawns,"SSACSP02",8);catalog_w16(spawns+8,campaign->count);catalog_w16(spawns+10,players);catalog_w32(spawns+12,start);
    ssa_preview_sha256(campaign->storage,campaign->size,spawns+16);
    for(unsigned map=0;map<campaign->count;++map){SsaSpawnMarker starts[16]={0};
        if(!ssa_load_continue(control) || ssa_room_preview_load(room,campaign->maps[map],campaign->map_sizes[map])!=1)goto done;
        int ready=catalog_starts(room,starts,players,campaign->exits[map],control);
        if(ready!=1){result=ready;goto done;}
        uint8_t *row=spawns+48+map*(128+8*players);
        memcpy(row,campaign->map_ids[map],strlen(campaign->map_ids[map]));
        for(unsigned i=0;i<players;++i){uint8_t *slot=row+128+8*i;
            catalog_w16(slot,(uint16_t)starts[i].x);catalog_w16(slot+2,(uint16_t)starts[i].y);catalog_w16(slot+4,starts[i].heading);}
        ssa_room_preview_free(room);
    }
    if(!ssa_load_continue(control))goto done;
    CatalogMember members[4]={{"campaign.zip",campaign->storage,campaign->size,0,0}};unsigned count=1;
    if(music && music->storage)members[count++]=(CatalogMember){"original-music.bin",music->storage,music->size,0,0};
    if(sounds && sounds->storage)members[count++]=(CatalogMember){"original-sounds.bin",sounds->storage,sounds->size,0,0};
    members[count++]=(CatalogMember){"spawns.bin",spawns,48+campaign->count*(128+8*players),0,0};
    size_t size=0;uint8_t *bytes=catalog_zip(members,count,&size);
    if(bytes){if(ssa_load_continue(control)){*out=bytes;*out_size=size;result=1;}else free(bytes);}
done:ssa_room_preview_free(room);free(room);return result;
}
static int catalog_launch_revision(const SsaCoopPreview *c,unsigned start,unsigned rules,unsigned extended,unsigned difficulty,unsigned explicit_difficulty,unsigned roster,unsigned revision,uint8_t identity[32],uint8_t **out,size_t *out_size){
    if(c && c->original)return original_launch(c,start,rules,difficulty,explicit_difficulty,roster,revision,identity,out,out_size);
    if(!c || !c->loaded || !c->campaign.storage || c->player_count<1 || c->player_count>16 ||
       !c->campaign.count || c->campaign.count>16 || start>=c->campaign.count || !identity ||
       (rules&~SSA_COOP_RULES_ALL) || difficulty>5 || explicit_difficulty>1 || (!!out!=!!out_size) || (out && *out))return -1;
    if(revision>SSA_ENEMY_BALANCE_SE1)return -1;
    unsigned balance=(rules&SSA_COOP_ALTERNATE_BALANCE)?(revision?revision:SSA_ENEMY_BALANCE_SE1):0;
    if(difficulty>=ssa_balance_count(balance))return -1;
    if(balance)extended=explicit_difficulty=1;
    unsigned slots[16],players=0;
    if(!roster)roster=(1u<<c->player_count)-1;
    if(!(roster&1) || (roster&~((1u<<c->player_count)-1)))return -1;
    for(unsigned slot=0;slot<c->player_count;++slot)if(roster&(1u<<slot))slots[players++]=slot;
    if(players<1)return -1;
    uint8_t spawns[4144]={0},parts[136];
    memcpy(spawns,balance==SSA_ENEMY_BALANCE_SE1?"SSACSP19":balance==SSA_ENEMY_BALANCE_SE1_FAST_PRION_OLD?"SSACSP18":balance==SSA_ENEMY_BALANCE_SE1_SLOW_PRION_OLD?"SSACSP17":balance==SSA_ENEMY_BALANCE_SE1_ACTIVE_PRION_OLD?"SSACSP16":balance==SSA_ENEMY_BALANCE_SE1_PRION_OLD?"SSACSP15":balance==SSA_ENEMY_BALANCE_SE1_TUNED_OLD?"SSACSP14":balance==SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD?"SSACSP13":balance==SSA_ENEMY_BALANCE_SE1_SHOTGUN_OLD?"SSACSP12":balance==SSA_ENEMY_BALANCE_SE1_IMPACT_OLD?"SSACSP11":balance==SSA_ENEMY_BALANCE_SE1_WEREBULL_OLD?"SSACSP10":balance==SSA_ENEMY_BALANCE_SE1_CHAIN_OLD?"SSACSP09":balance==SSA_ENEMY_BALANCE_SE1_SIZE_OLD?"SSACSP08":balance==SSA_ENEMY_BALANCE_SE1_BLAST_OLD?"SSACSP07":balance==SSA_ENEMY_BALANCE_SE1_OLD?"SSACSP06":balance?"SSACSP05":explicit_difficulty?"SSACSP04":extended?"SSACSP03":"SSACSP02",8);
    catalog_w16(spawns+8,c->campaign.count);catalog_w16(spawns+10,players);
    catalog_w32(spawns+12,start|((extended || explicit_difficulty)?rules<<16:0)|(explicit_difficulty?difficulty<<24:0));
    memcpy(spawns+16,c->launch_hashes[0],32);
    for(unsigned map=0;map<c->campaign.count;++map){uint8_t *row=spawns+48+map*(128+8*players);
        memcpy(row,c->campaign.map_ids[map],strlen(c->campaign.map_ids[map]));
        for(unsigned i=0;i<players;++i){const SsaSpawnMarker *s=&c->starts[map][slots[i]];uint8_t *slot=row+128+8*i;
            catalog_w16(slot,(uint16_t)s->x);catalog_w16(slot+2,(uint16_t)s->y);catalog_w16(slot+4,s->heading);}}
    size_t spawn_size=48+c->campaign.count*(128+8*players);
    unsigned sound=c->sound_replacements.storage!=NULL,music=c->music_replacements.storage!=NULL;
    memcpy(parts,music?(sound?"SSACOOP4":"SSACOOP3"):(sound?"SSACOOP2":"SSACOOP1"),8);
    memcpy(parts+8,c->launch_hashes[0],32);ssa_preview_sha256(spawns,spawn_size,parts+40);
    if(sound)memcpy(parts+72,c->launch_hashes[1],32);
    if(music)memcpy(parts+72+32*sound,c->launch_hashes[2],32);
    uint8_t value[32];ssa_preview_sha256(parts,72+32*(sound+music),value);
    if(out){CatalogMember members[4]={{"campaign.zip",c->campaign.storage,c->campaign.size,0,0}};unsigned count=1;
        if(music)members[count++]=(CatalogMember){"original-music.bin",c->music_replacements.storage,c->music_replacements.size,0,0};
        if(sound)members[count++]=(CatalogMember){"original-sounds.bin",c->sound_replacements.storage,c->sound_replacements.size,0,0};
        members[count++]=(CatalogMember){"spawns.bin",spawns,spawn_size,0,0};
        size_t size;uint8_t *bytes=catalog_zip(members,count,&size);if(!bytes)return -1;
        *out=bytes;*out_size=size;
    }
    memcpy(identity,value,32);return 1;
}
static int catalog_launch(const SsaCoopPreview *c,unsigned start,unsigned rules,unsigned extended,unsigned difficulty,unsigned explicit_difficulty,unsigned roster,uint8_t identity[32],uint8_t **out,size_t *size){
    return catalog_launch_revision(c,start,rules,extended,difficulty,explicit_difficulty,roster,c?c->balance_revision:0,identity,out,size);
}
int ssa_coop_preview_launch_revision(const SsaCoopPreview *c,unsigned start,unsigned rules,unsigned difficulty,unsigned revision,uint8_t identity[32],uint8_t **out,size_t *size){
    if(!(rules&SSA_COOP_ALTERNATE_BALANCE) || revision<SSA_ENEMY_BALANCE_LEGACY || revision>SSA_ENEMY_BALANCE_SE1)return -1;
    return catalog_launch_revision(c,start,rules,1,difficulty,1,0,revision,identity,out,size);
}
int ssa_coop_preview_launch(const SsaCoopPreview *c,unsigned start,uint8_t identity[32],uint8_t **out,size_t *size){
    return catalog_launch(c,start,c?c->rules:0,c?c->rules_set:0,c?c->difficulty:1,c?c->difficulty_set:0,0,identity,out,size);
}
int ssa_coop_preview_launch_rules(const SsaCoopPreview *c,unsigned start,unsigned rules,uint8_t identity[32],uint8_t **out,size_t *size){
    return catalog_launch(c,start,rules,1,c?c->difficulty:1,c?c->difficulty_set:0,0,identity,out,size);
}
int ssa_coop_preview_launch_settings(const SsaCoopPreview *c,unsigned start,unsigned rules,unsigned difficulty,uint8_t identity[32],uint8_t **out,size_t *size){
    return catalog_launch(c,start,rules,1,difficulty,1,0,identity,out,size);
}
int ssa_coop_preview_roster(const SsaCoopPreview *c,unsigned roster,uint8_t identity[32],uint8_t **out,size_t *size){
    if(!roster)return -1;
    return catalog_launch(c,c?c->start_map:0,c?c->rules:0,c?c->rules_set:0,c?c->difficulty:1,c?c->difficulty_set:0,roster,identity,out,size);
}
