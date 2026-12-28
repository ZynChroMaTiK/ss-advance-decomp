#include "ssa/runtime_mod.h"
#include "ssa/netricsa.h"
#include "ssa/map_view.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"custom gameplay line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *name,size_t *size){FILE *f=fopen(name,"rb");long n;uint8_t *p;
    CHECK(f);CHECK(!fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);CHECK(p);
    CHECK(fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
static unsigned read16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static void architecture_check(const uint8_t *rom,size_t rn,const SsaCampaignPreview *c,unsigned index){
    SsaNativeGame *g=calloc(1,sizeof *g);unsigned s,i,k,pillars=0,water=0,lava=0;SsaPlayerSpawn *p;
    CHECK(g && ssa_native_game_init_room(g,rom,rn,c->maps[index],c->map_sizes[index])==1);
    if(!g->custom.architecture){ssa_native_game_free(g);free(g);return;}
    CHECK(g->map.sector_count>16);p=&g->players[0];
    for(i=0;i<g->map.line_count;++i){const uint8_t *l=g->map.data+g->map.lines+40*i,*v,*w,*side;unsigned texture;
        int ax,ay,bx,by,dx,dy,mx,my;
        if(read16(l+14)!=65535)continue;side=g->map.data+g->map.sides+12*read16(l+8);texture=read16(side+6);
        if(texture>=g->map.texture_count || memcmp(g->map.data+g->map.textures+16*texture,"PILLAR",6))continue;
        v=g->map.data+g->map.vertices+4*read16(l);w=g->map.data+g->map.vertices+4*read16(l+2);
        ax=(int16_t)read16(v);ay=(int16_t)read16(v+2);bx=(int16_t)read16(w);by=(int16_t)read16(w+2);
        dx=bx-ax;dy=by-ay;if(abs(dx)+abs(dy)!=64 || (dx && dy))continue;
        mx=(ax+bx)/2;my=(ay+by)/2;dx/=64;dy/=64;
        CHECK(ssa_map_query(&g->world.collision,(mx+dy*16)*65536,(my-dx*16)*65536,(mx-dy*8)*65536,(my+dx*8)*65536,4*65536)==0);++pillars;
    }
    CHECK(pillars>=8);
    for(k=1;k<=2;++k)for(s=0;s<g->map.sector_count;++s)if(g->custom.surfaces[s]==k){
        int x=0,y=0,n=0,floor;unsigned color=g->map.data[g->map.sectors+20*s+10];
        CHECK(!!g->surface_decals.water_floor[color]==(k==1));
        for(i=0;i<g->map.line_count;++i){const uint8_t *l=g->map.data+g->map.lines+40*i;unsigned side;
            for(side=0;side<2;++side)if(read16(l+12+2*side)==s){const uint8_t *v=g->map.data+g->map.vertices+4*read16(l+2*side);x+=(int16_t)read16(v);y+=(int16_t)read16(v+2);++n;}}
        CHECK(n>=4);x/=n;y/=n;floor=(int16_t)read16(g->map.data+g->map.sectors+20*s);
        CHECK(ssa_world_remove(&g->world,&p->entity));
        p->entity.body.x=p->motion.x=x*65536;p->entity.body.y=p->motion.y=y*65536;
        p->entity.body.z=p->motion.z=(floor+(k==2?64:0))*65536;p->entity.body.floor=(int16_t)floor;
        p->motion.velocity_z=p->motion.movement.velocity_x=p->motion.movement.velocity_y=0;p->inventory.health=100;
        CHECK(ssa_world_insert(&g->world,&p->entity));CHECK(p->entity.sector==s);
        CHECK(ssa_native_game_tick(g)==1);CHECK(p->inventory.health==100);
        if(k==2){p->entity.body.z=p->motion.z=floor*65536;CHECK(ssa_native_game_tick(g)==1);CHECK(p->inventory.health==0);++lava;}else ++water;
    }
    CHECK(water && lava);ssa_native_game_free(g);free(g);
}
static void stairs_check(const uint8_t *rom,size_t rn,const SsaCampaignPreview *c,unsigned index){
    SsaNativeGame *g=calloc(1,sizeof *g);SsaPlayerSpawn *p;unsigned first,i,k,seen=0,t,dir;int xmin=8192,xmax=-8192,ymin=8192,ymax=-8192,sector,floor;
    CHECK(g && ssa_native_game_init_room(g,rom,rn,c->maps[index],c->map_sizes[index])==1);
    first=g->map.sector_count-3;
    /* Gallery revision marks stairs by their contiguous 16-unit floor rises.
     * Older example revisions retain their existing focused checks. */
    if((int16_t)read16(g->map.data+g->map.sectors+20*(first+1))-(int16_t)read16(g->map.data+g->map.sectors+20*first)!=16){ssa_native_game_free(g);free(g);return;}
    for(i=0;i<g->map.line_count;++i){const uint8_t *l=g->map.data+g->map.lines+40*i;
        if(read16(l+12)<first && (read16(l+14)<first || read16(l+14)==65535))continue;
        for(k=0;k<2;++k){const uint8_t *v=g->map.data+g->map.vertices+4*read16(l+2*k);int x=(int16_t)read16(v),y=(int16_t)read16(v+2);
            if(x<xmin)xmin=x;if(x>xmax)xmax=x;if(y<ymin)ymin=y;if(y>ymax)ymax=y;}}
    p=&g->players[0];g->damage.god_mode=1;
    /* Isolate stair geometry from roaming encounter bodies. Enlarged rooms
     * change when enemies arrive at the route; combat is checked separately. */
    for(i=0;i<g->custom.count;++i)g->custom.actors[i].delay=65535;
    ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
    CHECK(ssa_world_remove(&g->world,&p->entity));p->entity.body.x=p->motion.x=(xmin-64)*65536;
    p->entity.body.y=p->motion.y=(ymin+ymax)/2*65536;sector=ssa_map_sector(&g->map,p->motion.x,p->motion.y);CHECK(sector>=0 && (unsigned)sector<first);
    floor=(int16_t)read16(g->map.data+g->map.sectors+20*sector);p->entity.body.floor=(int16_t)floor;p->entity.body.z=p->motion.z=floor*65536;
    p->motion.velocity_z=0;p->motion.movement.velocity_x=p->motion.movement.velocity_y=0;
    CHECK(ssa_world_insert(&g->world,&p->entity));
    for(dir=0;dir<2;++dir){
        p->motion.movement.heading=(uint16_t)(dir?49152:16384);p->motion.facing=(uint8_t)(dir?192:64);
        CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',1,0)==1);
        for(t=0;t<240;++t){CHECK(ssa_native_game_tick(g)==1);
            CHECK(p->inventory.health>0);
            if(p->entity.sector>=first && p->entity.sector<first+3)seen|=1u<<(p->entity.sector-first);
            if(dir?p->motion.x<=(xmin-48)*65536:p->motion.x>=(xmax-64)*65536)break;
        }
        if(t==240)fprintf(stderr,"stair map%u dir%u stopped at%d,%d z%d sector%d target%d..%d\n",index,dir,p->motion.x/65536,p->motion.y/65536,p->motion.z/65536,p->entity.sector,xmin,xmax);
        CHECK(t<240 && seen==7);CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',0,0)==1);
        p->motion.movement.velocity_x=p->motion.movement.velocity_y=0;
    }
    ssa_native_game_free(g);free(g);
}
static void prop_shots(SsaNativeGame *g){unsigned i;
    for(i=0;i<g->custom.first_slot;++i){SsaEntity *prop=&g->spawn.actors[i].entity,probe={0},target={0};SsaWeaponHit hit;
        if(!prop->radius)continue;
        probe.body=prop->body;probe.radius=8*65536;probe.type=0xc9;
        CHECK(ssa_world_query(&g->world,&probe,prop->body.x,prop->body.y)==0 && g->world.blocking_entity==prop);
        probe.type=0x65;CHECK(ssa_world_query(&g->world,&probe,prop->body.x,prop->body.y)==1);
        /* Keep both probes close to the trunk: entrance vegetation can stand
         * beside a closed door, which correctly stops a longer test ray. */
        probe.body.x-=40*65536;probe.body.height=64*65536;probe.body.flags=2;probe.type=0xc9;
        target=probe;target.type=0xcd;target.body.x+=80*65536;
        CHECK(ssa_world_insert(&g->world,&probe));CHECK(ssa_world_insert(&g->world,&target));
        {int result=ssa_weapon_hit_query_unlimited(&g->camera_trace,&probe,16384,32*65536,0,&hit,1);
        if(result!=1 || hit.target!=&target)fprintf(stderr,"prop shot %s prop%d,%d z%d source%d target%d hit%d,%d,%d impact%u target=%p expected=%p\n",g->custom.title,prop->body.x/65536,prop->body.y/65536,prop->body.z/65536,probe.body.x/65536,target.body.x/65536,hit.x/65536,hit.y/65536,hit.z/65536,hit.impact,(void*)hit.target,(void*)&target);
        CHECK(result==1 && hit.target==&target);}
        CHECK(ssa_world_remove(&g->world,&target));CHECK(ssa_world_remove(&g->world,&probe));return;
    }
    CHECK(0);
}
static void target_enemy(SsaNativeGame *g,SsaScriptActor *a){
    static const int dx[4]={-1,0,1,0},dy[4]={0,-1,0,1};
    static const uint16_t heading[4]={16384,0,49152,32768};
    unsigned side,found=0;int32_t distance=a->entity.radius+16*65536;
    CHECK(a->entity.body.height>0 && a->entity.radius>0 && a->activation.health>0);
    CHECK((a->entity.body.flags&0x82)==2);
    for(side=0;side<4 && !found;++side){SsaEntity probe={0};SsaWeaponHit hit;
        probe.type=0xc9;probe.body=a->entity.body;
        probe.body.x+=dx[side]*distance;probe.body.y+=dy[side]*distance;
        /* Floor borders can split an open room into narrow sectors. A valid
         * shot across their portal must count just like a same-sector shot. */
        if(ssa_map_sector(&g->map,probe.body.x,probe.body.y)<0)continue;
        CHECK(ssa_weapon_hit_query_free(&g->camera_trace,&probe,heading[side],
            a->entity.body.height/2,distance+128*65536,0,&hit)==1);
        found=hit.target==&a->entity;
    }
    if(!found)fprintf(stderr,"enemy target %s type%u at%d,%d sector%d radius%d\n",g->custom.title,a->entity.type,a->entity.body.x/65536,a->entity.body.y/65536,a->entity.sector,a->entity.radius/65536);
    CHECK(found);
}
static void ride_lift(SsaNativeGame *g){SsaPlayerSpawn *p=&g->players[0];SsaPlayerMotion saved=p->motion;unsigned i,t;int low=9999,high=-9999;
    CHECK(g->custom.mover_count==2);
    for(i=0;i<2;++i)if(g->custom.movers[i].kind){SsaCustomMover *v=&g->custom.movers[i];
        const uint8_t *s=g->map.data+g->map.sectors+20*v->sector;int floor=(int16_t)(s[0]|s[1]<<8);
        CHECK(ssa_world_remove(&g->world,&p->entity));
        p->entity.body.x=p->motion.x=v->x*65536;p->entity.body.y=p->motion.y=v->y*65536;
        p->entity.body.z=p->motion.z=floor*65536;p->motion.velocity_z=0;
        p->motion.movement.velocity_x=p->motion.movement.velocity_y=0;
        CHECK(ssa_world_insert(&g->world,&p->entity));
        for(t=0;t<800;++t){int z;p->inventory.health=200;CHECK(ssa_native_game_tick(g)==1);z=p->entity.body.z/65536;if(z<low)low=z;if(z>high)high=z;}
        if(!(low<=v->lower+4 && high>=v->upper-2))fprintf(stderr,"lift %s sector%u bounds%d..%d rider%d..%d actualsector%d floor%d bodyfloor%d flags%x\n",g->custom.title,v->sector,v->lower,v->upper,low,high,p->entity.sector,(int16_t)(s[0]|s[1]<<8),p->entity.body.floor,p->motion.movement.flags);
        CHECK(low<=v->lower+4 && high>=v->upper-2);CHECK(p->entity.sector==v->sector);
    }
    CHECK(ssa_world_remove(&g->world,&p->entity));p->motion=saved;
    p->entity.body.x=saved.x;p->entity.body.y=saved.y;p->entity.body.z=saved.z;CHECK(ssa_world_insert(&g->world,&p->entity));
}
static void switch_check(SsaNativeGame *g){SsaPlayerSpawn *p=&g->players[0];SsaPlayerMotion saved=p->motion;
    const SsaCustomSwitch *sw=&g->custom.switches[0];const uint8_t *l=g->map.data+g->map.lines+40*sw->line;
    const uint8_t *a=g->map.data+g->map.vertices+4*(l[0]|l[1]<<8),*b=g->map.data+g->map.vertices+4*(l[2]|l[3]<<8);
    const uint8_t *sd=g->map.data+g->map.sides+12*(l[8]|l[9]<<8);int ax=(int16_t)(a[0]|a[1]<<8),ay=(int16_t)(a[2]|a[3]<<8);
    int bx=(int16_t)(b[0]|b[1]<<8),by=(int16_t)(b[2]|b[3]<<8),dx=bx-ax,dy=by-ay;unsigned t,j;
    CHECK(g->custom.switch_count==1 && !g->custom.switches_on && !g->custom.unlocked_movers);
    {const uint8_t *s=g->map.data+g->map.sectors+20*g->custom.movers[0].sector;
     CHECK((int16_t)(s[2]|s[3]<<8)==g->custom.movers[0].lower);}
    CHECK((sd[6]|sd[7]<<8)==sw->off_texture);
    CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'E',1,0)==1);CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'E',0,0)==1);
    CHECK(ssa_native_game_tick(g)==1);CHECK(!g->custom.switches_on); /* Out of reach. */
    CHECK(!dy && dx); /* Example panel is on a horizontal entrance wall. */
    CHECK(ssa_world_remove(&g->world,&p->entity));
    p->entity.body.x=p->motion.x=(ax+bx)/2*65536;p->entity.body.y=p->motion.y=(ay+(dx>0?-48:48))*65536;
    p->motion.velocity_z=0;p->motion.movement.velocity_x=p->motion.movement.velocity_y=0;
    p->motion.movement.heading=(uint16_t)(dx>0?0:32768);p->motion.facing=(uint8_t)(dx>0?0:128);
    CHECK(ssa_world_insert(&g->world,&p->entity));CHECK(ssa_native_game_tick(g)==1);CHECK(g->hud_use_available);
    CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'E',1,0)==1);CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'E',0,0)==1);
    CHECK(ssa_native_game_tick(g)==1);CHECK(g->custom.switches_on==1 && g->custom.unlocked_movers==sw->movers);
    CHECK((sd[6]|sd[7]<<8)==sw->on_texture && !g->hud_use_available);
    for(j=0;j<g->custom.count;++j)if(g->custom.actor_switch[j])CHECK(!g->custom.activated[j]);
    for(t=0;t<150;++t){p->inventory.health=200;CHECK(ssa_native_game_tick(g)==1);}
    for(j=0;j<g->custom.count;++j)if(g->custom.actor_switch[j])CHECK(g->custom.activated[j]);
    CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'E',1,0)==1);CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'E',0,0)==1);
    CHECK(ssa_native_game_tick(g)==1);CHECK(g->custom.switches_on==1); /* One-shot latch. */
    CHECK(ssa_world_remove(&g->world,&p->entity));p->motion=saved;
    p->entity.body.x=saved.x;p->entity.body.y=saved.y;p->entity.body.z=saved.z;CHECK(ssa_world_insert(&g->world,&p->entity));
}
static void door_check(SsaNativeGame *g){SsaPlayerSpawn *p=&g->players[0];SsaPlayerMotion saved=p->motion;SsaCustomMover *v=&g->custom.movers[0];
    unsigned mode,t;const uint8_t *s=g->map.data+g->map.sectors+20*v->sector;
    for(mode=0;mode<2;++mode){int x,y,bx=0,by=0,sector=-1,best=mode?-1:2147483647;
        for(y=-1024;y<2048;y+=64)for(x=0;x<4096;x+=64){int cell=ssa_map_sector(&g->map,x*65536,y*65536),d=(x-v->x)*(x-v->x)+(y-v->y)*(y-v->y);
            if(cell<0 || cell==v->sector || cell==g->custom.movers[1].sector)continue;
            if((!mode && d<best) || (mode && d>best)){best=d;bx=x;by=y;sector=cell;}}
        CHECK(sector>=0 && (mode?best>v->radius*v->radius:best<v->radius*v->radius));
        CHECK(ssa_world_remove(&g->world,&p->entity));p->entity.body.x=p->motion.x=bx*65536;p->entity.body.y=p->motion.y=by*65536;
        {const uint8_t *floor=g->map.data+g->map.sectors+20*sector;p->entity.body.z=p->motion.z=(int16_t)(floor[0]|floor[1]<<8)*65536;}
        p->motion.velocity_z=0;p->motion.movement.velocity_x=p->motion.movement.velocity_y=0;
        CHECK(ssa_world_insert(&g->world,&p->entity));
        for(t=0;t<v->wait+230u;++t){p->inventory.health=200;CHECK(ssa_native_game_tick(g)==1);}
        if((int16_t)(s[2]|s[3]<<8)!=((g->custom.controlled_movers&1)?v->upper:mode?v->lower:v->upper))fprintf(stderr,"door %s did not reach expected endpoint\n",g->custom.title);
        CHECK((int16_t)(s[2]|s[3]<<8)==((g->custom.controlled_movers&1)?v->upper:mode?v->lower:v->upper));
        CHECK(!(g->level_runtime.movers.records[0][14]&8));CHECK(!g->audio_movers[0]);
    }
    CHECK(ssa_world_remove(&g->world,&p->entity));p->motion=saved;
    p->entity.body.x=saved.x;p->entity.body.y=saved.y;p->entity.body.z=saved.z;CHECK(ssa_world_insert(&g->world,&p->entity));
}
static void wake_enemy(SsaNativeGame *g,SsaScriptActor *a){SsaPlayerSpawn *p=&g->players[0];SsaPlayerMotion saved=p->motion;int dx,dy,x=0,y=0,found=0;unsigned t;
    for(dy=-192;dy<=192 && !found;dy+=64)for(dx=-192;dx<=192;++dx){
        if(dx*dx+dy*dy<128*128)continue;x=a->entity.body.x+dx*65536;y=a->entity.body.y+dy*65536;
        if(ssa_map_sector(&g->map,x,y)==a->entity.sector){found=1;break;}}
    CHECK(found);CHECK(ssa_world_remove(&g->world,&p->entity));
    p->entity.body.x=p->motion.x=x;p->entity.body.y=p->motion.y=y;p->entity.body.z=p->motion.z=a->entity.body.z;
    p->motion.velocity_z=0;p->motion.movement.velocity_x=p->motion.movement.velocity_y=0;
    CHECK(ssa_world_insert(&g->world,&p->entity));
    for(t=0;t<120 && !(a->activation.health>0 && (a->entity.body.flags&2));++t){p->inventory.health=200;CHECK(ssa_native_game_tick(g)==1);}
    CHECK(a->activation.health>0 && (a->entity.body.flags&2));CHECK(ssa_world_remove(&g->world,&p->entity));p->motion=saved;
    p->entity.body.x=saved.x;p->entity.body.y=saved.y;p->entity.body.z=saved.z;CHECK(ssa_world_insert(&g->world,&p->entity));
}
int main(int argc,char **argv){SsaRuntimeMod *mod=calloc(1,sizeof(*mod));size_t rn,zn;uint8_t *rom,*zip;unsigned i,j,total=0;
    CHECK(argc>=3 && mod);rom=read_file(argv[1],&rn);zip=read_file(argv[2],&zn);
    for(i=3;i<(unsigned)argc;++i){size_t n;uint8_t *bad=read_file(argv[i],&n);CHECK(ssa_runtime_mod_load(mod,bad,n,rom,rn)==-1 && !mod->campaign.storage);free(bad);}
    CHECK(ssa_runtime_mod_load(mod,zip,zn,rom,rn)==1);CHECK(mod->gameplay && mod->campaign.count==6);
    for(i=0;i<6;++i)stairs_check(rom,rn,&mod->campaign,i);
    for(i=0;i<6;++i)architecture_check(rom,rn,&mod->campaign,i);
    for(i=0;i<6;++i){SsaNativeGame *g=calloc(1,sizeof(*g));SsaNetricsa *net=calloc(1,sizeof(*net));SsaNetricsaData data={0};
        uint16_t screen[240*160];SsaCampaignPreview *c=&mod->campaign;
        CHECK(g && net);c->index=i;c->active=NULL;c->has_entry=0;
        CHECK(ssa_campaign_preview_begin(c,g,rom,rn)==1);CHECK(g->custom.enabled && g->custom.sky && g->custom.loadout);
        /* Reserved actors must not look like invulnerable enemies/unpickable
         * items before their encounter condition. All renderers honor bit80. */
        for(j=0;j<g->custom.count;++j){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+j];
            CHECK(!g->custom.activated[j]);CHECK(a->entity.type==0);
            CHECK((a->entity.body.flags&0xa0)==0xa0 && a->script.flags==a->entity.body.flags);
            CHECK(!a->activation.health && !a->entity.radius && !a->entity.body.height);
        }
        CHECK(g->players[0].inventory.weapons==g->custom.weapons && g->gameplay.weapon.current==g->custom.selected);
        for(j=0;j<256;++j){unsigned off=(i<3?0x454a5c:0x454c5c)+2*j;CHECK(g->preview_palette[j]==(rom[off]|rom[off+1]<<8));}
        CHECK(!memcmp(g->sky.pixels[0],g->custom.sky_pixels,640));
        CHECK(ssa_campaign_preview_checkpoint(c,g)==1);
        data.weapon_entries=g->custom.weapons;data.rows.weapons[0].owned=1;
        data.custom_tactical=g->custom.tactical;data.custom_strategic=g->custom.strategic;
        CHECK(ssa_netricsa_init(net,rom,rn,0,&data)==1);CHECK(net->text[0]==g->custom.tactical);
        CHECK(ssa_netricsa_draw(net,screen,240*160)==1);
        prop_shots(g);
        ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
        /* Authored health must be installed in the activation frame, before
         * later actors/projectiles can damage the new enemy. */
        CHECK(ssa_native_game_tick(g)==1);
        {unsigned active=0;for(j=0;j<g->custom.count;++j)if(g->custom.actors[j].type<=16 && g->custom.activated[j]){
            SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+j];
            if(a->activation.state && (a->entity.body.flags&2)){CHECK(a->activation.health==ssa_enemy_initial_health(a->entity.type));++active;}}
            CHECK(active>0);}
        for(j=0;j<120;++j){int r;g->players[0].inventory.health=200;r=ssa_native_game_tick(g);if(r!=1)fprintf(stderr,"map%u tick%u error line%u entry%x slot%u\n",i,j,g->error_line,g->error_entry,g->error_slot);CHECK(r==1);}
        for(j=0;j<g->custom.count;++j){SsaCustomActor *a=&g->custom.actors[j];unsigned slot=g->custom.first_slot+j;
            if(a->sector==65535 && !a->kills && !a->delay){CHECK(g->custom.activated[j]);if(a->type<=16){CHECK(g->spawn.actors[slot].activation.health>0);++total;}}
            else {CHECK(!g->custom.activated[j]);CHECK(g->spawn.actors[slot].entity.body.flags&0x80);}
        }
        /* Trigger a dormant encounter through its authored sector and wait its
         * delay. No scripted actor is made active by the renderer. */
        if(g->custom.switch_count)switch_check(g);
        for(j=0;j<g->custom.count;++j)if(g->custom.actors[j].sector!=65535){unsigned t;
            g->players[0].entity.sector=(int16_t)g->custom.actors[j].sector;
            CHECK(ssa_native_game_tick(g)==1);CHECK(!g->custom.activated[j]);
            for(t=0;t<g->custom.actors[j].delay+1u;++t){g->players[0].inventory.health=200;CHECK(ssa_native_game_tick(g)==1);}
            CHECK(g->custom.activated[j]);
            CHECK(!(g->spawn.actors[g->custom.first_slot+j].entity.body.flags&0xa0));
        }
        /* Damage goes through recovered combat and updates discoveries/rewards. */
        for(j=0;j<g->custom.count;++j)if(g->custom.actors[j].type<=16){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+j];
            if(a->owned && !g->custom.defeated[j] && (!a->activation.health || !(a->entity.body.flags&2)))wake_enemy(g,a);
            if(a->owned && a->activation.health>0){unsigned tries;
                if(a->entity.body.flags&2)target_enemy(g,a);
                for(tries=0;tries<180 && a->owned && a->activation.health>0;++tries){
                    CHECK(ssa_combat_runtime_damage(&g->combat,&a->entity,&g->players[0].entity,NULL,30000,&g->combat_ops)==0);
                    g->players[0].inventory.health=200;CHECK(ssa_native_game_tick(g)==1);
                }
                CHECK(!a->owned || a->activation.health==0);
            }
        }
        CHECK(ssa_native_game_tick(g)==1);
        if(i==5){unsigned ankhs=0;
            for(j=0;j<g->custom.count;++j)if(g->custom.actors[j].type==48){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+j];
                CHECK(g->custom.activated[j]);CHECK(a->entity.type==0xe1 && a->animation==0x3f);
                CHECK(!(a->entity.body.flags&0xa0));++ankhs;
            }CHECK(ankhs==1);
        }
        {SsaNetricsaJournal journal;CHECK(ssa_native_game_netricsa_entries(&journal,g)==1);CHECK(journal.enemies!=0);}
        /* Isolate pickup contacts from corpses/projectiles left by the combat probe. */
        for(j=0;j<100;++j)if(g->spawn.actors[j].owned && g->spawn.actors[j].entity.type!=0xe1)g->spawn.actors[j].entity.body.flags|=0x20;
        ride_lift(g);
        door_check(g);
        /* Real world-query pickup contacts, including the final golden ankh. */
        for(j=0;j<g->custom.count;++j)if(g->custom.actors[j].type>16){unsigned slot=g->custom.first_slot+j;SsaScriptActor *a=&g->spawn.actors[slot];
            if(a->owned && g->custom.activated[j]){int32_t oldz=g->players[0].entity.body.z,oldx=g->players[0].entity.body.x,oldy=g->players[0].entity.body.y;unsigned before=g->pickup.game.collected;
                g->players[0].inventory.health=1;g->players[0].inventory.stat_c4=0;
                CHECK(ssa_world_remove(&g->world,&g->players[0].entity));
                g->players[0].entity.body.x=a->entity.body.x;g->players[0].entity.body.y=a->entity.body.y;g->players[0].entity.body.z=a->entity.body.z;
                CHECK(ssa_world_insert(&g->world,&g->players[0].entity));
                CHECK(ssa_world_query(&g->world,&g->players[0].entity,a->entity.body.x,a->entity.body.y)>=0);
                CHECK(ssa_world_remove(&g->world,&g->players[0].entity));
                g->players[0].entity.body.x=oldx;g->players[0].entity.body.y=oldy;g->players[0].entity.body.z=oldz;
                CHECK(ssa_world_insert(&g->world,&g->players[0].entity));
                if(g->pickup.game.collected<=before)fprintf(stderr,"pickup map%u type%u flags%x animation%x at%d,%d failed%u\n",i,g->custom.actors[j].type,a->entity.body.flags,a->animation,g->custom.actors[j].x,g->custom.actors[j].y,g->pickup.failed);
                if(g->pickup.game.collected<=before)fprintf(stderr,"player type%x flags%x radius%d health%d pending%u weapons%x slot%u owned%u\n",g->players[0].entity.type,g->players[0].entity.body.flags,g->players[0].entity.radius,g->players[0].inventory.health,g->players[0].inventory.pending_count,g->players[0].inventory.weapons,slot,a->owned);
                CHECK(g->pickup.game.collected>before);
            }
        }
        g->players[0].inventory.health=200;CHECK(ssa_native_game_tick(g)==1);
        if(i==5){CHECK(g->custom.ankh_collected);CHECK(ssa_campaign_preview_at_exit(c,g));}
        else{SsaNativeGame *next=calloc(1,sizeof(*next));uint8_t checkpoint[128];SsaCampaignPreview resumed=*c;
            CHECK(next);g->players[0].entity.sector=(int16_t)c->exits[i];
            CHECK(ssa_campaign_preview_advance(c,g,next)==1);CHECK(c->entry.journal.enemies!=0);
            CHECK(ssa_campaign_checkpoint_encode(c,checkpoint,128)==1 && !memcmp(checkpoint,"SSACPS02",8));
            resumed.active=NULL;CHECK(ssa_campaign_checkpoint_decode(&resumed,checkpoint,128)==1);
            CHECK(resumed.entry.journal.enemies==c->entry.journal.enemies);
            ssa_native_game_free(next);free(next);
        }
        ssa_native_game_free(g);free(g);free(net);c->active=NULL;
    }
    CHECK(total>10);printf("PASS custom gameplay: %u checks, 6 maps, %u initial enemies, prop shots, lift passengers, loadouts, skies, palettes, NETRICSA and ankh gate\n",checks,total);
    ssa_runtime_mod_free(mod);free(mod);free(rom);free(zip);return 0;
}

