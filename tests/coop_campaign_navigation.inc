static unsigned bot_slot;
static SsaPlayerRuntime *bot_runtime(SsaNativeGame *g){return bot_slot==g->local_player?&g->player:&g->remote_players[bot_slot];}
static SsaPlayerGameplay *bot_gameplay(SsaNativeGame *g){return bot_slot==g->local_player?&g->gameplay:&g->remote_gameplay[bot_slot];}
/* Read-only navigation helpers copied from the established solo campaign
 * fixtures. Planning collision bodies/maps are private copies. */
static int16_t s16(const uint8_t *p){return (int16_t)(p[0]|p[1]<<8);}
static int absn(int n){return n<0?-n:n;}
static unsigned width,height;static int ox,oy;static int *prev,*queue;
static SsaMapCollision collision;
static SsaMapAssets planner;
static SsaWeaponAim sight;
static unsigned route_avoid_hazards;
static int32_t route_clearance;
static int route_step=64;
static int route_goal_gap;
static int route_nearest_x,route_nearest_y;
static unsigned route_allow_jump;
static const SsaLevelScript *route_script_guard;
static int route_floor_safe(const SsaMapAssets *map,int32_t x,int32_t y,int floor){
 int sector;unsigned texture;
 if(!route_avoid_hazards)return 1;
 sector=ssa_map_sector(map,x,y);
 if(sector<0)return 0;
 if(route_script_guard && (unsigned)sector<256 &&
    ((uint16_t)s16(map->data+map->sectors+(unsigned)sector*20+16)&0x100) &&
    !route_script_guard->visited[sector])return 0;
 texture=map->data[map->sectors+(unsigned)sector*20+10];
 (void)floor;
 return texture!=35 && texture!=255;
}
static int route_body_supported(const SsaMapAssets *map,const SsaBody *body,int escaping){
 int sector;
 if(route_floor_safe(map,body->x,body->y,body->floor))return 1;
 sector=ssa_map_sector(map,body->x,body->y);
 return escaping && sector>=0 && body->floor>s16(map->data+map->sectors+(unsigned)sector*20);
}
static uint8_t *route_edges;static size_t route_cells;static uint64_t route_signature;
static int route_tree_start=-1,route_tree_count;
static void route_graph_free(void){free(route_edges);route_edges=NULL;route_cells=0;route_signature=0;route_tree_start=-1;route_tree_count=0;}
/* Check a grid edge with short moves and floor updates, as the walking
 * player would traverse it. Keep this planning state separate from gameplay. */
static int walk_edge_in(SsaMapCollision *query,SsaBody body,int32_t radius,int32_t x,int32_t y){
 int32_t sx=body.x,sy=body.y;int64_t dx=(int64_t)x-sx,dy=(int64_t)y-sy;
 int escaping=!route_floor_safe(query->map,body.x,body.y,body.floor);
 int64_t length=llabs(dx)>llabs(dy)?llabs(dx):llabs(dy);unsigned n=(unsigned)((length+8*65536-1)/(8*65536)),k;
 if(!n)n=1;
 for(k=1;k<=n;++k){
  if(ssa_map_try_move(query,&body,radius,sx+(int32_t)(dx*k/n),sy+(int32_t)(dy*k/n))!=1){
   int rise=query->floor-body.floor;
   /* Plan a real PC jump over a low step. This changes only the copied body;
    * the input driver must deliver Space before the actual player can cross. */
   if(!route_allow_jump || query->blocking_line>=0 || rise<=48 || rise>96 ||
      query->ceiling-query->floor<body.height/65536)return 0;
   body.z=query->floor*65536;
   if(ssa_map_try_move(query,&body,radius,sx+(int32_t)(dx*k/n),sy+(int32_t)(dy*k/n))!=1)return 0;
  }
  if(!route_body_supported(query->map,&body,escaping))return 0;
  body.z=(int32_t)body.floor*65536;
 }
 return 1;
}
static int walk_edge(SsaBody body,int32_t radius,int32_t x,int32_t y){return walk_edge_in(&collision,body,radius,x,y);}
static int clear_node(SsaBody body,int32_t radius,int32_t x,int32_t y){
 int sector=ssa_map_sector(&planner,x,y);
 if(sector<0)return 0;
 body.x=x;body.y=y;body.z=(int32_t)s16(planner.data+planner.sectors+sector*20)*65536;
 if(route_avoid_hazards){
  if(ssa_map_query(&collision,x,y,x,y,radius)!=1)return 0;
  body.floor=(int16_t)collision.floor;body.z=(int32_t)collision.floor*65536;
  if(!route_floor_safe(&planner,x,y,body.floor))return 0;
 }
 return ssa_map_try_move(&collision,&body,radius,x,y)==1;
}
static int cell(int x,int y){int bx=(x-ox+route_step/2)/route_step,by=(y-oy+route_step/2)/route_step;return bx>=0&&by>=0&&bx<(int)width&&by<(int)height?by*(int)width+bx:-1;}

static int route(SsaNativeGame *g,int tx,int ty,int *outx,int *outy){
 int explore=tx==INT_MAX,start=cell(g->players[bot_slot].entity.body.x/65536,g->players[bot_slot].entity.body.y/65536),goal=explore?-2:cell(tx,ty),head=0,tail=0,found=-1,best=INT_MAX,reached=0;
 unsigned i;int32_t radius=g->players[bot_slot].entity.radius+(g->level>=10?route_clearance:g->level>=3?4*65536:0);static const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};
 route_goal_gap=INT_MAX;
 route_nearest_x=route_nearest_y=INT_MAX;
 if(start<0 || (!explore && goal<0))return 0;
 memcpy(planner.data,g->map.data,g->map.size);
 for(i=0;i<g->level_runtime.movers.count;++i){uint8_t *r=g->level_runtime.movers.records[i];unsigned flags=(uint16_t)s16(r+14),sector=(uint16_t)s16(r);
  if(!(flags&(4|256))){uint8_t *sec=planner.data+planner.sectors+sector*20;unsigned top=(unsigned)(s16(sec)+224);sec[2]=(uint8_t)top;sec[3]=(uint8_t)(top>>8);}}
 {uint64_t signature=14695981039346656037ull;size_t cells=(size_t)width*height;SsaEntity *player=&g->players[bot_slot].entity;
  uint32_t values[]={g->level,width,height,(uint32_t)ox,(uint32_t)oy,(uint32_t)radius,(uint32_t)route_step,route_avoid_hazards,route_allow_jump,
   (uint32_t)player->body.height,player->body.flags&4u};unsigned j;
  for(j=0;j<sizeof(values)/sizeof(values[0]);++j){signature^=values[j];signature*=1099511628211ull;}
  for(j=0;j<planner.sector_count;++j)for(i=0;i<4;++i){signature^=planner.data[planner.sectors+j*20+i];signature*=1099511628211ull;}
  signature^=route_script_guard!=NULL;signature*=1099511628211ull;
  if(route_script_guard)for(j=0;j<256;++j){signature^=route_script_guard->visited[j];signature*=1099511628211ull;}
  if(route_cells!=cells){route_graph_free();route_edges=calloc(cells,1);if(!route_edges)return 0;route_cells=cells;}
  if(signature!=route_signature){memset(route_edges,0,cells);route_signature=signature;route_tree_start=-1;}
 }
 {int sx=start%(int)width,sy=start/(int)width,near=-1,bd=INT_MAX,xx,yy;
  for(yy=sy-1;yy<=sy+1;++yy)for(xx=sx-1;xx<=sx+1;++xx){SsaBody b=g->players[bot_slot].entity.body;int x=ox+xx*route_step,y=oy+yy*route_step,d=absn(x-b.x/65536)+absn(y-b.y/65536);
   if(xx>=0 && yy>=0 && xx<(int)width && yy<(int)height && d<bd &&
      walk_edge(b,g->players[bot_slot].entity.radius,x*65536,y*65536) &&
      (g->level<3 || clear_node(b,radius,x*65536,y*65536))){near=yy*(int)width+xx;bd=d;}}
  if(near<0)return 0;
  start=near;
 }
 if(g->level>=10 && route_tree_start==start){tail=route_tree_count;goto select_route;}
 for(i=0;i<width*height;++i)prev[i]=-1;
 prev[start]=start;queue[tail++]=start;
 while(head<tail){int n=queue[head++],x=ox+(n%(int)width)*route_step,y=oy+(n/(int)width)*route_step,dist=explore?INT_MAX:absn(x-tx)+absn(y-ty),sector=ssa_map_sector(&g->map,x*65536,y*65536);SsaBody b;
  if(sector<0)continue;
  if(g->level<10){
   if(explore){unsigned flags=(uint16_t)s16(g->map.data+g->map.sectors+sector*20+16);if((flags&0x100) && !g->level_runtime.script.visited[sector]){found=n;best=0;reached=1;break;}}
   else {if(dist<best){best=dist;found=n;}if(n==goal){if(g->level>=3)found=n;reached=1;break;}}
  }
  b=g->players[bot_slot].entity.body;b.x=x*65536;b.y=y*65536;
  b.floor=s16(planner.data+planner.sectors+sector*20);b.z=(int32_t)b.floor*65536;
  b.ceiling=s16(planner.data+planner.sectors+sector*20+2);
  /* A standing player's floor is the highest touched stair, which can be
   * above the sector under its center. Keep that real collision height. */
  if(route_avoid_hazards){
   if(ssa_map_query(&collision,b.x,b.y,b.x,b.y,radius)!=1)continue;
   b.floor=(int16_t)collision.floor;b.z=(int32_t)b.floor*65536;b.ceiling=(int16_t)collision.ceiling;
  }
  for(i=0;i<4;++i){int nx=n%(int)width+dx[i],ny=n/(int)width+dy[i],nn;SsaBody trial=b;
   if(nx<0||ny<0||nx>=(int)width||ny>=(int)height)continue;
   nn=ny*(int)width+nx;if(prev[nn]>=0)continue;
   if(!(route_edges[n]&(1u<<i))){
    route_edges[n]|=(uint8_t)(1u<<i);
    if(walk_edge(trial,radius,(ox+nx*route_step)*65536,(oy+ny*route_step)*65536))route_edges[n]|=(uint8_t)(16u<<i);
   }
   if(route_edges[n]&(16u<<i)){prev[nn]=n;queue[tail++]=nn;}
  }
 }
 if(g->level>=10){route_tree_start=start;route_tree_count=tail;}
select_route:
 /* A complete BFS tree can answer every goal from this start cell. Keep the
  * original queue order and predecessor ties; only reuse it while geometry,
  * clearance, body dimensions and the start cell still match. */
 if(g->level>=10){
  if(!explore && prev[goal]>=0){found=goal;best=0;reached=1;}
  else for(head=0;head<tail;++head){int n=queue[head],x=ox+n%(int)width*route_step,y=oy+n/(int)width*route_step;
   int sector=ssa_map_sector(&g->map,x*65536,y*65536),dist=explore?INT_MAX:absn(x-tx)+absn(y-ty);
   if(sector<0)continue;
   if(explore){unsigned flags=(uint16_t)s16(g->map.data+g->map.sectors+sector*20+16);
    if((flags&0x100) && !g->level_runtime.script.visited[sector]){found=n;best=0;reached=1;break;}
   }else if(dist<best){best=dist;found=n;}
  }
 }
 if(found<0)return 0;
 route_goal_gap=best;
 route_nearest_x=ox+found%(int)width*route_step;route_nearest_y=oy+found/(int)width*route_step;
 if(absn(g->players[bot_slot].entity.body.x/65536-(ox+start%(int)width*route_step))+absn(g->players[bot_slot].entity.body.y/65536-(oy+start/(int)width*route_step))>route_step/2){found=start;}
 else if(found==start){
  if(g->level>=3 && reached){*outx=explore?ox+start%(int)width*route_step:tx;*outy=explore?oy+start/(int)width*route_step:ty;return 1;}
  return 0;
 }
 while(prev[found]!=start && prev[found]!=found)found=prev[found];
 *outx=ox+found%(int)width*route_step;*outy=oy+found/(int)width*route_step;
 return g->level>=3?(reached?1:2):(best<256?1:2);
}
/* Read-only sight planning for normal vertical mouse input on later maps.
 * Elevated D4 enemies can sit outside the original auto-aim slope window. */
static int pitched_target(SsaNativeGame *g,SsaEntity *target,uint16_t heading,int32_t *pitch){
 SsaEntity *source=&g->players[bot_slot].entity;SsaWeaponHit hit;int32_t sine,cosine,dx,dy,dz,distance,slope;unsigned height;
 dx=(target->body.x-source->body.x)/65536;dy=(target->body.y-source->body.y)/65536;
 ssa_sincos(&g->math,heading,&sine,&cosine);
 distance=(int32_t)(((int64_t)dx*sine+(int64_t)dy*cosine)/65536);if(distance<1)distance=1;
 for(height=2;height<=3;++height){
 dz=(target->body.z+(int32_t)((int64_t)target->body.height*height/4)-bot_runtime(g)->camera.eye_z)/65536;
 *pitch=(int16_t)ssa_direction(&g->math,(int16_t)dz,(int16_t)distance);
 if(*pitch>14564)*pitch=14564;
 if(*pitch< -14564)*pitch=-14564;
 ssa_sincos(&g->math,(uint16_t)*pitch,&sine,&cosine);slope=(int32_t)((int64_t)sine*65536/cosine);
 if(ssa_weapon_hit_query_free(&sight,source,heading,bot_runtime(g)->camera.eye_z-source->body.z,8000*65536,slope,&hit)<0)return -1;
 if(hit.target==target)return 1;
 }
 return 0;
}
/* Retain fractional position when steering into an exact-width grid edge.
 * Integer coordinates can hide a small overlap with a wall's endpoint. */
static uint16_t travel_heading(SsaNativeGame *g,int x,int y){
 int64_t dx=(int64_t)x*65536-g->players[bot_slot].entity.body.x,dy=(int64_t)y*65536-g->players[bot_slot].entity.body.y;
 while(llabs(dx)>32767 || llabs(dy)>32767){dx/=2;dy/=2;}
 return ssa_direction(&g->math,(int16_t)dx,(int16_t)dy);
}
static int corner_waypoint(SsaNativeGame *g,int *x,int *y){
 SsaEntity *p=&g->players[bot_slot].entity;int reach,dx,dy;
 if(clear_node(p->body,p->radius+65536,*x*65536,*y*65536) &&
    walk_edge(p->body,p->radius,*x*65536,*y*65536))return 0;
 /* Use an actual walkable interior point near the planned node. This is
  * input planning on a private map, never a position correction. */
 for(reach=2;reach<=16;reach*=2)for(dy=-1;dy<=1;++dy)for(dx=-1;dx<=1;++dx){
  int nx=*x+dx*reach,ny=*y+dy*reach;
  if((dx || dy) && clear_node(p->body,p->radius+65536,nx*65536,ny*65536) &&
     walk_edge(p->body,p->radius,nx*65536,ny*65536)){*x=nx;*y=ny;return 1;}
 }
 return 0;
}
static void evade(SsaNativeGame *g,SsaMapCollision *query,uint16_t heading,int *forward,int *back,int *strafe){
 SsaEntity *source=&g->players[bot_slot].entity;int32_t sine,cosine;int f,s,bf=0,bs=0;unsigned i;
 int danger=g->level==8?1100:700;
 int64_t closest=INT64_MAX,best;
 for(i=0;i<100;++i){SsaScriptActor *a=&g->spawn.actors[i];int64_t dx,dy,d;int32_t pitch;
  if(!a->owned || a->entity.type<0xcd || a->entity.type>0xd8 || a->activation.health<=0 ||
     llabs((int64_t)a->entity.body.z-source->body.z)>64*65536)continue;
  dx=((int64_t)a->entity.body.x-source->body.x)/65536;dy=((int64_t)a->entity.body.y-source->body.y)/65536;d=dx*dx+dy*dy;
  if(d<danger*danger && pitched_target(g,&a->entity,ssa_direction(&g->math,(int16_t)dx,(int16_t)dy),&pitch)!=1)continue;
  if(d<closest)closest=d;
 }
 if(closest>danger*danger){
  if(g->level>=8 && *strafe){
   int32_t x,y;int travel=*forward-*back;
   ssa_sincos(&g->math,heading,&sine,&cosine);
   x=source->body.x+128*(travel*sine+*strafe*cosine);
   y=source->body.y+128*(travel*cosine-*strafe*sine);
   if(!walk_edge_in(query,source->body,source->radius,x,y)){
    x=source->body.x+128*(travel*sine-*strafe*cosine);
    y=source->body.y+128*(travel*cosine+*strafe*sine);
    if(walk_edge_in(query,source->body,source->radius,x,y))*strafe= -*strafe;
   }
  }
  return;
 }
 best=closest;ssa_sincos(&g->math,heading,&sine,&cosine);
 for(f=-1;f<=1;++f)for(s=-1;s<=1;++s){int32_t x,y;int64_t distance=INT64_MAX;
  if(!f && !s)continue;
  /* A long straight probe can reject the first safe step around a corner.
   * Reassess a short escape every frame instead of standing still there. */
  {int reach=g->level>=8?16:128;
   x=source->body.x+reach*(f*sine+s*cosine);y=source->body.y+reach*(f*cosine-s*sine);
  }
  if(!walk_edge_in(query,source->body,source->radius,x,y))continue;
  for(i=0;i<100;++i){SsaScriptActor *a=&g->spawn.actors[i];int64_t dx,dy,d;int32_t pitch;
   if(!a->owned || a->entity.type<0xcd || a->entity.type>0xd8 || a->activation.health<=0 ||
      llabs((int64_t)a->entity.body.z-source->body.z)>64*65536)continue;
   dx=((int64_t)a->entity.body.x-x)/65536;dy=((int64_t)a->entity.body.y-y)/65536;d=dx*dx+dy*dy;
   if(d<danger*danger && pitched_target(g,&a->entity,ssa_direction(&g->math,(int16_t)(a->entity.body.x/65536-source->body.x/65536),(int16_t)(a->entity.body.y/65536-source->body.y/65536)),&pitch)!=1)continue;
   if(d<distance)distance=d;
  }
  if(distance>best){best=distance;bf=f;bs=s;}
 }
 *forward=bf>0;*back=bf<0;*strafe=bs;
}
static int switch_goal(SsaNativeGame *g,int *tx,int *ty,int *ax,int *ay){
 unsigned i;int best=INT_MAX,found=0,px=g->players[bot_slot].entity.body.x/65536,py=g->players[bot_slot].entity.body.y/65536;
 for(i=0;i<g->level_runtime.switches.count;++i){const SsaSwitchEntry *s=&g->level_runtime.switches.entries[i];
  const uint8_t *l,*a,*b;int mx,my,dx,dy,scale,x,y,d,rx,ry;unsigned side;
  if(s->flags&1)continue;
  l=g->map.data+g->map.lines+s->line*40;a=g->map.data+g->map.vertices+(uint16_t)s16(l)*4;
  b=g->map.data+g->map.vertices+(uint16_t)s16(l+2)*4;
  mx=(s16(a)+s16(b))/2;my=(s16(a+2)+s16(b+2))/2;dx=s16(b)-s16(a);dy=s16(b+2)-s16(a+2);
  scale=absn(dx)>absn(dy)?absn(dx):absn(dy);if(!scale)continue;
  x=mx+dy*48/scale;y=my-dx*48/scale;
  if(ssa_map_sector(&g->map,x*65536,y*65536)!=s16(l+12)){x=mx-dy*48/scale;y=my+dx*48/scale;}
  /* Recesses can be too small/low for Sam to enter. Original interaction
   * spans64 units plus the body's32-unit radius and ignores ceiling height.
   * Try the opposite normal and a farther80-unit use position in the room.
   * This only plans input: E still uses the real original contact query. */
  {int vx=x-mx,vy=y-my;
  for(side=0;side<4;++side){int reach=side<2?48:80,sign=side&1?-1:1;
   x=mx+vx*reach/48*sign;y=my+vy*reach/48*sign;d=absn(x-px)+absn(y-py);
   if((g->level<3 && d<128) || route(g,x,y,&rx,&ry)==1){
    if(d<best){best=d;*tx=x;*ty=y;*ax=mx;*ay=my;found=1;}break;
   }
  }
  }
 }
 return found;
}
/* A closing original door kills on a rotating sample of the player's radius,
 * before it necessarily blocks XY movement. Wait outside that radius and look
 * away so the automatic use ray does not reopen it before its close endpoint
 * clears the hazard. This changes input planning only, never mover state. */
static int closing_door_wait(SsaNativeGame *g,uint16_t *aim,int *forward,int *back,int *strafe){
 SsaEntity *p=&g->players[bot_slot].entity;int32_t sine,cosine,x,y,margin=p->radius+24*65536;int dx,dy;unsigned i;
 if(!g->level_runtime.movers.hazard_count || (!*forward && !*back && !*strafe))return 0;
 ssa_sincos(&g->math,*aim,&sine,&cosine);
 x=p->body.x+8*((*forward-*back)*sine+*strafe*cosine);
 y=p->body.y+8*((*forward-*back)*cosine-*strafe*sine);
 for(dy=-1;dy<=1;++dy)for(dx=-1;dx<=1;++dx){
  int sector=ssa_map_sector(&g->map,x+dx*margin,y+dy*margin);
  for(i=0;i<g->level_runtime.movers.hazard_count;++i)if(sector==(int)g->level_runtime.movers.hazard_sectors[i]){
   *forward=*back=*strafe=0;*aim=(uint16_t)(*aim+32768);return 1;
  }
 }
 return 0;
}
/* Keep ordinary combat/escape input away from pit floors too. Looking ahead
 * covers the player's remaining momentum before a change of direction. */
static int pit_path_safe(SsaMapCollision *query,SsaBody body,int32_t x,int32_t y){
 int32_t dx=(x-body.x)/8,dy=(y-body.y)/8;unsigned k;
 int escaping=!route_floor_safe(query->map,body.x,body.y,body.floor);
 for(k=1;k<=8;++k){
  SsaBody next=body;
  if(ssa_map_try_move(query,&next,32*65536,body.x+dx,body.y+dy)!=1){
   SsaBody along_x=body,along_y=body;int mx,my;
   mx=ssa_map_try_move(query,&along_x,32*65536,body.x+dx,body.y);
   my=ssa_map_try_move(query,&along_y,32*65536,body.x,body.y+dy);
   if(mx==1 && !route_body_supported(query->map,&along_x,escaping))return 0;
   if(my==1 && !route_body_supported(query->map,&along_y,escaping))return 0;
   if(mx==1)next=along_x;else if(my==1)next=along_y;else return !escaping;
  }
  body=next;
  if(!route_body_supported(query->map,&body,escaping))return 0;
  body.z=(int32_t)body.floor*65536;
 }
 return route_floor_safe(query->map,body.x,body.y,body.floor);
}
static int jump_floor_safe(SsaNativeGame *g){
 int dx,dy;SsaEntity *p=&g->players[bot_slot].entity;
 if(!route_avoid_hazards)return 1;
 for(dx=-1;dx<=1;++dx)for(dy=-1;dy<=1;++dy)
  if(!route_floor_safe(&g->map,p->body.x+dx*128*65536,p->body.y+dy*128*65536,INT16_MIN))return 0;
 return 1;
}
static int navigation_jump(SsaNativeGame *g,SsaMapCollision *query,uint16_t aim,int forward,int back,int strafe,unsigned recovery){
 SsaEntity *p=&g->players[bot_slot].entity;SsaBody b=p->body;int32_t sine,cosine;int result,rise;
 /* The first boss arena can trap a walking-only bot in a 64-unit recess.
  * Keep the exit recovery and allow the same local jump after a sustained
  * lack of progress. The walking graph and other maps stay unchanged. */
 if(!route_allow_jump){
  unsigned i;int exit_open=0;
  if(g->level!=5)return 0;
  for(i=0;i<100;++i){const SsaScriptActor *a=&g->spawn.actors[i];
   if(a->owned && a->entity.type==0xe1 && a->animation==0x3f){exit_open=1;break;}
  }
  if(!exit_open && !recovery)return 0;
 }
 if((!forward && !back && !strafe) || !jump_floor_safe(g))return 0;
 ssa_sincos(&g->math,aim,&sine,&cosine);
 result=ssa_map_try_move(query,&b,p->radius,b.x+48*((forward-back)*sine+strafe*cosine),b.y+48*((forward-back)*cosine-strafe*sine));
 rise=query->floor-p->body.z/65536;
 return result==0 && query->blocking_line<0 && rise>48 && rise<=(route_allow_jump?96:64) && query->ceiling-query->floor>=p->body.height/65536;
}
static void avoid_pit_input(SsaNativeGame *g,SsaMapCollision *query,uint16_t aim,int *forward,int *back,int *strafe){
 SsaEntity *p=&g->players[bot_slot].entity;int32_t sine,cosine;int f=*forward-*back,s=*strafe,df,ds,bf=0,bs=0,best=INT_MIN;
 if(!route_avoid_hazards || (!f && !s && route_floor_safe(&g->map,p->body.x,p->body.y,p->body.floor)))return;
 ssa_sincos(&g->math,aim,&sine,&cosine);
 if(pit_path_safe(query,p->body,p->body.x+64*(f*sine+s*cosine),p->body.y+64*(f*cosine-s*sine)))return;
 for(df=-1;df<=1;++df)for(ds=-1;ds<=1;++ds){int score=df*f+ds*s;
  if((!df && !ds) || score<=best)continue;
  if(pit_path_safe(query,p->body,p->body.x+64*(df*sine+ds*cosine),p->body.y+64*(df*cosine-ds*sine)) &&
     walk_edge_in(query,p->body,p->radius,p->body.x+16*(df*sine+ds*cosine),p->body.y+16*(df*cosine-ds*sine))){best=score;bf=df;bs=ds;}
 }
 *forward=bf>0;*back=bf<0;*strafe=bs;
}
static int64_t incoming_distance(SsaNativeGame *g,uint16_t heading,int f,int s){
 SsaEntity *player=&g->players[bot_slot].entity;int32_t sine,cosine;int64_t best=INT64_MAX;unsigned i,t;
 ssa_sincos(&g->math,heading,&sine,&cosine);
 for(i=0;i<100;++i)if(g->projectiles.active[i]){SsaProjectile *p=&g->projectiles.projectiles[i];SsaBody *b=&p->entity->body;
  int64_t dx=((int64_t)b->x-player->body.x)/65536,dy=((int64_t)b->y-player->body.y)/65536;
  if(p->owner || p->entity->type<0x65 || p->entity->type>0x6b || p->entity->type==0x69 || dx*dx+dy*dy>640*640)continue;
  for(t=1;t<=12;++t){int64_t z=(int64_t)b->z+(int64_t)b->velocity_z*t,x,y,d;
   if(z+16*65536<player->body.z || z-16*65536>(int64_t)player->body.z+player->body.height)continue;
   x=dx+((int64_t)b->velocity_x*t-8*(int64_t)t*(f*(int64_t)sine+s*(int64_t)cosine))/65536;
   y=dy+((int64_t)b->velocity_y*t-8*(int64_t)t*(f*(int64_t)cosine-s*(int64_t)sine))/65536;
   d=x*x+y*y;if(d<best)best=d;
  }
 }
 return best;
}
static void dodge_projectiles(SsaNativeGame *g,SsaMapCollision *query,uint16_t aim,int *forward,int *back,int *strafe){
 SsaEntity *p=&g->players[bot_slot].entity;int f=*forward-*back,s=*strafe,df,ds,bf=f,bs=s;int32_t sine,cosine;
 int64_t best;
 if(g->level<10)return;
 best=incoming_distance(g,aim,f,s);if(best>160*160)return;
 ssa_sincos(&g->math,aim,&sine,&cosine);
 for(df=-1;df<=1;++df)for(ds=-1;ds<=1;++ds){int64_t distance;
  if(!df && !ds)continue;
  if(!walk_edge_in(query,p->body,p->radius,p->body.x+32*(df*sine+ds*cosine),p->body.y+32*(df*cosine-ds*sine)))continue;
  if(!pit_path_safe(query,p->body,p->body.x+64*(df*sine+ds*cosine),p->body.y+64*(df*cosine-ds*sine)))continue;
  distance=incoming_distance(g,aim,df,ds);
  if(distance>best && distance-best>16){best=distance;bf=df;bs=ds;}
 }
 *forward=bf>0;*back=bf<0;*strafe=bs;
}
