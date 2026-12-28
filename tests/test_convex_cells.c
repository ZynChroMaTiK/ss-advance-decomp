#include "ssa/runtime_mod.h"
#include "ssa/room_preview.h"
#include "ssa/pc_renderer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"convex cells line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
    CHECK(f);CHECK(!fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);CHECK(p);
    CHECK(fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
static unsigned u16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static void static_props(SsaNativeGame *g){unsigned i,solid=0;
    CHECK(g->static_prop_count<=SSA_ACTOR_STATIC_LIMIT);
    CHECK(g->plan.object_count==g->custom.count && g->custom.first_slot==0);
    CHECK(g->spawn.pool.active_count==g->custom.count+1);
    for(i=0;i<g->static_prop_count;++i){const SsaEntity *e=&g->static_props[i].entity;
        SsaWorld world={0};SsaEntity prop={0},walker={0};int result;
        CHECK(e->owner==&g->world && e->type==SSA_ENTITY_STATIC_SPRITE);
        {const SsaActorResource *resource=&g->actor_assets.resources[g->static_props[i].animation];
         if(resource->decorative)CHECK(resource->count==resource->directions*resource->frames && resource->count>0 && resource->count<=256);
         else CHECK(resource->count==1);}
        prop.body=e->body;prop.type=e->type;prop.radius=e->radius;
        CHECK(ssa_world_init(&world,&g->map,2));CHECK(ssa_world_insert(&world,&prop));
        walker.body=e->body;walker.body.height=32*65536;walker.radius=65536;walker.type=0xc9;
        result=ssa_world_query(&world,&walker,e->body.x,e->body.y);
        if(result!=(e->radius?0:1))fprintf(stderr,"prop%u radius%d sector%d collision%d\n",i,e->radius/65536,e->sector,result);
        CHECK(result==(e->radius?0:1));solid+=e->radius!=0;
        if(e->radius){walker.body.z=e->body.z+e->body.height+65536;
            CHECK(ssa_world_query(&world,&walker,e->body.x,e->body.y)==1);}
        ssa_world_free(&world);
    }
    printf("props %u, solid %u, simulation slots %u\n",g->static_prop_count,solid,g->spawn.pool.active_count);
}
static void indexed_queries(SsaNativeGame *g){SsaEnemyRay ray={0};SsaMapCollision collision={0};unsigned i;
    uint32_t *index=g->map.block_offsets,seed=1234567;CHECK(index && g->map.block_lines);
    CHECK(ssa_enemy_ray_init(&ray,&g->map)==1);CHECK(ssa_map_collision_init(&collision,&g->map));
    for(i=0;i<256;++i){int32_t x,y,ex,ey,fraction;int a,b;unsigned vertex;
        seed=seed*1664525u+1013904223u;vertex=seed%g->map.vertex_count;
        x=(int16_t)u16(g->map.data+g->map.vertices+4*vertex)*65536;
        y=(int16_t)u16(g->map.data+g->map.vertices+4*vertex+2)*65536;
        seed=seed*1664525u+1013904223u;vertex=seed%g->map.vertex_count;
        ex=(int16_t)u16(g->map.data+g->map.vertices+4*vertex)*65536;
        ey=(int16_t)u16(g->map.data+g->map.vertices+4*vertex+2)*65536;
        ray.traversal.blocking_fraction=0;a=ssa_enemy_ray_query(&ray,x,y,ex,ey);fraction=ray.traversal.blocking_fraction;
        g->map.block_offsets=NULL;ray.traversal.blocking_fraction=0;b=ssa_enemy_ray_query(&ray,x,y,ex,ey);g->map.block_offsets=index;
        if(a<0 || a!=b || fraction!=ray.traversal.blocking_fraction){unsigned q;
            fprintf(stderr,"ray mismatch %d,%d to %d,%d: %d/%d fraction %d/%d\n",x/65536,y/65536,ex/65536,ey/65536,a,b,fraction,ray.traversal.blocking_fraction);
            for(q=0;q<ray.traversal.count;++q)if(ray.traversal.intercepts[q].fraction==ray.traversal.blocking_fraction){const uint8_t *l=g->map.data+g->map.lines+40*ray.traversal.intercepts[q].line;
                fprintf(stderr,"wall %u bounds %d %d %d %d\n",ray.traversal.intercepts[q].line,(int16_t)u16(l+20),(int16_t)u16(l+22),(int16_t)u16(l+18),(int16_t)u16(l+16));}}
        CHECK(a>=0 && a==b && fraction==ray.traversal.blocking_fraction);
        a=ssa_map_query(&collision,x,y,ex,ey,32*65536);g->map.block_offsets=NULL;
        b=ssa_map_query(&collision,x,y,ex,ey,32*65536);g->map.block_offsets=index;
        if(a<0 || a!=b){int block=collision.blocking_line;
            fprintf(stderr,"collision mismatch %d,%d to %d,%d: %d/%d; full heights %d/%d block %d\n",x/65536,y/65536,ex/65536,ey/65536,a,b,collision.floor,collision.ceiling,block);
            ssa_map_query(&collision,x,y,ex,ey,32*65536);
            fprintf(stderr,"indexed heights %d/%d, full blocking wall visited %d\n",collision.floor,collision.ceiling,block>=0?collision.visited[block]:-1);}
        CHECK(a>=0 && a==b);
    }
    CHECK(ssa_enemy_ray_free(&ray)==1);ssa_map_collision_free(&collision);
    printf("PASS 256 indexed/full-list ray and collision comparisons\n");
}
static void boundary_probes(SsaNativeGame *g){unsigned i,probes=0;SsaMapCollision c={0};
    CHECK(ssa_map_collision_init(&c,&g->map));
    for(i=0;i<g->map.line_count;++i){uint8_t *l=g->map.data+g->map.lines+40*i;const uint8_t *v=g->map.data+g->map.vertices+4*u16(l);
        int dx=(int16_t)u16(l+4),dy=(int16_t)u16(l+6),scale=abs(dx)>abs(dy)?abs(dx):abs(dy);
        int32_t mx=((int16_t)u16(v)*2+dx)*32768,my=((int16_t)u16(v+2)*2+dy)*32768;
        int32_t nx=(int32_t)((int64_t)dy*65536/scale),ny=(int32_t)(-(int64_t)dx*65536/scale);
        SsaEntity e=g->players[0].entity;unsigned j,found=0;uint8_t kind[2];
        if(u16(l+26)&4)continue;
        e.body.x=mx+nx;e.body.y=my+ny;
        if(ssa_map_sector(&g->map,e.body.x,e.body.y)<0 || ssa_map_sector(&g->map,mx-64*nx,my-64*ny)>=0)continue;
        ++probes;
        CHECK(ssa_map_query(&c,e.body.x,e.body.y,mx-64*nx,my-64*ny,e.radius)==0);
        /* A boundary switch must still be discovered when the probe ends in
         * void. Temporarily mark this admitted line and restore it afterwards. */
        memcpy(kind,l+36,2);l[36]=2;l[37]=0;
        CHECK(ssa_player_interaction_query_at(&c,&e,mx-64*nx,my-64*ny)==0);
        for(j=0;j<c.special_count;++j)if(c.special_lines[j]==i)found=1;
        memcpy(l+36,kind,2);if(!found)fprintf(stderr,"probe line%u xy%d,%d d%d,%d side%u count%u\n",i,mx/65536,my/65536,dx,dy,u16(l+24),(unsigned)c.special_count);CHECK(found);
    }
    CHECK(probes>0);printf("PASS %u outside-wall collision and switch probes\n",probes);fflush(stdout);
    for(i=0;i<g->map.sector_count;++i)CHECK(ssa_level_runtime_sector(&g->level_runtime,i)==0);
    ssa_map_collision_free(&c);
}
static void place(SsaNativeGame *g,unsigned sector){SsaPlayerSpawn *p=&g->players[0];const uint8_t *leaf=g->map.data+g->map.leaves+8*sector;
    unsigned i,n=u16(leaf),first=u16(leaf+2);int64_t x=0,y=0;int floor=(int16_t)u16(g->map.data+g->map.sectors+20*sector);
    for(i=0;i<n;++i){const uint8_t *seg=g->map.data+g->map.segments+16*(first+i),*v=g->map.data+g->map.vertices+4*u16(seg);x+=(int16_t)u16(v);y+=(int16_t)u16(v+2);}
    CHECK(n>=3);CHECK(ssa_world_remove(&g->world,&p->entity)==1);
    p->entity.body.x=p->motion.x=(int32_t)(x*65536/n);p->entity.body.y=p->motion.y=(int32_t)(y*65536/n);
    p->entity.body.z=p->motion.z=floor*65536;p->entity.body.floor=(int16_t)floor;
    p->entity.body.ceiling=(int16_t)u16(g->map.data+g->map.sectors+20*sector+2);
    p->motion.velocity_z=p->motion.movement.velocity_x=p->motion.movement.velocity_y=0;
    CHECK(ssa_world_insert(&g->world,&p->entity)==1);CHECK(p->entity.sector==(int)sector);
}
int main(int argc,char **argv){SsaRuntimeMod mod={0};size_t rn,zn;uint8_t *rom,*zip;unsigned map,i,t;int bench=argc==4 && !strcmp(argv[3],"--bench");
    CHECK(argc>=3);rom=read_file(argv[1],&rn);zip=read_file(argv[2],&zn);
    for(i=3;!bench && i<(unsigned)argc;++i){SsaRoomPreview room={0};SsaRuntimeMod bad={0};size_t size;uint8_t *data=read_file(argv[i],&size);
        CHECK(ssa_room_preview_load(&room,data,size)==-1 && !room.map.data);
        CHECK(ssa_runtime_mod_load(&bad,data,size,rom,rn)==-1 && !bad.kind);free(data);}
    CHECK(ssa_runtime_mod_load(&mod,zip,zn,rom,rn)==1);CHECK(mod.kind==SSA_MOD_CAMPAIGN && mod.sector_tree && mod.campaign.count>=1 && mod.campaign.count<=16);
    for(map=bench?1:0;map<(bench?2:mod.campaign.count);++map){SsaNativeGame *g=calloc(1,sizeof *g);SsaPcRenderer r={0};SsaBody saved_body;SsaPlayerMotion saved_motion;
        CHECK(g);printf("map%u init\n",map);fflush(stdout);
        {int result=ssa_native_game_init_room(g,rom,rn,mod.campaign.maps[map],mod.campaign.map_sizes[map]);if(result!=1)fprintf(stderr,"init line%u\n",g->error_line);CHECK(result==1);}
        CHECK(g->map.sector_tree && g->map.node_count+1==g->map.leaf_count && g->map.sector_bounds && g->map.leaf_count==g->map.sector_count);
        static_props(g);
        for(i=1;i<256;++i)CHECK(g->preview_palette[g->custom_actor_palette[i]]==g->preview_effect.reference[i]);
        g->damage.god_mode=1;ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
        CHECK(ssa_pc_renderer_resize(&r,480,320)==1);
        if(bench){clock_t begin=clock();double tick,draw;
            for(t=0;t<120;++t)CHECK(ssa_native_game_tick(g)==1);
            tick=1000.0*(clock()-begin)/CLOCKS_PER_SEC/120;begin=clock();
            for(t=0;t<30;++t)CHECK(ssa_pc_renderer_draw(&r,g)==1);
            draw=1000.0*(clock()-begin)/CLOCKS_PER_SEC/30;
            printf("E1M2 simulation %.3f ms/tick, software 480x320 %.3f ms/frame\n",tick,draw);
            ssa_pc_renderer_free(&r);ssa_native_game_free(g);free(g);continue;}
        for(t=0;t<60;++t)CHECK(ssa_native_game_tick(g)==1);
        CHECK(ssa_native_game_draw(g)==1);CHECK(ssa_pc_renderer_draw(&r,g)==1);CHECK(r.wall_pixels>0);
        if(!map){FILE *f=fopen("build/doom-shareware/hangar.ppm","wb");CHECK(f);fprintf(f,"P6\n%u %u\n255\n",r.width,r.height);
            for(i=0;i<r.width*r.height;++i){uint8_t rgb[3]={(uint8_t)(r.pixels[i]>>16),(uint8_t)(r.pixels[i]>>8),(uint8_t)r.pixels[i]};fwrite(rgb,1,3,f);}fclose(f);}
        saved_body=g->players[0].entity.body;saved_motion=g->players[0].motion;
        boundary_probes(g);
        indexed_queries(g);
        CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',1,0)==1);
        for(t=0;t<600;++t){int result;
            if(t==300)CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'D',1,0)==1);
            if(t==450)CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',0,0)==1);
            result=ssa_native_game_tick(g);
            if(result!=1)fprintf(stderr,"wall walk map%u tick%u line%u entry%x slot%u xy%d,%d\n",map,t,g->error_line,g->error_entry,g->error_slot,g->players[0].entity.body.x/65536,g->players[0].entity.body.y/65536);
            CHECK(result==1);}
        CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',0,0)==1);
        CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'D',0,0)==1);
        for(i=0;i<g->map.sector_count;++i)place(g,i);
        CHECK(ssa_world_remove(&g->world,&g->players[0].entity)==1);g->players[0].entity.body=saved_body;g->players[0].motion=saved_motion;
        CHECK(ssa_world_insert(&g->world,&g->players[0].entity)==1);
        for(i=0;i<g->custom.teleport_count;++i){SsaCustomTeleport *tele=&g->custom.teleports[i];g->custom.teleport_cooldown=0;place(g,tele->sector);
            CHECK(ssa_native_game_tick(g)==1);CHECK(g->custom.teleport_cooldown==30);
            CHECK(abs(g->players[0].entity.body.x/65536-tele->x)<4 && abs(g->players[0].entity.body.y/65536-tele->y)<4);}
        CHECK(ssa_world_remove(&g->world,&g->players[0].entity)==1);g->players[0].entity.body=saved_body;g->players[0].motion=saved_motion;
        CHECK(ssa_world_insert(&g->world,&g->players[0].entity)==1);
        /* Exercise the authored exit gate through real pickup contact. Enemy
         * defeat is injected here; this is not a combat/playthrough assertion. */
        for(i=0;i<g->custom.count;++i)if(g->custom.actors[i].type<=16){
            SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];
            g->custom.activated[i]=g->custom.defeated[i]=1;a->entity.body.flags|=0x20;
        }
        {int result=ssa_native_game_tick(g);if(result!=1)fprintf(stderr,"exit gate tick map%u line%u entry%x slot%u sector%d health%d\n",map,g->error_line,g->error_entry,g->error_slot,g->players[0].entity.sector,g->players[0].inventory.health);CHECK(result==1);}
        for(i=0;i<g->custom.count;++i)if(g->custom.actors[i].type==48){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];SsaPlayerSpawn *p=&g->players[0];
            CHECK(g->custom.activated[i]);CHECK(ssa_world_remove(&g->world,&p->entity)==1);
            p->motion.x=p->entity.body.x=a->entity.body.x;p->motion.y=p->entity.body.y=a->entity.body.y;p->motion.z=p->entity.body.z=a->entity.body.z;
            CHECK(ssa_world_insert(&g->world,&p->entity)==1);CHECK(ssa_world_query(&g->world,&p->entity,p->entity.body.x,p->entity.body.y)>=0);
            CHECK(ssa_native_game_tick(g)==1);CHECK(g->custom.ankh_collected);
            mod.campaign.index=map;mod.campaign.active=g;CHECK(ssa_campaign_preview_at_exit(&mod.campaign,g));
        }
        printf("PASS map%u: %u cells, %u lines, %u doors/lifts, %u transports, palette, 660 ticks including forward/diagonal/strafe wall walking, indexed/software draws\n",map,g->map.sector_count,g->map.line_count,g->custom.mover_count,g->custom.teleport_count);fflush(stdout);
        ssa_pc_renderer_free(&r);ssa_native_game_free(g);free(g);
    }
    printf("PASS %u checks\n",checks);ssa_runtime_mod_free(&mod);free(zip);free(rom);return 0;
}
