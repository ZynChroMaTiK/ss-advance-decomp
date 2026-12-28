#include "ssa/native_game.h"
#include "ssa/geometry.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"lava line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void tick(SsaNativeGame *g,unsigned count){while(count--){CHECK(ssa_native_game_tick(g)==1);CHECK(!g->error_line);}}
static void place(SsaNativeGame *g,SsaEntity *e,int32_t x,int32_t y,int height){
    CHECK(ssa_world_remove(&g->world,e)==1);e->body.x=x;e->body.y=y;
    e->body.velocity_x=e->body.velocity_y=e->body.velocity_z=0;
    CHECK(ssa_world_insert(&g->world,e)==1);e->body.z=((int32_t)e->body.floor+height)*65536;
    if(e==&g->players[0].entity){SsaPlayerMotion *m=&g->players[0].motion;
        m->x=x;m->y=y;m->z=e->body.z;m->velocity_z=0;}
}
static void point(SsaNativeGame *g,int sector,int32_t *px,int32_t *py){int x,y;
    for(y=-4096;y<4096;y+=32)for(x=-4096;x<4096;x+=32)
        if(ssa_map_sector(&g->map,x*65536,y*65536)==sector &&
           ssa_map_sector(&g->map,(x-24)*65536,y*65536)==sector &&
           ssa_map_sector(&g->map,(x+24)*65536,y*65536)==sector &&
           ssa_map_sector(&g->map,x*65536,(y-24)*65536)==sector &&
           ssa_map_sector(&g->map,x*65536,(y+24)*65536)==sector){*px=x*65536;*py=y*65536;return;}
    CHECK(0);
}
static void legacy_policy(SsaNativeGame *g){SsaEntity e={0};SsaInventory inv={0};
    SsaPlayerHazards p={0};SsaPlayerHazardGame h={0};int16_t health;uint8_t *s;int32_t hazard=69;
    e.sector=69;s=g->map.data+g->map.sectors+69*20;
    e.body.z=(int32_t)(int16_t)(s[0]|(unsigned)s[1]<<8)*65536;p.entity=&e;p.inventory=&inv;h.level_counter=10;
    inv.health=health=100;CHECK(ssa_player_hazards_apply(&p,&g->map,&h)==0 && inv.health==0);
    CHECK(ssa_enemy_hazards(&e,&health,&g->map,&h)==0 && health==0);
    h.floor_policy=1;inv.health=health=100;
    CHECK(ssa_player_hazards_apply(&p,&g->map,&h)==0 && inv.health==100);
    CHECK(ssa_enemy_hazards(&e,&health,&g->map,&h)==0 && health==100);
    s[10]=255;CHECK(ssa_player_hazards_apply(&p,&g->map,&h)==0 && inv.health==0);
    CHECK(ssa_enemy_hazards(&e,&health,&g->map,&h)==0 && health==0);
    h.floor_policy=2;inv.health=health=100;
    CHECK(ssa_player_hazards_apply(&p,&g->map,&h)==0 && inv.health==100);
    CHECK(ssa_enemy_hazards(&e,&health,&g->map,&h)==0 && health==100);s[10]=35;
    point(g,69,&e.body.x,&e.body.y);h.hazard_sectors=&hazard;h.hazard_count=1;
    CHECK(ssa_player_hazards_apply(&p,&g->map,&h)==0 && inv.health==0);
    CHECK(ssa_enemy_hazards(&e,&health,&g->map,&h)==0 && health==0);
}
int main(int argc,char **argv){FILE *f;uint8_t *rom;SsaNativeGame *g;SsaPlayerSpawn *p;
    unsigned i,slot=100,before,type;int32_t x,y,home_x,home_y;int16_t hp;SsaScriptActor *a;
    CHECK(argc==2 || argc==3);type=argc==3?(unsigned)strtoul(argv[2],NULL,16):0xcd;
    CHECK(type==0xcd || type==0xce || type==0xd1);
    f=fopen(argv[1],"rb");CHECK(f);rom=malloc(0x800000);g=calloc(1,sizeof(*g));CHECK(rom && g);
    CHECK(fread(rom,1,0x800000,f)==0x800000);fclose(f);
    CHECK(ssa_native_game_init(g,rom,0x800000,10)==1);legacy_policy(g);p=&g->players[0];
    home_x=p->entity.body.x;home_y=p->entity.body.y;
    for(i=0;i<100;++i)if(g->spawn.actors[i].owned){
        if(slot==100 && g->spawn.actors[i].entity.type>=0xcd && g->spawn.actors[i].entity.type<=0xd6)slot=i;
        else CHECK(ssa_script_spawn_release(&g->spawn,i)==0);}
    CHECK(slot<100);a=&g->spawn.actors[slot];a->entity.type=(uint16_t)type;
    g->damage.god_mode=1;tick(g,128);CHECK(a->activation.state);
    memset(g->enemy_speeds,0,sizeof g->enemy_speeds);
    point(g,69,&x,&y);place(g,&a->entity,x,y,0);a->activation.health=100;a->entity.body.flags&=~1u;
    g->damage.difficulty=3;g->lava_ticks=0;tick(g,29);CHECK(a->activation.health==100);
    tick(g,1);CHECK(a->activation.health==90);tick(g,30);CHECK(a->activation.health==80);
    for(i=0;i<30;++i){place(g,&a->entity,x,y,64);tick(g,1);}CHECK(a->activation.health==80);
    place(g,&a->entity,x,y,0);
    /* Player on the other real Praetorian Fort pool, away from the enemy. */
    point(g,75,&x,&y);place(g,&p->entity,x,y,0);g->damage.god_mode=0;
    p->inventory.health=100;p->inventory.stat_c4=p->inventory.stat_c6=0;p->entity.body.flags&=~1u;
    g->lava_ticks=0;tick(g,29);CHECK(p->inventory.health==100);tick(g,1);
    CHECK(p->inventory.health==90);
    tick(g,30);CHECK(p->inventory.health==80 && p->entity_health==80);
    /* Pauses do not advance the damage clock. */
    before=g->lava_ticks;hp=p->inventory.health;g->frame_game.flags|=1;tick(g,65);
    CHECK(g->lava_ticks==before && p->inventory.health==hp);g->frame_game.flags&=~1u;
    /* Airborne and dry-floor bodies are safe. */
    g->lava_ticks=29;place(g,&p->entity,x,y,48);tick(g,1);CHECK(p->inventory.health==hp);
    place(g,&p->entity,home_x,home_y,0);tick(g,60);CHECK(p->inventory.health==hp);
    /* Authored material tags override even palette35/255; no palette dependence. */
    g->custom.architecture=1;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);
    place(g,&p->entity,x,y,0);g->lava_ticks=29;tick(g,1);CHECK(p->inventory.health==hp);
    g->custom.surfaces[75]=1;g->lava_ticks=29;tick(g,1);CHECK(p->inventory.health==hp);
    g->custom.surfaces[75]=2;g->map.data[g->map.sectors+75*20+10]=4;
    g->lava_ticks=29;tick(g,1);CHECK(p->inventory.health==hp-10);
    tick(g,30);p->inventory.stat_c4=100;g->lava_ticks=29;p->entity.body.flags&=~1u;hp=p->inventory.health;
    tick(g,1);CHECK(p->inventory.health==hp-5 && p->inventory.stat_c4==80);
    /* Environmental deaths update enemy statistics, but not weapon accuracy or score. */
    g->custom.surfaces[69]=2;a->activation.health=5;a->entity.body.flags&=~1u;
    before=g->damage.enemy_kills[type-0xcd];g->lava_ticks=29;tick(g,1);
    CHECK(a->activation.health==0 && g->damage.enemy_kills[type-0xcd]==before+1);CHECK(!g->score);
    p->inventory.health=5;p->inventory.stat_c4=0;p->entity.body.flags&=~1u;g->lava_ticks=29;
    tick(g,1);CHECK(p->inventory.health==0);tick(g,1);CHECK(p->motion.movement.flags&0x10);
    ssa_native_game_free(g);free(g);
    for(i=12;i<16;++i){SsaMapAssets m={0};unsigned s,n=0;CHECK(ssa_map_assets_load(&m,rom,0x800000,i));
        for(s=0;s<m.sector_count;++s)if(m.data[m.sectors+s*20+10]==35)++n;
        CHECK(!n);ssa_map_assets_free(&m);}
    free(rom);printf("{\"checks\":%u,\"enemy_type\":%u,\"lava_sectors\":[69,75],\"arena_lava_sectors\":0}\n",checks,type);return 0;
}
