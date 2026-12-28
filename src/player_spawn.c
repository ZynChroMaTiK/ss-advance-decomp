#include "ssa/player_spawn.h"
#include <string.h>
#include <stdlib.h>

static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0]|(uint16_t)p[1]<<8); }
static int16_t s16(const uint8_t *p) { unsigned v=u16(p); return (int16_t)(v<32768?(int)v:(int)v-65536); }

static int spawn_players(SsaPlayerSpawn p[4],SsaWorld *w,const SsaSpawnPlan *plan,
                       unsigned count,unsigned local,const SsaSpawnMarker *marker,uint16_t heading) {
    const SsaMapAssets *m;
    const uint8_t *start=NULL;
    unsigned i;
    size_t needed;
    if (!p || !w || w->query_active || !plan || !(m=plan->map) || !m->data ||
        w->collision.map!=m || !count || count>4 || local>=count ||
        m->things>m->size || m->thing_count>(m->size-m->things)/12 ||
        w->entity_count>w->capacity) return 0;
    for (i=0;i<4;++i) if (p[i].entity.owner) return 0;
    if (count>1) {
        if (!plan->player_starts || plan->player_count<count) return 0;
        needed=count;
    } else if(marker)needed=1;
    else {
        for (i=0;i<m->thing_count;++i) {
            const uint8_t *t=m->data+m->things+12*i;
            if (u16(t+6)==1) { start=t; break; }
        }
        needed=start?1:0;
    }
    if (needed>w->capacity-w->entity_count) return 0;
    memset(p,0,4*sizeof(*p));
    for (i=0;i<needed;++i) {
        SsaPlayerSpawn *s=&p[i]; SsaEntity *e=&s->entity;
        if (count>1 || marker) {
            const SsaSpawnMarker *t=marker?marker:&plan->player_starts[i];
            s->motion.x=(int32_t)t->x*65536; s->motion.y=(int32_t)t->y*65536; s->motion.z=(int32_t)t->z*65536;
            s->motion.movement.heading=(uint16_t)((uint32_t)t->heading<<8);
            if(marker)s->motion.movement.heading=heading;
        } else {
            s->motion.x=(int32_t)s16(start)*65536; s->motion.y=(int32_t)s16(start+2)*65536;
            s->motion.movement.heading=u16(start+4);
        }
        s->vertical.flags=4; s->motion.movement.flags=4; s->vertical.eye_offset=96*65536;
        e->type=(uint16_t)(0xc9+i); e->player_index=(uint8_t)i;
        e->radius=32*65536; e->body.height=100*65536;
        e->body.flags=(uint16_t)(i==local?0x9a:0x1a); s->entity_health=100;
        e->body.x=s->motion.x; e->body.y=s->motion.y; e->body.z=s->motion.z;
        s->motion.facing=(uint8_t)(s->motion.movement.heading>>8); s->animation=0x65; s->animation_ticks=4;
        if (!ssa_world_insert(w,e)) {
            while (i) { --i; ssa_world_remove(w,&p[i].entity); }
            memset(p,0,4*sizeof(*p)); return 0;
        }
        e->body.z=(int32_t)e->body.floor*65536; s->motion.z=e->body.z; s->active=1;
    }
    return 1;
}

int ssa_players_spawn(SsaPlayerSpawn p[4],SsaWorld *w,const SsaSpawnPlan *plan,unsigned count,unsigned local)
{return spawn_players(p,w,plan,count,local,NULL,0);}
int ssa_player_spawn_marker(SsaPlayerSpawn p[4],SsaWorld *w,const SsaSpawnPlan *plan,const SsaSpawnMarker *marker,uint16_t heading)
{return marker?spawn_players(p,w,plan,1,0,marker,heading):0;}

static int spawn_arena(SsaPlayerSpawn *p,SsaWorld *w,SsaSpawnPlan *plan,unsigned count,unsigned local,unsigned exact,unsigned fixed)
{
    unsigned i,j,k,ring;size_t marker;
    if(!p || !w || !plan || !plan->player_starts || !plan->player_count || !count || count>SSA_MAX_PLAYERS || local>=count ||
       w->capacity-w->entity_count<count)return 0;
    for(i=0;i<count;++i)if(p[i].entity.owner)return 0;
    memset(p,0,count*sizeof(*p));
    for(i=0;i<count;++i){SsaPlayerSpawn *s=&p[i];SsaEntity *e=&s->entity;int found=0;
        e->type=(uint16_t)(0xc9+(i&3));e->player_index=(uint8_t)i;e->radius=32*65536;e->body.height=100*65536;e->body.flags=0x1a;
        /* Prefer unused ROM starts, then deterministic clear points around them.
         * Query before insertion prevents overlapping starts in larger matches. */
        for(ring=0;ring<=(exact?0u:12u) && !found;++ring)for(marker=0;marker<(fixed?1u:plan->player_count) && !found;++marker){
            const SsaSpawnMarker *t=&plan->player_starts[(i+marker)%plan->player_count];
            for(j=0;j<(ring?8u:1u);++j){static const int dx[8]={1,1,0,-1,-1,-1,0,1},dy[8]={0,1,1,1,0,-1,-1,-1};
                int32_t wx=(int32_t)t->x+(int32_t)ring*96*dx[j],wy=(int32_t)t->y+(int32_t)ring*96*dy[j],x,y;
                if(wx< -32768 || wx>32767 || wy< -32768 || wy>32767)continue;
                x=wx*65536;y=wy*65536;
                for(k=0;k<i;++k){int64_t ax=(int64_t)x-p[k].entity.body.x,ay=(int64_t)y-p[k].entity.body.y;
                    if(ax> -96*65536 && ax<96*65536 && ay> -96*65536 && ay<96*65536)break;}
                if(k<i)continue;
                int sector=ssa_map_sector(plan->map,x,y);const uint8_t *sec;
                if(sector<0)continue;
                sec=plan->map->data+plan->map->sectors+20*(size_t)sector;
                e->body.x=x;e->body.y=y;e->body.floor=s16(sec);e->body.z=(int32_t)e->body.floor*65536;
                if(ssa_world_query(w,e,x,y)!=1 || ssa_map_commit_move(&w->collision,&e->body,x,y)!=1)continue;
                if(!ssa_world_insert(w,e))goto fail;
                s->motion.x=x;s->motion.y=y;s->motion.z=e->body.z=(int32_t)e->body.floor*65536;
                s->motion.movement.heading=(uint16_t)((unsigned)t->heading<<8);found=1;break;
            }
        }
        if(!found)goto fail;
        s->vertical.flags=s->motion.movement.flags=4;s->vertical.eye_offset=96*65536;s->entity_health=100;
        s->motion.facing=(uint8_t)(s->motion.movement.heading>>8);s->animation=0x65;s->animation_ticks=4;s->active=1;
    }
    if(count>4 && !exact){size_t original=plan->player_count;
        SsaSpawnMarker *markers=realloc(plan->player_starts,(original+count)*sizeof(*markers));
        if(!markers)goto fail;
        plan->player_starts=markers;
        for(i=0;i<count;++i){SsaSpawnMarker *m=&markers[original+i];
            m->x=(int16_t)(p[i].entity.body.x/65536);m->y=(int16_t)(p[i].entity.body.y/65536);
            m->z=p[i].entity.body.floor;m->heading=(uint16_t)(p[i].motion.movement.heading>>8);}
        plan->player_count=original+count;
    }
    return 1;
fail:
    for(i=0;i<count;++i)if(p[i].entity.owner)ssa_world_remove(w,&p[i].entity);
    memset(p,0,count*sizeof(*p));return 0;
}
int ssa_players_spawn_arena(SsaPlayerSpawn *p,SsaWorld *w,SsaSpawnPlan *plan,unsigned count,unsigned local){return spawn_arena(p,w,plan,count,local,0,0);}
int ssa_players_spawn_arena_exact(SsaPlayerSpawn *p,SsaWorld *w,SsaSpawnPlan *plan,unsigned count,unsigned local){return spawn_arena(p,w,plan,count,local,1,0);}
int ssa_players_spawn_coop_entry(SsaPlayerSpawn *p,SsaWorld *w,SsaSpawnPlan *plan,unsigned count,unsigned local){
    if(!p || !w || w->query_active || !plan || !plan->map || w->collision.map!=plan->map ||
       w->entity_count>w->capacity || count<1 || count>SSA_MAX_PLAYERS || local>=count || plan->player_count!=count)return 0;
    return spawn_arena(p,w,plan,count,local,1,1);}
