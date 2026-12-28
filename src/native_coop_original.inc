/* Original map bytes, thing definitions and VM data are never converted. Extra
 * starts must be reachable from the authored single-player start without using
 * a door, hazard, lift or another scripted region. */
static int original_start_path(const SsaMapAssets *m,SsaMapCollision *q,const SsaSpawnPlan *plan,
                               const SsaSectorMovers *movers,const SsaSpawnMarker *origin,int x,int y,unsigned level){
    int first=ssa_map_sector(m,origin->x*65536,origin->y*65536);if(first<0)return 0;
    const uint8_t *record=m->data+m->sectors+20*first;
    SsaBody body={0};body.x=origin->x*65536;body.y=origin->y*65536;
    body.floor=(int16_t)custom_u16(record);body.ceiling=(int16_t)custom_u16(record+2);
    body.z=body.floor*65536;body.height=100*65536;body.flags=SSA_BODY_PLAYER;
    int dx=x-origin->x,dy=y-origin->y,steps=(abs(dx)>abs(dy)?abs(dx):abs(dy))/16+1;
    for(int i=1;i<=steps;++i){int px=origin->x+dx*i/steps,py=origin->y+dy*i/steps,old=body.floor;
        if(ssa_map_try_move(q,&body,32*65536,px*65536,py*65536)!=1 || abs(body.floor-old)>48)return 0;
        int sector=ssa_map_sector(m,body.x,body.y);if(sector<0)return 0;
        const uint8_t *s=m->data+m->sectors+20*sector;
        if(body.ceiling-body.floor<100 || s[10]==255 || (level>=6 && s[10]==35) ||
           (sector!=first && custom_u16(s+16)))return 0;
        for(unsigned j=0;j<movers->count;++j)if(custom_u16(movers->records[j])==(unsigned)sector)return 0;
        for(size_t j=0;j<plan->object_count;++j){const SsaEntity *e=&plan->objects[j].entity;
            int64_t ox=px-e->body.x/65536,oy=py-e->body.y/65536;
            if(ox*ox+oy*oy<96*96)return 0;}
        body.z=body.floor*65536;
    }
    return 1;
}
int ssa_native_coop_original_starts(const uint8_t *rom,size_t size,unsigned level,SsaSpawnMarker *starts,unsigned count,unsigned validate){
    if(!rom || size!=0x800000 || level>=12 || !starts || count<1 || count>16 || validate>1)return -1;
    SsaMapAssets map={0};SsaSpawnDefinitions defs={0};SsaSpawnPlan plan={0};SsaMapCollision query={0};SsaSectorMovers movers={0};
    SsaSpawnMarker next[16]={0};int result=-1;
    if(!ssa_map_assets_load(&map,rom,size,level) || !ssa_spawn_definitions_load(&defs,rom,size) ||
       !ssa_spawn_plan_load(&plan,&map,&defs,level,1,100-count) || plan.dropped_count ||
       ssa_map_collision_init(&query,&map)!=1 || !ssa_sector_movers_init(&movers,&map,rom,size,level))goto done;
    unsigned found=0;
    for(unsigned i=0;i<map.thing_count;++i){const uint8_t *t=map.data+map.things+12*i;
        if(custom_u16(t+6)==1){next[0].x=(int16_t)custom_u16(t);next[0].y=(int16_t)custom_u16(t+2);
            next[0].heading=(uint16_t)(custom_u16(t+4)>>8);found=1;break;}}
    if(!found)goto done;
    if(validate){
        if(starts[0].x!=next[0].x || starts[0].y!=next[0].y || starts[0].heading!=next[0].heading || starts[0].z)goto done;
        for(unsigned i=1;i<count;++i){
            if(starts[i].heading!=next[0].heading || starts[i].z ||
               !original_start_path(&map,&query,&plan,&movers,next,starts[i].x,starts[i].y,level))goto done;
            for(unsigned j=0;j<i;++j){int64_t x=(int)starts[i].x-starts[j].x,y=(int)starts[i].y-starts[j].y;
                if(x*x+y*y<96*96)goto done;}
        }
        result=1;goto done;
    }
    for(int ring=1;ring<=24 && found<count;++ring)for(int y=-ring;y<=ring && found<count;++y)for(int x=-ring;x<=ring && found<count;++x){
        if(abs(x)!=ring && abs(y)!=ring)continue;
        int px=next[0].x+x*96,py=next[0].y+y*96;
        if(px< -8192 || px>8192 || py< -8192 || py>8192 || !original_start_path(&map,&query,&plan,&movers,next,px,py,level))continue;
        next[found]=next[0];next[found].x=(int16_t)px;next[found].y=(int16_t)py;++found;
    }
    result=found==count;if(result)memcpy(starts,next,count*sizeof *starts);
done:ssa_map_collision_free(&query);ssa_spawn_plan_free(&plan);ssa_map_assets_free(&map);return result;
}
int ssa_native_game_init_coop_original_difficulty(SsaNativeGame *g,const uint8_t *rom,size_t size,unsigned level,unsigned difficulty,
                                     const SsaSpawnMarker *starts,unsigned count,unsigned local){
    SsaSpawnMarker copy[16];
    if(!g || g->rom || g->loaded || !starts || count<1 || count>16 || local>=count || difficulty>2)return -1;
    memcpy(copy,starts,count*sizeof *starts);
    if(ssa_native_coop_original_starts(rom,size,level,copy,count,1)!=1)return -1;
    int result=init_players(g,rom,size,level,level?difficulty*12+level+1:0,count,local,0,NULL,copy);
    if(result!=1){ssa_native_game_free(g);return result;}
    g->damage.difficulty=(uint8_t)difficulty;
    g->coop_projectile_controls=g->coop_weapon_controls=1;
    g->level_runtime.custom_trigger=ssa_coop_original_queue;g->level_runtime.custom_context=g;
    for(unsigned i=0;i<100;++i)g->coop_original_actor_generation[i]=g->spawn.actors[i].owned;
    return 1;
}
int ssa_native_game_init_coop_original(SsaNativeGame *g,const uint8_t *rom,size_t size,unsigned level,
                                     const SsaSpawnMarker *starts,unsigned count,unsigned local){
    return ssa_native_game_init_coop_original_difficulty(g,rom,size,level,1,starts,count,local);
}
