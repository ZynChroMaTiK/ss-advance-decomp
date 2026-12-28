/* Input decisions adapted from test_second_level.c; no world writes. */
typedef struct CampaignBot {
    SsaEntity *blocked_goal;
    unsigned blocked_until;
    int wx;
    int wy;
    int mode;
    int exit_x;
    int exit_y;
    SsaEntity * navigation_goal;
    SsaEntity * combat_target;
    uint32_t progress_score;
    unsigned progress_pickups;
    unsigned quiet_frames;
    unsigned explore_ticks;
    int last_x;
    int last_y;
    unsigned stalled;
    unsigned escape_ticks;
    unsigned escapes;
    unsigned precision_route;
    uint16_t escape_heading;
    unsigned committed_weapon;
    unsigned committed_shots;
    unsigned door_wait_frames;
    SsaMapCollision combat_route;
    unsigned cleanup_started;
} CampaignBot;
static int campaign_group_pickup(const SsaNativeGame *g,const SsaEntity *goal){
 if(!goal || goal->type!=0xe1)return 0;
 for(unsigned i=0;i<100;++i){const SsaScriptActor *a=&g->spawn.actors[i];
  if(a->owned && &a->entity==goal)return a->script.trigger && !(a->script.trigger&0x100);
 }
 return 0;
}
static int campaign_encounter_active(const SsaNativeGame *g){
 const SsaLevelScript *s=&g->level_runtime.script;
 for(unsigned i=0;i<s->count;++i){
  uint32_t pc=s->pc[i];
  if(pc<0x08000000u || pc-0x08000000u>g->rom_size || g->rom_size-(pc-0x08000000u)<20)return 1;
  const uint8_t *p=g->rom+pc-0x08000000u;
  unsigned op=(uint16_t)s16(p),group=(uint16_t)s16(p+8);
  if(op==1 || op==8)return 1;
  if(op==2)for(unsigned j=0;j<100;++j){const SsaScriptActor *a=&g->spawn.actors[j];
   if(a->owned && !a->group_released && a->script.trigger==group &&
      a->entity.type>=0xcd && a->entity.type<=0xd8)return 1;
  }
 }
 return 0;
}
static int campaign_input(CampaignBot *b,SsaNativeGame *g,SsaPcInput *input,unsigned i,SsaCoopMoveCommand *cmd){
 unsigned level=g->level,j,b_unused_pickups=0;
 /* Waiting waves are still active encounters. Do not walk into another
  * unvisited final-map trigger during their brief pauses. This is only a
  * navigation constraint on copied bodies/maps and ordinary movement input. */
 route_script_guard=level==11 && campaign_encounter_active(g)?&g->level_runtime.script:NULL;
 if(level==0){
  SsaPlayerSpawn *p=&g->players[bot_slot];SsaEntity *enemy=NULL,*goal=NULL;unsigned j;int best=INT_MAX,tx=3840,ty=1088,px=p->entity.body.x/65536,py=p->entity.body.y/65536;uint16_t aim;int32_t slope;int fire=0,forward=0,back=0,strafe=0;
  for(j=0;j<100;++j){SsaScriptActor *a=&g->spawn.actors[j];int d;if(!a->owned)continue;
   d=absn(a->entity.body.x/65536-px)+absn(a->entity.body.y/65536-py);
   if(a->entity.type>=0xcd && a->entity.type<=0xd8 && a->activation.health>0 && d<best){
    uint16_t h=ssa_direction(&g->math,(int16_t)(a->entity.body.x/65536-px),(int16_t)(a->entity.body.y/65536-py));
    if(ssa_weapon_aim_query(&sight,&p->entity,0,0,0x600000,h,2000*65536,&slope)==1 && sight.target==&a->entity){enemy=&a->entity;best=d;}
   }
  }
  /* Acquire the starting pistol and nearest gun before crossing the level. */
  if(!(p->inventory.weapons&2) && g->spawn.actors[4].owned){goal=&g->spawn.actors[4].entity;}
  else if(!(p->inventory.weapons&4) && g->spawn.actors[5].owned)goal=&g->spawn.actors[5].entity;
  if(!goal && g->score<28000 && (p->inventory.health<80 || p->inventory.stat_c4<25)){
   int gd=INT_MAX;
   for(j=0;j<100;++j){SsaScriptActor *a=&g->spawn.actors[j];int d;
    if(!a->owned || a->entity.type!=0xe1 ||
       !((a->animation>=0x30 && a->animation<=0x32 && p->inventory.health<80) ||
         (a->animation>=0x2d && a->animation<=0x2f && p->inventory.stat_c4<25)))continue;
    d=absn(a->entity.body.x/65536-px)+absn(a->entity.body.y/65536-py);
    /* A nearby pickup may be on an inaccessible platform. Reject partial
     * routes here: otherwise the input fallback walks toward the item, then
     * replanning pulls it back to the nearest reachable grid cell forever. */
    if(d<gd){int rx,ry;
     if(route(g,a->entity.body.x/65536,a->entity.body.y/65536,&rx,&ry)==1){gd=d;goal=&a->entity;}
     else ++b_unused_pickups;
    }
   }
  }
  /* Finish a visible threat before routing to health. Longer-range shotgun
   * pellets change wave timing; fleeing with a live adjacent enemy can pin
   * the bot against a wall while it stops firing. Inputs remain ordinary. */
  if(enemy && best<1300 && (p->inventory.weapons&~1u)){
   tx=enemy->body.x/65536;ty=enemy->body.y/65536;
   aim=ssa_direction(&g->math,(int16_t)(tx-px),(int16_t)(ty-py));fire=1;
   forward=best>700;strafe=(i/100)%2?1:-1;b->mode=1;
  }else{
   if(goal){tx=goal->body.x/65536;ty=goal->body.y/65536;}
   if(i%4==0 || !b->mode || b->mode==1){int r=!goal?route(g,INT_MAX,0,&b->wx,&b->wy):0;if(!r)r=route(g,tx,ty,&b->wx,&b->wy);if(!r){b->wx=tx;b->wy=ty;}b->mode=2;}
   aim=ssa_direction(&g->math,(int16_t)(b->wx-px),(int16_t)(b->wy-py));forward=1;
  }
  if(enemy && fire)evade(g,&b->combat_route,aim,&forward,&back,&strafe);
  dodge_projectiles(g,&b->combat_route,aim,&forward,&back,&strafe);
  b->door_wait_frames+=(unsigned)closing_door_wait(g,&aim,&forward,&back,&strafe);
  {int16_t delta=(int16_t)(aim-p->motion.movement.heading);ssa_pc_input_relative(input,delta,0);}
  ssa_pc_input_key(input,'W',forward,0);ssa_pc_input_key(input,'A',strafe<0,0);ssa_pc_input_key(input,'D',strafe>0,0);
  ssa_pc_input_key(input,'S',back,0);
  ssa_pc_input_key(input,'E',i%30==0,0);ssa_pc_input_button(input,1,fire);

 }else{
  SsaPlayerSpawn *p=&g->players[bot_slot];SsaEntity *enemy=NULL,*goal=NULL,*elevated=NULL;int best=INT_MAX,high_distance=INT_MAX,tx=b->exit_x,ty=b->exit_y;
  int px=p->entity.body.x/65536,py=p->entity.body.y/65536,fire=0,forward=0,back=0,strafe=0,button=0,ax=0,ay=0,retreat_supply=0,melee=0;uint16_t aim;int32_t slope,aim_pitch=0;
  if(level>=5)for(j=0;j<100;++j){SsaScriptActor *a=&g->spawn.actors[j];
   if(a->owned && a->entity.type==0xe1 && a->animation==0x3f){b->exit_x=a->entity.body.x/65536;b->exit_y=a->entity.body.y/65536;tx=b->exit_x;ty=b->exit_y;break;}
  }
  if(i>=b->blocked_until)b->blocked_goal=NULL;
  if(b->quiet_frames==600 && b->navigation_goal){b->blocked_goal=b->navigation_goal;b->blocked_until=i+2400;b->navigation_goal=NULL;}
  /* Same owned-weapon selection API as Windows number keys. Prefer an earned
   * automatic gun, then shotgun, then pistol; reassess after ammo pickups. */
  for(j=0;j<100;++j){SsaScriptActor *a=&g->spawn.actors[j];int d;if(!a->owned)continue;
   d=absn(a->entity.body.x/65536-px)+absn(a->entity.body.y/65536-py);
   if(level>=3 && a->entity.type>=0xcd && a->entity.type<=0xd8 && a->activation.health>0 &&
      (int64_t)a->entity.body.z-p->entity.body.z>48*65536 && d<high_distance){elevated=&a->entity;high_distance=d;}
   if(a->entity.type>=0xcd && a->entity.type<=0xd8 && a->activation.health>0 &&
      !(level>=8 && (a->entity.body.flags&0x400) && d>=700) && d<best){
    uint16_t h=ssa_direction(&g->math,(int16_t)(a->entity.body.x/65536-px),(int16_t)(a->entity.body.y/65536-py));
    if(level>=3){int32_t pitch;int visible=pitched_target(g,&a->entity,h,&pitch);
     if(visible<0){fprintf(stderr,"map%u sight failure frame%u target slot%u\n",level,i,j);return -1;}
     if(visible){enemy=&a->entity;best=d;aim_pitch=pitch;}
    }else if(ssa_weapon_aim_query(&sight,&p->entity,0,0,0x600000,h,2000*65536,&slope)==1 && sight.target==&a->entity){enemy=&a->entity;best=d;}
   }
  }
  if(level>=10 && b->combat_target && best>=384){
   for(j=0;j<100;++j){SsaScriptActor *a=&g->spawn.actors[j];int32_t pitch;int dx,dy;
    if(!a->owned || &a->entity!=b->combat_target || a->entity.type<0xcd || a->entity.type>0xd8 ||
       a->activation.health<=0 || (a->entity.body.flags&(0x400|0x800)))continue;
    dx=a->entity.body.x/65536-px;dy=a->entity.body.y/65536-py;
    if(pitched_target(g,&a->entity,ssa_direction(&g->math,(int16_t)dx,(int16_t)dy),&pitch)==1){
     enemy=&a->entity;best=absn(dx)+absn(dy);aim_pitch=pitch;
    }
   }
  }
  /* Once a boss has spawned the real exit, distant optional stragglers
   * should not keep the driver circling outside their weapon range. */
  if((level==5 || level==11) && (!enemy || best>700)){
   for(j=0;j<100;++j){SsaScriptActor *a=&g->spawn.actors[j];
    if(a->owned && a->entity.type==0xe1 && a->animation==0x3f){enemy=NULL;break;}
   }
  }
  b->combat_target=enemy;
  {unsigned desired=2,k,cluster=0;
   if(!(p->inventory.weapons&2))desired=1;
   for(k=3;k<=5;++k)if((p->inventory.weapons&(1u<<(k-1))) && p->inventory.ammo[k-1]>0)desired=k;
   /* Once earned automatic ammunition is exhausted, use the cannon's real
    * penetrating shot rather than spending shotgun shells at long range. */
   if(level>=10 && enemy && desired<=3 && best>192 && (p->inventory.weapons&512) && p->inventory.ammo[9]>0)desired=10;
   /* Use an earned shotgun against nearby targets: a single blast kills a
    * charging CD, whereas even the faster minigun still needs two rounds. */
   if(level>=3 && level<6 && enemy && best<700 && (p->inventory.weapons&4) && p->inventory.ammo[2]>=2)desired=3;
   if(level==11 && enemy && enemy->type==0xcd && (p->inventory.weapons&4) && p->inventory.ammo[2]>=2)desired=3;
   /* This planner does not predict a rocket's muzzle clearance during the
    * delayed weapon handoff. Use earned hitscan/special weapons instead of
    * firing rockets into a nearby wall after a target disappears. */
   if(level>=5 && enemy && (((p->inventory.weapons&128) && p->inventory.ammo[7]>0) || level>=10)){
    for(k=0;k<100;++k){SsaScriptActor *a=&g->spawn.actors[k];
     if(a->owned && a->entity.type>=0xcd && a->entity.type<=0xd8 && a->activation.health>0 &&
       llabs((int64_t)a->entity.body.x-enemy->body.x)+llabs((int64_t)a->entity.body.y-enemy->body.y)<(level==11?1200:384)*65536)++cluster;
    }
    if(cluster>=4 && best<1200 && (p->inventory.weapons&128) && p->inventory.ammo[7]>0)desired=8;
   }
   if(level>=6 && enemy && enemy->type<=0xd6 && !(enemy->body.flags&0x400) &&
      (p->inventory.weapons&64) && p->inventory.ammo[6]>0 &&
      (g->weapon_game.shots[6]<2 || (level>=8 && enemy->type==0xd6)) && best>300 && best<(level>=8?2400:1200))desired=7;
   if(level>=8 && enemy && enemy->type>=0xd0 && !(enemy->body.flags&0x800) &&
      best>400 && (p->inventory.weapons&256) && p->inventory.ammo[8]>0)desired=9;
   /* The original Serious bomb clears a packed encounter. Keep its deliberate
    * use ahead of single-target special weapons in the final-map input test. */
   if(level==11 && enemy && enemy->type==0xd6 && cluster>=3 && best<1500 &&
      (p->inventory.weapons&128) && p->inventory.ammo[7]>0)desired=8;
   if(level==11 && desired!=8 && (p->inventory.weapons&16) && p->inventory.ammo[4]>0)desired=5;
   /* Finish selecting a gun and let it make an actual shot. Brief visibility
    * gaps must not keep cancelling lower/raise before it can fire. */
   if(level==11){
    if(b->committed_weapon && (!p->inventory.ammo[b->committed_weapon-1] || g->weapon_game.shots[b->committed_weapon-1]!=b->committed_shots))b->committed_weapon=0;
    if(b->committed_weapon)desired=b->committed_weapon;
    else if(!enemy && p->inventory.ammo[bot_gameplay(g)->weapon.requested-1])desired=bot_gameplay(g)->weapon.requested;
   }
   melee=desired==1;
   if(bot_gameplay(g)->weapon.requested!=desired){
    cmd->weapon=desired;
    if(level==11){b->committed_weapon=desired;b->committed_shots=g->weapon_game.shots[desired-1];}
   }
  }
  {int distance=INT_MAX;
   for(j=0;j<100;++j){SsaScriptActor *a=&g->spawn.actors[j];int d,rx,ry,gx,gy;
    /* Some original maps unlock the start door through a pickup's script,
     * even when its health/ammo/armor benefit is currently unnecessary. */
    if(!a->owned || a->entity.type!=0xe1 || !((a->script.trigger&0x100) ||
       (level==11 && a->script.trigger && (a->animation==0x33 || a->animation==0x37)) ||
       (level>=5 && a->animation==0x27 && !(p->inventory.weapons&128)) ||
       (level>=6 && a->animation==0x29 && !(p->inventory.weapons&64)) ||
       (((a->animation>=0x30 && a->animation<=0x32) || a->animation==0x37) && p->inventory.health<80) ||
       (a->animation>=0x2d && a->animation<=0x2f && p->inventory.stat_c4<
        (level==11 || (level==8 && !g->level_runtime.script.count && g->pickup.game.collected>=2)?100:25))))continue;
    gx=a->entity.body.x/65536;gy=a->entity.body.y/65536;d=absn(gx-px)+absn(gy-py);
    if(level>=6 && p->inventory.health<50 && ((a->animation>=0x30 && a->animation<=0x32) || a->animation==0x37))d-=20000;
    if(d<distance && ((level<3 && d<128) || route(g,gx,gy,&rx,&ry)==1)){distance=d;goal=&a->entity;}
   }
  }
  if(!goal && !enemy){int distance=INT_MAX;
   for(j=0;j<100;++j){SsaScriptActor *a=&g->spawn.actors[j];int d,rx,ry,gx,gy;
    if(!a->owned || &a->entity==b->blocked_goal || a->entity.type<0xcd || a->entity.type>0xd8 || a->activation.health<=0 ||
       (level>=8 && (a->entity.body.flags&0x400)))continue;
    gx=a->entity.body.x/65536;gy=a->entity.body.y/65536;d=absn(gx-px)+absn(gy-py);
    if(d<distance){int reachable=(level<3 && d<128)?1:route(g,gx,gy,&rx,&ry);
     /* Fort sentries can stand against a shut door. Approach the reachable
      * side of their cell to shoot rather than discarding that destination. */
     if(reachable==1 || (level==10 && reachable==2 && route_goal_gap<=192)){distance=d;goal=&a->entity;}
    }
   }
  }
  /* Clear reachable final-arena stragglers before taking the next scripted
   * supply pickup. A brief lost sight line is not a cleared encounter; rushing
   * the next trigger can surround the driver with two unfinished waves. */
  if(level==11 && !enemy){
   int distance=INT_MAX;
   for(j=0;j<100;++j){SsaScriptActor *a=&g->spawn.actors[j];
    if(a->owned && &a->entity==goal && p->inventory.health<50 &&
       ((a->animation>=0x30 && a->animation<=0x32) || a->animation==0x37))distance=0;
   }
   for(j=0;j<100;++j){SsaScriptActor *a=&g->spawn.actors[j];int d,rx,ry;
    if(!a->owned || &a->entity==b->blocked_goal || a->entity.type<0xcd || a->entity.type>0xd8 || a->activation.health<=0 ||
       (a->entity.body.flags&0x400))continue;
    d=absn(a->entity.body.x/65536-px)+absn(a->entity.body.y/65536-py);
    if(d>=distance)continue;
    int reachable=route(g,a->entity.body.x/65536,a->entity.body.y/65536,&rx,&ry);
    if(reachable==1 || (reachable==2 && route_goal_gap<=192)){distance=d;goal=&a->entity;}
   }
  }
  if((level==5 || level==11) && !enemy){
   for(j=0;j<100;++j){SsaScriptActor *a=&g->spawn.actors[j];
    if(a->owned && a->entity.type==0xe1 && a->animation==0x3f){goal=&a->entity;break;}
   }
  }
  /* Nearest-enemy routing can alternate between two doors around one wall.
   * Keep one live destination until combat or a necessary supply detour
   * interrupts it. This only chooses input; the original world stays intact. */
  if(enemy)b->navigation_goal=NULL;
  else if(!goal || goal->type!=0xe1){int valid=0;
   for(j=0;j<100;++j){SsaScriptActor *a=&g->spawn.actors[j];
    if(a->owned && &a->entity!=b->blocked_goal && &a->entity==b->navigation_goal && a->entity.type>=0xcd && a->entity.type<=0xd8 &&
       a->activation.health>0 && !(level>=8 && (a->entity.body.flags&0x400)))valid=1;
   }
   if(valid)goal=b->navigation_goal;
   else b->navigation_goal=goal && goal->type>=0xcd && goal->type<=0xd8?goal:NULL;
  }
  /* A visible enemy behind inaccessible geometry need not block exploration
   * forever. After15seconds without a kill/pickup, try real unvisited script
   * sectors for4seconds. Close threats still interrupt this ordinary walk. */
  if(g->score!=b->progress_score || g->pickup.game.collected!=b->progress_pickups){
   b->progress_score=g->score;b->progress_pickups=g->pickup.game.collected;b->quiet_frames=0;
  }else ++b->quiet_frames;
  if(b->quiet_frames>=900 && (!enemy || best>=384)){b->explore_ticks=240;b->quiet_frames=0;++b->escapes;}
  if(b->explore_ticks && (!enemy || best>=384)){
   --b->explore_ticks;enemy=goal=elevated=b->navigation_goal=NULL;
  }
  if(enemy && (level>=3 || best<1300)){tx=enemy->body.x/65536;ty=enemy->body.y/65536;
   aim=ssa_direction(&g->math,(int16_t)(tx-px),(int16_t)(ty-py));fire=1;forward=best>(level>=5?1500:700);strafe=(i/100)%2?1:-1;b->mode=1;
   if(level>=3 && best<(level>=5?900:400)){forward=0;back=1;}
   if(level>=3 && (int64_t)enemy->body.z-p->entity.body.z>48*65536){
    /* Leave enough clearance for the delayed first round and camera bob,
     * then hold a steady elevated shot rather than strafing under the lip. */
    strafe=0;forward=0;if(best<650){fire=0;back=1;}
   }
  }else if(!enemy && !goal && elevated && high_distance<700){
   /* Step away from a ledge to get a clear sight line above its near edge.
    * Walking beneath an elevated enemy leaves it occluded by the floor. */
   aim=ssa_direction(&g->math,(int16_t)(elevated->body.x/65536-px),(int16_t)(elevated->body.y/65536-py));
   back=1;b->mode=1;
  }else{
   if(goal){tx=goal->body.x/65536;ty=goal->body.y/65536;}
   else button=switch_goal(g,&tx,&ty,&ax,&ay);
   if((level<3?i%4==0:i%60==0 || absn(b->wx-px)+absn(b->wy-py)<12) || !b->mode || b->mode==1){int result=!goal && !button?route(g,INT_MAX,0,&b->wx,&b->wy):0;
    if(!result)result=route(g,tx,ty,&b->wx,&b->wy);
    if(!result){b->wx=tx;b->wy=ty;}b->mode=2;}
   if(b->precision_route)corner_waypoint(g,&b->wx,&b->wy);
   aim=b->precision_route?travel_heading(g,b->wx,b->wy):ssa_direction(&g->math,(int16_t)(b->wx-px),(int16_t)(b->wy-py));forward=1;
   if(button && absn(tx-px)+absn(ty-py)<128){
    /* Finish the sub-cell approach, then face the wall inside E's64-unit
     * query. Stopping a grid step short can leave the use ray out of reach. */
    if(absn(tx-px)+absn(ty-py)<8){aim=ssa_direction(&g->math,(int16_t)(ax-px),(int16_t)(ay-py));forward=0;}
    else aim=ssa_direction(&g->math,(int16_t)(tx-px),(int16_t)(ty-py));
   }
  }
  /* A shot can see over a waist-high wall that the walking body cannot
   * cross. Follow the actual ground route while keeping the sight on the
   * target, rather than repeatedly walking into that visible obstruction. */
  if(enemy && forward){int32_t sine,cosine;int rx,ry;
   ssa_sincos(&g->math,aim,&sine,&cosine);
   if(!walk_edge_in(&b->combat_route,p->entity.body,p->entity.radius,p->entity.body.x+128*sine,p->entity.body.y+128*cosine)){
    int reachable=route(g,tx,ty,&rx,&ry);
    if(reachable!=1)reachable=route(g,INT_MAX,0,&rx,&ry);
    if(reachable){uint16_t travel=ssa_direction(&g->math,(int16_t)(rx-px),(int16_t)(ry-py));
     ssa_sincos(&g->math,(uint16_t)(travel-aim),&sine,&cosine);
     forward=cosine>16384;back=cosine< -16384;strafe=sine>16384?1:sine< -16384?-1:0;
    }
   }
  }
  /* Take reachable final-map armor while keeping aim on the guards. Standing
   * below their ledge until health is critical wastes the nearby protection. */
  int armor_goal=0;
  if(level==11 && goal && p->inventory.stat_c4<100)for(j=0;j<100;++j){
   SsaScriptActor *a=&g->spawn.actors[j];
   if(a->owned && goal==&a->entity && a->animation>=0x2d && a->animation<=0x2f)armor_goal=1;
  }
  if(enemy && goal && (p->inventory.health<50 || armor_goal)){int gx=goal->body.x/65536,gy=goal->body.y/65536;
   if(route(g,gx,gy,&b->wx,&b->wy)==1){int32_t sine,cosine;uint16_t travel=ssa_direction(&g->math,(int16_t)(b->wx-px),(int16_t)(b->wy-py));
    ssa_sincos(&g->math,(uint16_t)(travel-aim),&sine,&cosine);
    forward=cosine>16384;back=cosine< -16384;strafe=sine>16384?1:sine< -16384?-1:0;retreat_supply=1;
   }
  }
  if(enemy && melee){
   /* An unarmed teammate must close to the chainsaw's real reach, not use
    * the ranged gun's retreat distance while firing ineffectively. An owned
    * gun with no ammunition is not an available ranged attack. */
   forward=best>96;back=0;strafe=0;
  }else if(enemy && fire && !retreat_supply)evade(g,&b->combat_route,aim,&forward,&back,&strafe);
  /* The test planner's grid node can sit across a corner from the player's
   * current sub-cell position. Recover using ordinary movement; never move
   * the body or change geometry to make a planned edge succeed. */
  if(!enemy && b->mode==2){
   if(i%120==0){b->stalled=b->last_x!=INT_MAX && absn(px-b->last_x)+absn(py-b->last_y)<96;b->last_x=px;b->last_y=py;}
   if(level>=3 && b->stalled){
    b->precision_route=1;
    /* Praetorian Fort's first arena includes exact-width stair routes. Extra
     * planning clearance is useful after leaving it for the southern rooms. */
    if(level>=10 && (level!=10 || p->entity.body.y<0))route_clearance=65536;
   }
   if(level>=3 && b->stalled && !b->escape_ticks && corner_waypoint(g,&b->wx,&b->wy)){
    b->escape_heading=travel_heading(g,b->wx,b->wy);b->escape_ticks=2;b->stalled=0;++b->escapes;
   }
   if(b->stalled && !b->escape_ticks){unsigned direction,reach;int distance=INT_MAX,found=0;
    for(reach=128;reach>=8 && !found;reach/=4)for(direction=0;direction<8;++direction){int32_t sine,cosine,x,y;int d;
     if(direction==0)continue;
     uint16_t heading=(uint16_t)((aim+direction*8192)&0xe000);
     ssa_sincos(&g->math,heading,&sine,&cosine);
     x=p->entity.body.x+sine*(int)reach;y=p->entity.body.y+cosine*(int)reach;
     if(!walk_edge_in(&b->combat_route,p->entity.body,p->entity.radius,x,y))continue;
     d=absn(x/65536-tx)+absn(y/65536-ty);
     if(d<distance){distance=d;b->escape_heading=heading;found=1;}
    }
    if(found){b->escape_ticks=48;++b->escapes;fprintf(stderr,"map%u route escape%u frame%u at%d,%d heading%u\n",level,b->escapes,i,px,py,b->escape_heading);}
    else{const uint8_t *sector=g->map.data+g->map.sectors+p->entity.sector*20;
     fprintf(stderr,"map%u route escape blocked frame%u at%d,%d floor%d ceiling%d flags%x line%d\n",level,i,px,py,s16(sector),s16(sector+2),p->entity.body.flags,b->combat_route.blocking_line);
     b->escape_heading=(uint16_t)(aim+(++b->escapes%8)*8192);b->escape_ticks=24;
    }
    b->stalled=0;
   }
   if(b->escape_ticks){--b->escape_ticks;aim=b->escape_heading;forward=1;back=strafe=0;}
  }else{b->stalled=0;b->escape_ticks=0;}
  /* Supply groups are not active combat. The original removal path leaves
   * their VM counters alone; do not require every script to retire before
   * following an already opened door. Collect useful supplies normally. */
  if(route_script_guard && !enemy && (!goal || goal->type==0xe1) && !campaign_group_pickup(g,goal))forward=back=strafe=0;
  avoid_pit_input(g,&b->combat_route,aim,&forward,&back,&strafe);
  dodge_projectiles(g,&b->combat_route,aim,&forward,&back,&strafe);
  b->door_wait_frames+=(unsigned)closing_door_wait(g,&aim,&forward,&back,&strafe);
  ssa_pc_input_relative(input,(int16_t)(aim-p->motion.movement.heading),level>=3?bot_runtime(g)->pitch-(fire?aim_pitch:0):0);
  ssa_pc_input_key(input,'W',forward,0);ssa_pc_input_key(input,'A',strafe<0,0);ssa_pc_input_key(input,'D',strafe>0,0);
  ssa_pc_input_key(input,'S',back,0);
  ssa_pc_input_key(input,'E',i%30==0,0);ssa_pc_input_button(input,1,fire);
  ssa_pc_input_key(input,' ',
      navigation_jump(g,&b->combat_route,aim,forward,back,strafe,b->quiet_frames>=600) ||
      (route_allow_jump && (forward || back || strafe) && jump_floor_safe(g) && i%36<4) ||
      ((enemy && best<1300 && jump_floor_safe(g) &&
      (level<3 || (int64_t)enemy->body.z-p->entity.body.z<=48*65536)) && i%(level>=8?36:90)<4),0);
  if(level>=2)ssa_pc_input_key(input,'H',i%720==120,0);

 }
 SsaPcInputSample sample;
 if(ssa_pc_input_sample(input,&sample)!=1)return -1;
 cmd->keys=sample.keys;cmd->yaw_delta=(int16_t)sample.yaw_delta;cmd->jump_down=sample.jump_down;
 cmd->controls_enabled=sample.enabled;cmd->fire_held=sample.held;cmd->fire_pressed=sample.pressed;
 cmd->free_aim=level>=3;cmd->pitch_delta=sample.pitch_delta;
 if(level==0){
    /* The team scheduler changes encounter timing. Clear stragglers before
     * entering the final arena; all actions still use normal movement/fire. */
    if(g->score>=16000 && g->players[bot_slot].entity.body.x>2000*65536)b->cleanup_started=1;
    if(b->cleanup_started){
        SsaEntity *target=NULL;int best=INT_MAX;
        for(unsigned slot=0;slot<100;++slot){SsaScriptActor *a=&g->spawn.actors[slot];
            if(!a->owned || a->entity.type<0xcd || a->entity.type>0xd8 || a->activation.health<=0 || (a->entity.body.flags&0x20))continue;
            int x=a->entity.body.x/65536,y=a->entity.body.y/65536;
            if(x>3000)continue;
            int distance=abs(x-g->players[bot_slot].entity.body.x/65536)+abs(y-g->players[bot_slot].entity.body.y/65536);
            if(distance<best){target=&a->entity;best=distance;}
        }
        if(target){int x=target->body.x/65536,y=target->body.y/65536;int32_t slope;
            uint16_t angle=ssa_direction(&g->math,(int16_t)(x-g->players[bot_slot].entity.body.x/65536),(int16_t)(y-g->players[bot_slot].entity.body.y/65536));
            int visible=ssa_weapon_aim_query(&sight,&g->players[bot_slot].entity,0,0,0x600000,angle,2000*65536,&slope)==1 && sight.target==target;
            if(!visible){int cleanup_x=x,cleanup_y=y;
                /* Optional stragglers behind closed routes must not replace
                 * the ordinary exploration input with an endless partial path. */
                if(route(g,x,y,&cleanup_x,&cleanup_y)!=1)return 1;
                angle=ssa_direction(&g->math,(int16_t)(cleanup_x-g->players[bot_slot].entity.body.x/65536),(int16_t)(cleanup_y-g->players[bot_slot].entity.body.y/65536));}
            cmd->yaw_delta=(int16_t)(angle-g->players[bot_slot].motion.movement.heading);
            cmd->keys=(!visible || best>700)?0x40:0;cmd->fire_held=(unsigned)visible;cmd->fire_pressed=(unsigned)visible;
        }
    }

 }
 (void)b_unused_pickups;return 1;
}
