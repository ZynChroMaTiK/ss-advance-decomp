/* Original scripts can permanently seal the initial room behind the team.
 * Re-enter near the death location, then living canonical teammates, without
 * reopening doors, retriggering scripts or changing authored initial starts. */
static int original_respawn_floor(const SsaNativeGame *g,int sector){
    if(sector<0 || (unsigned)sector>=g->map.sector_count)return 0;
    const uint8_t *s=g->map.data+g->map.sectors+20*(unsigned)sector;
    if(s[10]==255 || (g->level>=6 && s[10]==35))return 0;
    for(unsigned i=0;i<g->level_runtime.movers.count;++i){const uint8_t *m=g->level_runtime.movers.records[i];
        if((m[0]|(unsigned)m[1]<<8)==(unsigned)sector)return 0;}
    return 1;
}
static int original_respawn_path(SsaNativeGame *g,SsaMapCollision *query,
                                 int sx,int sy,int x,int y){
    int first=ssa_map_sector(&g->map,sx*65536,sy*65536);
    if(!original_respawn_floor(g,first))return 0;
    const uint8_t *s=g->map.data+g->map.sectors+20*(unsigned)first;
    SsaBody body={0};body.x=sx*65536;body.y=sy*65536;
    body.floor=(int16_t)(s[0]|(unsigned)s[1]<<8);body.z=body.floor*65536;
    body.height=100*65536;body.flags=0x18;
    int dx=x-sx,dy=y-sy,steps=(abs(dx)>abs(dy)?abs(dx):abs(dy))/16+1;
    for(int i=0;i<=steps;++i){int old=body.floor;
        if(ssa_map_try_move(query,&body,32*65536,(sx+dx*i/steps)*65536,(sy+dy*i/steps)*65536)!=1 || abs(body.floor-old)>48)return 0;
        int sector=ssa_map_sector(&g->map,body.x,body.y);
        if(!original_respawn_floor(g,sector))return 0;
        if((unsigned)sector>=sizeof g->level_runtime.script.visited)return 0;
        s=g->map.data+g->map.sectors+20*(unsigned)sector;
        if(sector!=first && ((s[16]|(unsigned)s[17]<<8)&256) && !g->level_runtime.script.visited[sector])return 0;
        /* Do not land astride a raised ledge using the center sector's lower Z. */
        if(body.floor!=(int16_t)(s[0]|(unsigned)s[1]<<8))return 0;
        body.z=body.floor*65536;
    }
    return 1;
}
static int original_respawn_select(SsaNativeGame *g,unsigned slot,SsaSpawnMarker *marker,int *floor){
    static const int dx[8]={1,1,0,-1,-1,-1,0,1},dy[8]={0,1,1,1,0,-1,-1,-1};
    SsaMapCollision query={0};int result=0;
    if(ssa_map_collision_init(&query,&g->map)!=1)return 0;
    /* The dead player's location comes first; other anchors are canonical,
     * never the renderer's observer. Occupied/unsafe destinations wait. */
    for(unsigned anchor=0;anchor<=g->player_count;++anchor){
        unsigned index=anchor?anchor-1:slot;
        if(anchor && (index==slot || g->players[index].inventory.health<=0))continue;
        const SsaPlayerSpawn *p=&g->players[index];
        int sx=p->entity.body.x/65536,sy=p->entity.body.y/65536;
        for(unsigned ring=0;ring<=4;++ring)for(unsigned direction=0;direction<(ring?8u:1u);++direction){
            int x=sx+(int)ring*96*dx[direction],y=sy+(int)ring*96*dy[direction];
            if(x< -8192 || x>8192 || y< -8192 || y>8192 || !original_respawn_path(g,&query,sx,sy,x,y))continue;
            SsaSpawnMarker candidate={0};candidate.x=(int16_t)x;candidate.y=(int16_t)y;
            candidate.heading=(uint16_t)(p->motion.movement.heading>>8);
            int clear=respawn_clear(g,slot,&candidate,floor);
            if(clear<0){result=-1;goto done;}
            if(clear==1){*marker=candidate;result=1;goto done;}
        }
    }
done:
    ssa_map_collision_free(&query);return result;
}
