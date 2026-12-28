/* Controlled death fixture, separate from input-only campaign evidence. */
#include "ssa/coop_session.h"
#include "ssa/coop_digest.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAIL line%d level%u slot%u flags%u observer%u\n",__LINE__,level,slot,flags,observer);goto done;}}while(0)
/* Explicit controlled placement for the sealed-entrance regression only. */
static int place(SsaNativeGame *g,unsigned slot,int x,int y){
    SsaPlayerSpawn *p=&g->players[slot];int sector=ssa_map_sector(&g->map,x*65536,y*65536);
    if(sector<0 || ssa_world_remove(&g->world,&p->entity)!=1)return 0;
    const uint8_t *v=g->map.data+g->map.sectors+20*(unsigned)sector;
    p->entity.body.x=x*65536;p->entity.body.y=y*65536;
    p->entity.body.floor=(int16_t)(v[0]|(unsigned)v[1]<<8);p->entity.body.z=p->entity.body.floor*65536;
    if(ssa_world_insert(&g->world,&p->entity)!=1)return 0;
    p->motion.x=p->entity.body.x;p->motion.y=p->entity.body.y;p->motion.z=p->entity.body.z;
    return 1;
}
int main(void){
    unsigned checks=0,level=0,slot=0,flags=0,observer=0;int result=1;
    FILE *f=fopen("orig/SSA.gba","rb");uint8_t *rom=malloc(0x800000),*bytes=NULL;size_t size=0;SsaCoopSession *s=NULL;
    CHECK(f && rom && fread(rom,1,0x800000,f)==0x800000);fclose(f);f=NULL;
    CHECK(ssa_coop_preview_original(rom,0x800000,2,&bytes,&size,NULL)==1);
    for(level=0;level<=3;level+=3)for(slot=0;slot<2;++slot)for(flags=1;flags<=3;++flags){
        SsaCoopDigest reference;
        for(observer=0;observer<2;++observer){SsaCoopSessionInfo info;SsaCoopMoveCommand cmd[2]={0};
            CHECK(ssa_coop_session_open(&s,bytes,size,level,observer,rom,0x800000,NULL)==1);
            CHECK(ssa_coop_session_lifecycle_start(s,1,0)==1);
            SsaNativeGame *g=ssa_coop_session_game(s);SsaWeaponRuntime *w=slot==observer?&g->weapon:&g->remote_weapons[slot];
            /* Opposite local corpse preferences must not affect respawn or
             * canonical peer state. Only enemy bodies may be retained. */
            SsaSettings prefs=SSA_SETTINGS_DEFAULT;prefs.keep_corpses=observer;
            CHECK(ssa_native_game_apply_view_settings(g,&prefs)==1 && g->keep_corpses==observer);
            CHECK(ssa_native_game_bind_audio(g,NULL)==1 && g->spawn.before_release);
            int initial_floor=g->players[slot].entity.body.floor;
            cmd[slot].controls_enabled=1;cmd[slot].fire_held=flags&1;cmd[slot].fire_pressed=(flags>>1)&1;
            CHECK(ssa_coop_session_step(s,2,0,cmd,2)==1);
            fprintf(stderr,"FIRE map%u slot%u flags%u observer%u latched%u/%u\n",level,slot,flags,observer,w->controller.held,w->controller.pressed);
            /* Explicit fixture death: no input-only claim for this test. */
            g->players[slot].inventory.health=g->players[slot].entity_health=0;
            memset(cmd,0,sizeof cmd);
            for(unsigned tick=1;tick<=301;++tick)CHECK(ssa_coop_session_step(s,2,tick,cmd,2)==1);
            CHECK(ssa_coop_session_respawn(s,2,302,slot)==1);
            CHECK(g->players[slot].inventory.health>0 && !(g->players[slot].motion.movement.flags&0x10));
            for(unsigned body=0;body<g->corpse_count;++body)
                CHECK(g->corpses[body].entity.type>=0xcd && g->corpses[body].entity.type<=0xd8);
            CHECK(g->players[slot].entity.body.floor==initial_floor && g->players[slot].entity.body.z==initial_floor*65536);
            fprintf(stderr,"RESPAWN latched%u/%u attacks%x\n",w->controller.held,w->controller.pressed,g->coop_weapon_attacks);
            CHECK(w->controller.held==0 && w->controller.pressed==0);
            CHECK(ssa_coop_session_info(s,&info)==1);
            for(unsigned tick=302;tick<362;++tick){
                cmd[slot].controls_enabled=1;cmd[slot].keys=0x40;
                CHECK(ssa_coop_session_step(s,info.generation,tick,cmd,2)==1);
            }
            SsaCoopDigest digest;CHECK(ssa_coop_session_digest(s,info.generation,362,&digest)==1);
            if(observer)CHECK(!memcmp(&reference,&digest,sizeof digest));else reference=digest;
            CHECK(ssa_coop_session_close(&s)==1);
        }
    }
    level=3;slot=flags=0;
    for(unsigned hazard=0;hazard<4;++hazard){SsaCoopDigest reference;
        for(observer=0;observer<2;++observer){SsaCoopMoveCommand cmd[2]={0};
            CHECK(ssa_coop_session_open(&s,bytes,size,level,observer,rom,0x800000,NULL)==1);
            CHECK(ssa_coop_session_lifecycle_start(s,1,0)==1);
            SsaNativeGame *g=ssa_coop_session_game(s);
            CHECK(place(g,0,-2048,-2816));
            if(hazard!=3)CHECK(place(g,1,hazard==2?-2048:-2368,-2816));
            /* Original map3's one-shot closing script leaves mover0 locked.
             * The controlled world starts with that same entrance sealed. */
            unsigned door=g->level_runtime.movers.records[0][0]|(unsigned)g->level_runtime.movers.records[0][1]<<8;
            uint8_t *d=g->map.data+g->map.sectors+20*door;uint8_t before[20];memcpy(before,d,20);
            CHECK(d[0]==d[2] && d[1]==d[3] && (g->level_runtime.movers.records[0][14]&4));
            g->players[0].inventory.health=g->players[0].entity_health=0;
            for(unsigned tick=0;tick<301;++tick)CHECK(ssa_coop_session_step(s,2,tick,cmd,2)==1);
            unsigned sectors[2]={(unsigned)g->players[0].entity.sector,(unsigned)g->players[1].entity.sector};
            uint8_t old[2];for(unsigned i=0;i<2;++i)old[i]=g->map.data[g->map.sectors+20*sectors[i]+10];
            if(hazard==1 || hazard==3)for(unsigned i=0;i<(hazard==1?2u:1u);++i)g->map.data[g->map.sectors+20*sectors[i]+10]=255;
            int respawned=ssa_coop_session_respawn(s,2,301,0);
            if(hazard==1){
                /* Both controlled anchors are on this floor: no unsafe fallback
                 * to a pit or sealed initial spawn is allowed. */
                CHECK(respawned==0 && g->players[0].inventory.health==0);
                for(unsigned i=0;i<2;++i)g->map.data[g->map.sectors+20*sectors[i]+10]=old[i];
                CHECK(ssa_coop_session_respawn(s,2,301,0)==1);
            }else CHECK(respawned==1);
            if(hazard<2)CHECK(g->players[0].entity.body.x==-2048*65536 && g->players[0].entity.body.y==-2816*65536);
            else{
                int64_t dx=((int64_t)g->players[0].entity.body.x-g->players[1].entity.body.x)/65536;
                int64_t dy=((int64_t)g->players[0].entity.body.y-g->players[1].entity.body.y)/65536;
                CHECK(dx*dx+dy*dy>=64*64 && dx*dx+dy*dy<=2*384*384);
                if(hazard==3){
                    CHECK(g->players[0].entity.sector!=(int)sectors[0]);
                    g->map.data[g->map.sectors+20*sectors[0]+10]=old[0];
                }
            }
            CHECK(!memcmp(before,d,20)); /* Never open the original door for a test. */
            for(unsigned tick=301;tick<361;++tick)CHECK(ssa_coop_session_step(s,3,tick,cmd,2)==1);
            SsaCoopDigest digest;CHECK(ssa_coop_session_digest(s,3,361,&digest)==1);
            if(observer)CHECK(!memcmp(&reference,&digest,sizeof digest));else reference=digest;
            CHECK(ssa_coop_session_close(&s)==1);
        }
    }
    result=0;
done:
    if(ssa_coop_session_close(&s)!=1)result=1;
    if(f)fclose(f);free(bytes);free(rom);printf("{\"result\":\"%s\",\"checks\":%u}\n",result?"fail":"pass",checks);return result;
}
