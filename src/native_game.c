#include "native_player_access.h"
#include "native_ledge_rescue.h"
#include "ssa/weapon_order.h"
#include "ssa/weapon_switch.h"
#include "ssa/native_game.h"
#include "native_balance.inc"
#include "ssa/room_preview.h"
#include "ssa/pc_renderer.h"
#include "ssa/pc_scene.h"
#include "ssa/settings.h"
#include "coop_internal.h"
#include <limits.h>
#include <stdlib.h>
#include "ssa/weapon_progress.h"
#include <stdio.h>
#include <string.h>

#include "native_audio.inc"
#include "native_custom.inc"
/* Copy only completed enemy bodies before the simulation slot is reclaimed.
 * Detached snapshots never enter collision/AI lists or consume live slots. */
static void corpse_capture(void *context,const SsaScriptActor *a){
    SsaNativeGame *g=context;unsigned i;
    if(!g->keep_corpses || g->corpse_count>=SSA_ACTOR_CORPSE_LIMIT ||
       a->entity.type<0xcd || a->entity.type>0xd8 || a->activation.health>0 ||
       !a->group_released || !(a->entity.body.flags&0x20) || (a->entity.body.flags&0x80) ||
       a->animation>=SSA_ACTOR_RESOURCE_COUNT || a->animation_display_frame>=g->actor_assets.resources[a->animation].frames)return;
    i=g->corpse_count++;g->corpses[i].entity=a->entity;
    g->corpses[i].entity.owner=NULL;g->corpses[i].entity.sector_next=g->corpses[i].entity.sector_previous=NULL;
    g->corpses[i].entity.block_next=g->corpses[i].entity.block_previous=NULL;
    g->corpses[i].entity.body.flags=(uint16_t)((a->entity.body.flags&~0x40u)|0x20);
    g->corpses[i].animation=a->animation;g->corpses[i].frame=a->animation_display_frame;
    g->corpses[i].facing=a->activation.facing;g->corpses[i].owner=a->entity.player_index;
}
static int native_palette_step(SsaNativeGame *g){uint16_t flags=g->players[g->local_player].motion.movement.flags;
    return g->room_preview?ssa_palette_effect_custom_step(&g->preview_effect,&g->palette_effect,&g->damage.hurt_flash,flags):
        ssa_palette_effect_step(&g->palette_effect,&g->damage.hurt_flash,flags);
}
static int select_variant_player(SsaNativeGame *,unsigned,unsigned,unsigned);
static int alternate_sound(SsaNativeGame *g,unsigned i,unsigned id){if(g->coop_entry){ssa_coop_player_sound(g,i,id,0);return 0;}return i==g->local_player?sound(g,id):world_sound(g,id,&g->players[i].entity);}
/* Chainsaw has no collectible pickup. Reuse its original NETRICSA artwork,
 * reduced to a pickup-sized badge in the current world's indexed palette. */
static int arena_chainsaw_badge(SsaNativeGame *g)
{
    SsaActorResource *r=&g->actor_assets.resources[SSA_ACTOR_CHAINSAW_BADGE];
    uint8_t pixels[4096],colors[256]={0};unsigned i,j,m;size_t offset;
    const uint8_t *p=g->rom+0x44cf48;
    uint32_t address=(uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
    if(address<0x08000000)return -1;
    offset=address-0x08000000;
    if(offset>=g->rom_size || !ssa_lz77_decode(g->rom+offset,g->rom_size-offset,pixels,sizeof pixels,NULL))return -1;
    for(i=1;i<256;++i){unsigned c=g->rom[0xa8168+i*2]|(unsigned)g->rom[0xa8169+i*2]<<8,best=UINT32_MAX;
        for(j=1;j<256;++j){unsigned d=g->palette_effect.colors[j];
            int dr=(int)(c&31)-(int)(d&31),dg=(int)((c>>5)&31)-(int)((d>>5)&31),db=(int)((c>>10)&31)-(int)((d>>10)&31);
            unsigned error=(unsigned)(dr*dr+dg*dg+db*db);
            if(error<best){best=error;colors[i]=(uint8_t)j;}}}
    r->images=calloc(2,sizeof *r->images);if(!r->images)return -1;
    r->count=2;r->directions=r->frames=1;r->mip_flags=10;
    for(m=0;m<2;++m){SsaActorImage *im=&r->images[m];unsigned size=32u>>m,x,y;
        im->width=im->height=(uint16_t)size;im->origin_x=-(int16_t)(size/2);im->origin_y=-(int16_t)size;
        im->pixels=malloc(size*size);if(!im->pixels)return -1;
        for(x=0;x<size;++x)for(y=0;y<size;++y){unsigned sx=(2*x+1)*64/(2*size),sy=(2*y+1)*64/(2*size);
            im->pixels[x*size+y]=colors[pixels[((sy/8)*8+sx/8)*64+(sy&7)*8+(sx&7)]];}
    }
    return 1;
}
static int select_variant(SsaNativeGame *,unsigned,unsigned);
static void hud_health_update(SsaNativeGame *g)
{
    int16_t health=g->players[g->local_player].inventory.health;
    if(health<g->hud_health_before)g->hud_health_flash=40;
    g->hud_health_before=health;
}
static void alternate_before_player(SsaNativeGame *,unsigned);
static void alternate_after_player(SsaNativeGame *,unsigned);
#include "native_alternates.inc"
static void music(SsaNativeGame *g,unsigned command)
{
    if(g->music_mode==command)return;
    g->music_mode=command;++g->music_serial;
    if(g->audio_ops.music)g->audio_ops.music(g->audio_ops.context,command,g->level);
}
int ssa_native_game_bind_audio(SsaNativeGame *g,const SsaNativeAudioOps *ops)
{
    if(!g || !g->loaded || g->game.updating || (ops && (!ops->play || !ops->stop)))return -1;
    audio_unbind(g);
    if(ops){g->audio_ops=*ops;audio_listener(g);
        if(g->music_mode!=2 && g->audio_ops.music)g->audio_ops.music(g->audio_ops.context,g->music_mode,g->level);
    }else memset(&g->audio_ops,0,sizeof(g->audio_ops));
    return 1;
}
static void notice(SsaNativeGame *g,const char *text)
{snprintf(g->notice,sizeof(g->notice),"%s",text);g->notice_ticks=180;++g->notice_serial;}
static int original_notice(SsaNativeGame *g,unsigned id,unsigned value,unsigned y,unsigned font)
{
    g->hud.game_flags=g->frame_game.flags;
    if(ssa_hud_notice_set(&g->hud_notice,&g->hud,id,value,y,font)<0){g->error_line=__LINE__;return -1;}
    g->frame_game.flags=g->hud.game_flags;
    g->game.life_game.message_ticks=g->gameplay.life_game.message_ticks=(uint16_t)g->hud.notice_timer;
    ++g->notice_serial;return 0;
}
static int particle(SsaNativeGame *g,unsigned id,int32_t x,int32_t y,int32_t z)
{
    uint8_t occupied[100];unsigned i;int result;
    if(!g->alternates.enabled)return ssa_projectile_runtime_particle_held(&g->projectiles,id,x,y,z);
    memcpy(occupied,g->spawn.pool.occupied,sizeof occupied);
    result=ssa_projectile_runtime_particle_held(&g->projectiles,id,x,y,z);
    for(i=0;i<100;++i)if(!occupied[i] && g->spawn.pool.occupied[i])
        g->alternates.flash_left[i]=(uint8_t)(id==8 && g->alternates.firing_left);
    return result;
}
static int particle_sound(void *p,const SsaProjectileRuntime *r,const SsaProjectile *e,unsigned id)
{(void)r;return world_sound(p,id,e->entity);}
static int combat_event(void *p,const SsaCombatRuntime *r,const SsaCombatDamageTarget *v,
 SsaCombatDamageEvent kind,uint32_t a,uint32_t b)
{
    (void)r;(void)b;
    if(kind==SSA_COMBAT_DAMAGE_SOUND){world_sound(p,a,v->entity);return 0;}
    return -1;
}
static int player_event(void *p,SsaPlayerGameplay *player,enum SsaPlayerLifecycleEvent kind,
 int32_t a,int32_t b,int32_t c,int32_t d)
{
    SsaNativeGame *g=p;
    if(kind==SSA_LIFECYCLE_WEAPON_ANIMATION)return ssa_weapon_runtime_respawn(ssa_native_player_weapon(g,player->runtime->player->entity.player_index),(uint16_t)a,(uint16_t)b);
    if(kind==SSA_LIFECYCLE_EFFECT){
        if(g->arena_mode){unsigned i=player->runtime->player->entity.player_index;
            /*06154 requests this while the body is unlinked. Allocate after
             * the composed tick, once all registered-player contracts hold. */
            g->arena_respawn_effect[i].pending=1;g->arena_respawn_effect[i].id=(unsigned)a;
            g->arena_respawn_effect[i].x=b;g->arena_respawn_effect[i].y=c;g->arena_respawn_effect[i].z=d;return 0;}
        return particle(g,(unsigned)a,b,c,d);
    }
    if(kind==SSA_LIFECYCLE_NOTICE)return original_notice(g,(unsigned)a,(unsigned)b,(unsigned)c,(unsigned)d);
    if(kind==SSA_LIFECYCLE_MODE){(void)player;music(g,(unsigned)a);return 0;}
    return -1;
}
static int player_animation(void *p,SsaPlayerRuntime *r,unsigned id,unsigned period)
{
    SsaNativeGame *g=p;
    if(id==0x68){if(g->arena_mode)++g->deaths[r->player->entity.player_index];g->death_facing[r->player->entity.player_index]=r->player->motion.facing;
        if(r==&g->player)g->player_death_facing=r->player->motion.facing;}
    return ssa_actor_animation_set(ssa_native_player_animation(g,r->player->entity.player_index),(uint16_t)id,(uint16_t)period)<0?-1:0;
}
static int player_sound(void *p,SsaPlayerRuntime *r,unsigned id)
{
    SsaNativeGame *g=p;
    /* Player line interactions forward mover audio through this callback.
     * Keep it on the mover's source: a local PLAY would leave a second tied
     *67 sequence alive after the mover-owned loop is stopped. */
    if(id==0x67 || id==0x68)return mover_sound(g,id);
    if(id==13 || id==14){
        const SsaBody *b=&r->player->entity.body;
        const SsaBody *before=&g->audio_player_before[r->player->entity.player_index];
        int64_t dx=(int64_t)b->x-before->x,dy=(int64_t)b->y-before->y;
        /* Retain the recovered camera's left/right cadence, but only emit
         * walking sounds after actual grounded movement (at least1/16 unit).
         * In particular, jump bob and pushing into a wall are not footsteps. */
        if(!r->player->inventory.health || !(r->player->motion.movement.keys&0x3c0) ||
           b->z!=(int32_t)b->floor*65536 ||
           before->z>(int32_t)before->floor*65536 ||
           (dx> -4096 && dx<4096 && dy> -4096 && dy<4096))return 0;
    }
    world_sound(g,id,&r->player->entity);return 0;
}
static int cd_event(void *p,const SsaEnemyCd *cd,SsaEnemyCdEvent kind,SsaEntity *other,
 int32_t a,int32_t b,int32_t d)
{
    (void)other;(void)b;(void)d;
    if(kind==SSA_ENEMY_CD_ANIMATION)return 0; /* metadata already committed */
    if((kind==SSA_ENEMY_CD_SOUND || kind==SSA_ENEMY_CD_STOP_SOUND) && a==0x3a && ((SsaNativeGame *)p)->audio_ops.source)return 0;
    if(kind==SSA_ENEMY_CD_SOUND){world_sound(p,(unsigned)a,cd->activation->entity);return 0;}
    if(kind==SSA_ENEMY_CD_STOP_SOUND){world_stop(p,(unsigned)a,cd->activation->entity);return 0;}
    return -1;
}
static int enemy_event(void *p,const SsaEnemyControl *c,const SsaEnemyControlEvent *e)
{
    if(e->kind==SSA_ENEMY_CONTROL_ANIMATION)return 0;
    if((e->kind==SSA_ENEMY_CONTROL_SOUND || e->kind==SSA_ENEMY_CONTROL_STOP_SOUND) &&
       e->args[0]==0x4e && c->activation->entity->type==0xce && ((SsaNativeGame *)p)->audio_ops.source)return 0;
    if(e->kind==SSA_ENEMY_CONTROL_SOUND){world_sound(p,(unsigned)e->args[0],c->activation->entity);return 0;}
    if(e->kind==SSA_ENEMY_CONTROL_STOP_SOUND){world_stop(p,(unsigned)e->args[0],c->activation->entity);return 0;}
    if(e->kind==SSA_ENEMY_CONTROL_MUSIC){music(p,(unsigned)e->args[0]);return 0;}
    if(e->kind==SSA_ENEMY_CONTROL_NOTICE)return original_notice(p,(unsigned)e->args[0],(unsigned)e->args[1],(unsigned)e->args[2],(unsigned)e->args[3]);
    return -1;
}
static int script_particle(void *p,const SsaScriptSpawn *s,unsigned id,int32_t x,int32_t y,int32_t z)
{(void)s;return particle(p,id,x,y,z);}
static int rescue_particle(void *p,const SsaScriptSpawn *s,unsigned id,int32_t x,int32_t y,int32_t z)
{
    /* Rescue runs after the composed tick, outside the script VM's held scope. */
    SsaNativeGame *g=p;(void)s;
    return ssa_projectile_runtime_particle(&g->projectiles,id,x,y,z,&g->combat_ops);
}
static int script_event(void *p,const SsaScriptSpawn *s,unsigned slot,SsaEnemyActivationEvent kind,
 int32_t a,int32_t b,int32_t c,int32_t d)
{
    if(kind==SSA_ENEMY_ACTIVATION_SOUND){world_sound(p,(unsigned)a,slot<100?&s->actors[slot].entity:NULL);return 0;}
    if(kind==SSA_ENEMY_ACTIVATION_MUSIC){music(p,(unsigned)a);return 0;}
    if(kind==SSA_ENEMY_ACTIVATION_ANIMATION)return 0;
    if(kind==SSA_ENEMY_ACTIVATION_NOTICE)return original_notice(p,(unsigned)a,(unsigned)b,(unsigned)c,(unsigned)d);
    return -1;
}
static int pickup_particle(void *p,const SsaPickupRespawnRuntime *r,unsigned id,int32_t x,int32_t y,int32_t z)
{(void)r;return particle(p,id,x,y,z);}
static void pickup_event(void *p,const SsaPickupRuntime *r,unsigned player,
 enum SsaPickupEvent kind,unsigned a,unsigned b)
{
    SsaNativeGame *g=p;
    SsaAlternateWeapons *alt=ssa_native_player_alternates(g,player);
    (void)b;
    if(kind==SSA_PICKUP_MESSAGE && alt->enabled && !alt->dual_colts && r->current.item==0x20){
        unsigned i,colts=0;SsaInventory *inv=&g->players[player].inventory;
        for(i=0;i<inv->pending_count;++i)colts+=inv->pending_weapons[i]==2;
        if((inv->weapons&2) || colts>=2){alt->dual_colts=alt->equip_dual=1;
            if(!g->arena_mode && !g->coop_entry)g->pickup.repeat_weapon=0;}
    }
    if(g->coop_entry){
        if(kind==SSA_PICKUP_SOUND)ssa_coop_player_sound(g,player,a,0);
        if(kind==SSA_PICKUP_MESSAGE && g->coop_effect_sounds && player==g->local_player){
            g->coop_effect_sounds->notice=a;g->coop_effect_sounds->notice_y=48;
        }
        return;
    }
    if(player!=g->local_player)return;
    if(kind==SSA_PICKUP_SOUND)sound(g,a);
    else if(kind==SSA_PICKUP_MESSAGE)(void)original_notice(g,a,0,48,0);
}

static int projectile_particle(void *p,const SsaProjectileRuntime *r,unsigned id,int32_t x,int32_t y,int32_t z)
{(void)r;return particle(p,id,x,y,z);}
void ssa_coop_alternate_shot(SsaNativeGame *g,const SsaWeaponRuntime *w){
    {
            unsigned player=w->controller.source->player_index;
            SsaAlternateWeapons *alt=ssa_native_player_alternates(g,player);SsaWeaponRuntime *wr=ssa_native_player_weapon(g,player);
            alt->firing_left=alt->enabled && alt->variant?alt->next_left:0;
            if(alt->enabled && alt->variant)alt->next_left^=1;
            if(alt->enabled){
                SsaWeaponObject *hand=&alt->hands[alt->firing_left];
                *hand=wr->object;
                (void)ssa_weapon_animation_set(hand,11,g->weapon_rules.period[1]);
                (void)ssa_weapon_animation_resolve(hand,&g->weapon_animations);
                ++alt->shot_serial;
                if(alt->next_shot+20<alt->clock)
                    alt->next_shot=alt->clock;
                alt->next_shot+=alt->variant?270:540;
                ++alt->rounds[alt->firing_left];
                if(alt->rounds[alt->variant?alt->next_left:0]>=6){
                    alt->reload_phase=1;
                    alt->reload_dual=alt->variant;
                }
                /* A second controller phase may finish this shot, but must
                 * not begin another before the next clock deadline. */
                wr->fire_inhibited=1;
            }
        }
}
static int weapon_event(void *p,const SsaWeaponRuntime *w,SsaWeaponEvent *e)
{
    SsaNativeGame *g=p;
    if(w!=&g->weapon && e->kind==SSA_WEAPON_SOUND_PLAY){e->result=world_sound(g,(unsigned)e->args[0],w->controller.source);return 0;}
    if(w!=&g->weapon && e->kind==SSA_WEAPON_SOUND_STOP){world_stop(g,(unsigned)e->args[0],w->controller.source);return 0;}
    if(e->kind==SSA_WEAPON_SOUND_PLAY){e->result=weapon_sound(g,(unsigned)e->args[0]);return 0;}
    if(e->kind==SSA_WEAPON_SOUND_STOP){stop_sound(g,(unsigned)e->args[0]);return 0;}
    if(e->kind==SSA_WEAPON_PARTICLE){
        if(e->args[0]==8)ssa_coop_alternate_shot(g,w);
        if(g->arena_mode){uint8_t occupied[100];unsigned i;int result;
            memcpy(occupied,g->spawn.pool.occupied,sizeof occupied);
            result=particle(g,(unsigned)e->args[0],e->args[1],e->args[2],e->args[3]);
            for(i=0;i<100;++i)if(!occupied[i] && g->spawn.pool.occupied[i])g->particle_owner[i]=w->controller.source->player_index;
            return result;
        }
        return particle(g,(unsigned)e->args[0],e->args[1],e->args[2],e->args[3]);
    }
    if(e->kind==SSA_WEAPON_REQUEST && ((uint32_t)e->args[0]==0x80000009 || (uint32_t)e->args[0]==0x40000009)){
        g->damage.hurt_flash=(uint32_t)e->args[0];return 0;
    }
    return -1;
}
static int impact_particle(void *p,unsigned id,int32_t x,int32_t y,int32_t z)
{return particle(p,id,x,y,z);}
static int weapon_impact(void *p,const SsaWeaponRuntime *w,const SsaWeaponHit *h)
{
    SsaNativeGame *g=p;SsaWeaponImpactOps ops={impact_particle,p};
    return ssa_weapon_impact(&g->impact,w->controller.source,g->weapon_game.motion_index,
        (uint16_t)w->player->weapon.current,h->target!=NULL,h->x,h->y,h->z,&ops);
}
/* Presentation-only exact contact; never reuse the gameplay aim workspace. */
static int sight_target(SsaNativeGame *g,int32_t *x,int32_t *y,int32_t *height)
{
    SsaEntity *source=&g->players[g->local_player].entity;SsaWeaponHit hit;
    int32_t slope=g->weapon.controller.aim_slope,z=96*65536;
    uint16_t heading=(uint16_t)((unsigned)g->players[g->local_player].motion.facing<<8);
    if(g->player.free_aim || (g->vertical_aim && !g->gba_view && g->player.pose.third_person) ||
       (g->gameplay.weapon.current==3 && !g->weapon.alternate_shotgun))
        heading=g->players[g->local_player].motion.movement.heading;
    if(g->player.free_aim){int32_t sine,cosine;
        ssa_sincos(&g->math,(uint16_t)g->player.pitch,&sine,&cosine);
        slope=(int32_t)((int64_t)sine*65536/cosine);
        z=g->player.camera.eye_z-source->body.z;
    }
    if(ssa_weapon_hit_query_unlimited(&g->camera_trace,source,heading,z,slope,&hit,1)<0)return -1;
    g->hud_target_player=0;
    if(g->arena_mode && hit.target && !(hit.target->body.flags&0x20)){
        unsigned i;
        for(i=0;i<g->player_count;++i)if(i!=g->local_player &&
            hit.target==&g->players[i].entity && g->players[i].inventory.health>0){
            g->hud_target_player=i+1;break;}
    }
    if(g->hud_style==SSA_HUD_CLASSIC){unsigned i;
        g->crosshair_health=0;g->crosshair_maximum=0;
        if(g->hud_target_player){
            g->crosshair_health=g->players[g->hud_target_player-1].inventory.health;
            g->crosshair_maximum=100; /* Player health baseline, including overheal. */
        }else if(hit.target && !(hit.target->body.flags&0x20))for(i=0;i<100;++i){
            const SsaScriptActor *a=&g->spawn.actors[i];
            if(a->owned && &a->entity==hit.target && a->activation.health>0){
                g->crosshair_health=a->activation.health;
                g->crosshair_maximum=ssa_enemy_initial_health(a->entity.type);
                if(a->entity.type==0xcd && ssa_balance_kamikaze(g->damage.alternate_balance))
                    g->crosshair_maximum=(int)ssa_balance_kamikaze_health(g->damage.alternate_balance);
                break;}}
    }
    if(hit.impact){*x=hit.x;*y=hit.y;*height=hit.z;}
    else {int64_t h=(int64_t)g->camera_trace.shoot_z+(int64_t)g->camera_trace.range*slope/65536;
        *x=g->camera_trace.end_x;*y=g->camera_trace.end_y;
        *height=h>INT32_MAX?INT32_MAX:h<INT32_MIN?INT32_MIN:(int32_t)h;
    }
    return 1;
}
static int gba_cursor(SsaNativeGame *g,SsaWeaponObject *object)
{
    SsaBody still=g->players[g->local_player].entity.body;
    SsaPlayerVertical vertical=g->players[g->local_player].vertical;
    SsaCamera eye={0};SsaCameraFrame frame={0};
    int32_t x,y,z,sine,cosine;int64_t depth,scale,screen,eye_z;
    if(sight_target(g,&x,&y,&z)<0)return -1;
    /* Use a non-bobbing eye for the HUD, retaining the actual chase-camera
     * offset. Reuse original lowering, stair and clamp handling on copies;
     * eye recovery has already advanced this frame and must not advance twice. */
    still.velocity_x=still.velocity_y=0;vertical.flags&=(uint16_t)(UINT16_MAX ^ 4u);
    (void)ssa_camera_step(&still,&vertical,&eye,&frame,&g->math);
    eye_z=(int64_t)g->player.pose.z+eye.eye_z-g->player.camera.eye_z;
    ssa_sincos(&g->math,g->players[g->local_player].motion.movement.heading,&sine,&cosine);
    depth=(((int64_t)x-g->player.pose.x)*sine+((int64_t)y-g->player.pose.y)*cosine)/65536;
    if(depth<=0){object->y=0x5000;return 1;}
    /* D490's distance table and vertical projection, then the reference
     * display's120-to160 scaling. Keep8.8 precision until OAM placement. */
    if(g->gba_view){
        if(depth/65536>65535)depth=INT64_C(65535)*65536;
        scale=((int64_t)0x55b05a*(g->actor_assets.reciprocal[depth/65536]>>8)>>16)>>8;
        screen=80*256-((int64_t)z-eye_z)*(scale+scale/2)/(16*65536*12);
    }
    else screen=80*256-(int64_t)(((double)z-eye_z)/depth*(2.0*0x55b05a/65536.0)*ssa_pc_scene_fov_scale(g->fov_offset)*256);
    object->y=(int32_t)(screen<2*256?2*256:screen>157*256?157*256:screen);
    return 1;
}
static void hud_state(SsaNativeGame *g)
{
    SsaInventory *i=&g->players[g->local_player].inventory;unsigned slot;
    g->hud.boss_present=0;g->hud.boss_health=0;g->hud.boss_max_health=3000;
    if(g->spawn.game.boss)for(slot=0;slot<100;++slot)
        if(g->spawn.actors[slot].owned && &g->spawn.actors[slot].entity==g->spawn.game.boss){
            g->hud.boss_present=1;g->hud.boss_health=g->spawn.actors[slot].activation.health;
            if(g->spawn.actors[slot].entity.body.flags&0x400)g->hud.boss_max_health=6000;
            break;}
    g->hud.local_flags=g->players[g->local_player].motion.movement.flags;
    g->hud.current_weapon=g->gameplay.weapon.requested;g->hud.weapon_action=g->gameplay.weapon.current;
    g->hud.weapon_flags=g->gameplay.weapon.flags;g->hud.aim_marker=g->weapon.controller.aim.marker;
    g->hud.health=i->health;g->hud.armor=i->stat_c4;
    g->hud.score=g->score;g->hud.time=g->frame_game.elapsed;g->hud.game_flags=g->frame_game.flags;
    g->hud.game_value=g->game.life_game.continue_flag;
    memcpy(g->hud.player_values,g->frags,sizeof g->hud.player_values);
    g->hud.notice_timer=(int16_t)g->game.life_game.message_ticks;
    memcpy(g->hud.ammo,i->ammo,sizeof(g->hud.ammo));
}
static int sprite_handler(void *p,SsaSpriteDispatch *d,uint32_t entry,unsigned slot)
{
    SsaNativeGame *g=p;int result;(void)entry;
    if(d!=&g->sprites || slot>=84)return -1;
    hud_state(g);
    if(g->arena_mode && d->objects[slot]->type==17){d->objects[slot]->flags&=~UINT32_C(1);return 0;}
    result=d->objects[slot]->type==13?
        ssa_hud_notice_step(d->objects[slot],&g->hud,&g->hud_notice,&g->weapon_animations,g->frame_game.ticks):
        ssa_hud_sprite_step(d->objects[slot],&g->hud);
    if(result==1 && (g->gba_view || !g->vertical_aim) && d->objects[slot]->type==18 && (d->objects[slot]->flags&1))
        result=gba_cursor(g,d->objects[slot]);
    g->frame_game.flags=g->hud.game_flags;
    g->game.life_game.message_ticks=g->gameplay.life_game.message_ticks=(uint16_t)g->hud.notice_timer;
    if(!g->arena_mode)memcpy(g->players[g->local_player].inventory.ammo,g->hud.ammo,sizeof(g->hud.ammo));
    return result==1?0:-1;
}
static int external(void *p,SsaGameRuntime *r,SsaFrameStage stage)
{
    SsaNativeGame *g=p;
    if(g->arena_mode && stage==SSA_FRAME_POLL){r->frame->processed_input=0;return 0;}
    if(g->arena_mode && stage==SSA_FRAME_DISTRIBUTE){unsigned i;
        for(i=0;i<g->player_count;++i){SsaPcInputSample *s=&g->arena_input[i];SsaPlayerRuntimeInput *in=&r->input.entities.players[i];
            SsaPcInputSample neutral={0};SsaPlayerRuntime *pr=ssa_native_player_runtime(g,i);unsigned weapon=g->arena_weapon[i];
            if(!s->enabled){SsaWeaponRuntime *wr=ssa_native_player_weapon(g,i);
                /* Cancel accepted clicks on the agreed tick, never from a
                 * local focus/pause callback. Already-started animations may
                 * finish; no deferred second Colt shot survives the pause. */
                wr->fire_pending_weapon=wr->time_strike_empty_pending=wr->colt_pair_pending=0;
                s=&neutral;weapon=0;
            }
            if(s->enabled)pr->free_aim=(uint8_t)((g->arena_rules&SSA_ARENA_VERTICAL_AIM) && g->arena_free_aim[i]);
            if(!(g->arena_rules&SSA_ARENA_VERTICAL_AIM))pr->free_aim=0;
            if(!pr->free_aim)pr->pitch=0;
            in->keys=s->keys;in->yaw_delta=s->yaw_delta;in->pitch_delta=pr->free_aim?s->pitch_delta:0;
            in->jump_down=(uint8_t)((g->arena_rules&SSA_ARENA_JUMP) && s->jump_down);in->controls_enabled=s->enabled;
            r->input.held[i]=s->held;r->input.pressed[i]=s->pressed;
            if(weapon>=1 && weapon<=10 && (ssa_native_player_gameplay(g,i)->weapon.requested!=weapon ||
               ssa_native_player_alternates(g,i)->requested_variant!=g->arena_variant[i]))
                (void)select_variant_player(g,i,weapon,g->arena_variant[i]);
            if((g->arena_rules&SSA_ARENA_THIRDPERSON) && s->view_toggle && s->enabled){
                ssa_player_runtime_key(pr,'H',1,0,1);ssa_player_runtime_key(pr,'H',0,0,1);}

        }return 0;
    }
    if(stage==SSA_FRAME_POLL && g->custom.enabled)custom_tick(g);
    if(stage==SSA_FRAME_POLL)return ssa_pc_input_runtime_poll(&g->input_runtime);
    if(stage==SSA_FRAME_DISTRIBUTE)return ssa_pc_input_runtime_distribute(&g->input_runtime);
    if(stage==SSA_FRAME_CONTROL){
        if(g->arena_mode){if(g->damage.winner){
            /* Winning damage can land after the victim's lifecycle update.
             * Freezing skips that next update (and its death animation/count).
             * Finalize only deaths not already entered, once per match. */
            if(!g->finished){unsigned i;for(i=0;i<g->player_count;++i)
                if(g->players[i].inventory.health==0 && !(g->players[i].motion.movement.flags&0x10))++g->deaths[i];}
            g->frame_game.flags|=1;g->finished=1;
        }return 0;}
        /* The frontend owns the original terminal fade and level/menu handoff.
         * Freeze here if a headless caller has not consumed that boundary. */
        if(r->life_game.input_state==3){
            if(!g->finished){music(g,9);notice(g,g->level+1<SSA_NATIVE_CAMPAIGN_LEVELS?
                "Level complete. Press Enter for the next level.":"Final level complete. Press Enter for the ending.");}
            g->finished=1;g->frame_game.flags|=1;
        }
        if(r->life_game.input_state==4)g->frame_game.flags|=1;
        return 0;
    }
    if(stage==SSA_FRAME_PREPARE_SPRITES){
        {unsigned i;for(i=0;i<g->player_count;++i)alternate_after_player(g,i);}
        if(g->arena_mode){unsigned i;for(i=0;i<g->player_count;++i)if(i!=g->local_player)ssa_native_player_weapon(g,i)->object.flags&=~UINT32_C(1);}
        if(g->player.pose.third_person)g->weapon.object.flags&=~UINT32_C(1);
        return ssa_sprite_cache_prepare(&g->cache,&g->sprites,&g->sprite_assets,g->local_player)<0?-1:0;
    }
    if(stage==SSA_FRAME_BUILD_OAM){
        g->oam.counter=g->sprites.counter;
        if(ssa_native_game_build_oam(g,&g->oam,&g->sprites)<0)return -1;
        return ssa_sprite_cache_flush(&g->cache,&g->sprite_assets)<0?-1:0;
    }
    return -1;
}
static int stage_before(void *p,const SsaGameRuntime *r,SsaFrameStage stage)
{SsaNativeGame *g=p;(void)r;g->error_stage=(uint32_t)stage;hud_health_update(g);
    if(stage==SSA_FRAME_ENTITIES)audio_player_begin(g);
    else if(stage==SSA_FRAME_MOVERS)audio_player_motion(g);
    else if(stage==SSA_FRAME_SPRITE_CONTROLLERS){
        {unsigned i;for(i=0;i<g->player_count;++i){alternate_before_player(g,i);
            if(g->players[i].motion.movement.flags&8)ssa_native_player_weapon(g,i)->fire_inhibited=1;}}
        /* Pickups have already run. Compare after weapon controllers so a
         * same-frame pickup cannot mask actual ammo consumption. */
        memcpy(g->hud_ammo_before,g->players[g->local_player].inventory.ammo,sizeof g->hud_ammo_before);
        if(g->players[g->local_player].motion.movement.flags&8)g->weapon.fire_inhibited=1;
    }
    return 0;}
static int entity_before(void *p,const SsaEntityRuntime *r,uint32_t entry,unsigned slot)
{SsaNativeGame *g=p;(void)r;g->error_entry=entry;g->error_slot=slot;hud_health_update(g);
    if(slot<100 && g->spawn.actors[slot].owned && g->spawn.actors[slot].entity.type>=0xcd &&
       g->spawn.actors[slot].entity.type<=0xd8)(void)audio_entity_source(g,slot);
    return 0;}
static int render_event(void *p,SsaRenderView *v,SsaRenderViewEvent event,uint32_t arg)
{
    SsaNativeGame *g=p;
    if(event==SSA_RENDER_VIEW_CLEAR)return ssa_world_scene_clear(&g->world_scene,(uint8_t)arg);
    if(event==SSA_RENDER_VIEW_WORLD && g->custom.architecture)return 1;
    if(event==SSA_RENDER_VIEW_WORLD)return ssa_world_scene_draw(&g->world_scene,&v->camera,
        (uint8_t)g->frame_game.counter,g->players[g->local_player].motion.movement.heading);
    return -1;
}
static int update_use_prompt(SsaNativeGame *g);
/* Build detached observer sprites through the shared HUD/weapon compositor.
 * Neither HUD handlers nor cache/OAM writes may touch canonical objects. */
static int coop_weapon_view(SsaNativeGame *g){
    SsaSpriteDispatch d={0};SsaWeaponObject objects[SSA_SPRITE_CAPACITY]={0};
    unsigned slot=g->weapon.object.slot;
    g->oam.count=0;g->pc_weapon_separate=0;
    for(unsigned i=0;i<6;++i)g->original_hud_oam[i].count=0;
    if(g->hud_suppressed)return 1;
    if(slot>=SSA_SPRITE_CAPACITY)return -1;
    for(unsigned i=0;i<SSA_SPRITE_CAPACITY;++i)d.objects[i]=&objects[i];
    SsaWeaponObject *weapon=&objects[slot];*weapon=g->weapon.object;
    weapon->active_index=0;weapon->previous_frame=0xffff;
    if(!g->player.pose.third_person && g->players[g->local_player].inventory.health>0 && weapon->animation!=0xffff){
        if(ssa_weapon_animation_resolve(weapon,&g->weapon_animations)!=1)return -1;
        if((weapon->frame&0x3fff)!=0x3fff)d.active[d.active_count++]=slot;
    }
    /* Maps without weapon pickups defer controller updates until the first
     * intent. Raise only the snapshot at the native 8px/tick entry rate.
     * Leave the actual controller and later lowering/switching poses alone. */
    if(!g->coop_weapon_controls && !(g->gameplay.weapon.flags&0x100) &&
       weapon->y>0x5000 && weapon->y<=0xa000 && g->gameplay.weapon.current==g->gameplay.weapon.requested){
        int32_t entry_y=g->frame_game.counter>=10?0x5000:0xa000-(int32_t)g->frame_game.counter*0x800;
        if(weapon->y>entry_y)weapon->y=entry_y;
    }
    if(g->hud_style==SSA_HUD_ORIGINAL){
        SsaHudSpriteState hud=g->hud;SsaHudNotice notice=g->hud_notice;
        hud.time=g->frame_game.counter>0x57e04?0x57e04:g->frame_game.counter;
        hud.notice_timer=(int16_t)g->coop_visuals.notice_ticks;notice.progress=notice.count;
        /* Original number objects run least-significant first and normally
         * reuse the prior tick's layout. Prime this snapshot's complete text
         * before drawing any digit; never retain that state in live gameplay. */
        for(unsigned i=0;i<74;++i){
            SsaWeaponObject o=g->coop_visuals.hud_template[i];
            if((o.type==6 && o.subtype==2) || (o.type==9 && o.subtype==7) || (o.type==12 && o.subtype==4)){
                if(ssa_hud_sprite_step(&o,&hud)!=1)return -1;
            }else if(o.type==13 && !o.subtype && ssa_hud_notice_step(&o,&hud,&notice,&g->weapon_animations,0)!=1)return -1;
        }
        for(unsigned i=0;i<74;++i){
            unsigned at=i>=slot?i+1:i;SsaWeaponObject *o=&objects[at];
            *o=g->coop_visuals.hud_template[i];o->slot=(uint16_t)at;o->active_index=(uint16_t)d.active_count;
            d.active[d.active_count++]=at;
            if((o->type==13?ssa_hud_notice_step(o,&hud,&notice,&g->weapon_animations,0):
                ssa_hud_sprite_step(o,&hud))!=1)return -1;
            /* Co-op has respawns rather than the campaign's finite lives. */
            if(original_hud_group(o)==2)o->flags&=~UINT32_C(1);
            if((g->gba_view || !g->vertical_aim) && o->type==18 && (o->flags&1) && gba_cursor(g,o)<0)return -1;
            if(ssa_weapon_animation_resolve(o,&g->weapon_animations)!=1)return -1;
        }
    }
    g->oam.counter=(uint16_t)g->frame_game.counter;
    if(ssa_sprite_cache_prepare(&g->cache,&d,&g->sprite_assets,g->local_player)<0 ||
       ssa_native_game_build_oam(g,&g->oam,&d)<0 ||
       ssa_sprite_cache_flush(&g->cache,&g->sprite_assets)<0)return -1;
    return 1;
}
static unsigned classic_blood_size(const SsaNativeGame *g,unsigned animation){
    /* Ordinary hit spray is particle2; chainsaw hits use the separate
     * particle6 animation and retain their original size. */
    return ssa_balance_classic(g->damage.alternate_balance) && animation==g->particle_rules.animation[2];
}
int ssa_native_game_prepare_view(SsaNativeGame *g)
{
    unsigned i,n;
    if(!g || !g->loaded || g->game.updating || g->corpse_count>SSA_ACTOR_CORPSE_LIMIT ||
       g->coop_visuals.count>SSA_ACTOR_EFFECT_LIMIT ||
       ssa_render_view_pose(&g->render_view,&g->player.pose,g->players[g->local_player].motion.movement.heading,&g->map)<0)return -1;
    g->pc_camera=g->render_view.camera;g->render_pitch=g->player.pitch;g->pc_pose=g->player.pose;
    g->surface_decals.frame=g->frame_game.counter;
    weapon_bob_update(g);
    if(g->coop_visuals.enabled){
        hud_state(g);
        if(coop_weapon_view(g)<0 || (g->level_runtime.switches.count && update_use_prompt(g)<0))return -1;
    }
    /* Reference world pixels expand2x horizontally and4/3 vertically. */
    g->actor_scene.screen_x=g->weapon_bob_x>=0?(g->weapon_bob_x+256)/512:-(-g->weapon_bob_x+256)/512;
    g->actor_scene.screen_y=g->weapon_bob_y>=0?(g->weapon_bob_y*3+512)/1024:-(-g->weapon_bob_y*3+512)/1024;
    if(g->player.pose.third_person && !g->gba_view && g->vertical_aim){
        /* Camera convergence uses a common unlimited sight ray. Short melee reach
         * must not tilt the chase view when switching weapons. Attack queries
         * retain their own ROM weapon ranges. */
        if(sight_target(g,&g->pc_pose.target_x,&g->pc_pose.target_y,&g->pc_pose.target_z)<0)return -1;
        if(!ssa_view_angles(&g->pc_pose,&g->math,&g->pc_camera.heading,&g->render_pitch))return -1;
    }
    if(g->hud_style==SSA_HUD_CLASSIC || g->arena_mode){
        g->crosshair_y=80;
        if(g->gba_view || !g->vertical_aim){SsaWeaponObject cursor={0};
            if(gba_cursor(g,&cursor)<0)return -1;
            g->crosshair_y=cursor.y/256;
        }else if(!g->player.pose.third_person){int32_t x,y,z;
            if(sight_target(g,&x,&y,&z)<0)return -1;}
    }
    n=g->spawn.pool.active_count;
    for(i=0;i<n;++i){unsigned slot=g->spawn.pool.active_slots[i];SsaScriptActor *a=&g->spawn.actors[slot];
        g->source_z_offsets[i]=0;
        if(a->owned){g->sources[i]=(SsaActorSource){.entity=&a->entity,.animation=a->animation,
            .frame=a->animation_display_frame,.flags=a->entity.body.flags,
            .facing=a->activation.facing,.owner=a->entity.player_index};
            if(a->entity.type==0x96)g->sources[i].double_size=(uint8_t)classic_blood_size(g,a->animation);
            if(ssa_balance_classic(g->damage.alternate_balance) && g->damage.balance_difficulty==SSA_DIFFICULTY_MENTAL &&
               a->entity.type>=0xcd && a->entity.type<=0xd8 && a->activation.health>0)
                g->sources[i].fade=(uint8_t)(255-ssa_balance_opacity(g->frame_game.counter,slot+17));
            if(g->keep_corpses && a->entity.type>=0xcd && a->entity.type<=0xd8 &&
               a->activation.health<=0 && (a->entity.body.flags&0x20))g->sources[i].flags&=UINT16_C(0xffbf);
            if(g->alternates.enabled && g->alternates.flash_left[slot] && a->entity.type==0x96 &&
               a->animation==g->particle_rules.animation[8])g->sources[i].flags|=SSA_ACTOR_SCREEN_MIRROR;
            /* A controller can change animation while Time Strike freezes
             * 00908. Its previous displayed frame may belong to a longer
             * sequence. Repair only the render snapshot until playback resumes;
             * the canonical frozen animation, timers and AI stay untouched. */
            if((a->entity.body.flags&0x800) && !a->animation_frame && a->animation<SSA_ACTOR_ANIMATION_COUNT &&
               a->animation_display_frame<0xfffe && g->actor_assets.resources[a->animation].frames &&
               a->animation_display_frame>=g->actor_assets.resources[a->animation].frames){
                unsigned pos=g->actor_animations.offsets[a->animation];
                if(pos<SSA_ACTOR_ANIMATION_WORDS && g->actor_animations.words[pos]<g->actor_assets.resources[a->animation].frames)
                    g->sources[i].frame=g->actor_animations.words[pos];
            }
            if(g->projectiles.active[slot]){int32_t z;int64_t offset;
                if(ssa_projectile_runtime_render_z(&g->projectiles,slot,&z)<0)return -1;
                offset=(int64_t)z-a->entity.body.z;
                g->source_z_offsets[i]=offset<INT32_MIN?INT32_MIN:offset>INT32_MAX?INT32_MAX:(int32_t)offset;
            }
            if((g->player.pose.third_person || (g->arena_mode && g->particle_owner[slot]!=g->local_player)) && a->entity.type==0x96 && (g->sources[i].flags&0x2000))
                /* Particle IDs8..12 are fixed-screen weapon flashes. The
                 * reference fixed-screen projector ignores invisibility, so
                 * clear that mode as well as hiding this render snapshot. */
                g->sources[i].flags=(uint16_t)((g->sources[i].flags&UINT16_C(0xdfff))|0x80);
        }
        else {unsigned id=0;SsaPlayerSpawn *q;SsaActorAnimation *animation;
            while(id<g->player_count && g->combat.reserved[slot]!=&g->players[id].entity)++id;
            if(id==g->player_count)return -1;
            q=&g->players[id];animation=ssa_native_player_animation(g,id);
            g->sources[i]=(SsaActorSource){.entity=&q->entity,.animation=animation->animation,
                .frame=animation->frame,.flags=q->entity.body.flags,
                .facing=q->motion.facing,.owner=q->entity.player_index};
            if(q->motion.movement.flags&0x10)g->sources[i].facing=g->death_facing[id];
            /* Original body overlay family3 is the white shirt. Select only
             * the render appearance; player0 keeps its gameplay identity. */
            if(g->coop_visuals.enabled)g->sources[i].owner=g->player_colors[id];
            else if(!g->arena_mode)g->sources[i].owner=3;
            else {unsigned weapon=ssa_native_player_gameplay(g,id)->weapon.current;
                static const uint8_t pickups[10]={0x24,0x20,0x21,0x22,0x25,0x23,0x29,0x27,0x28,0x26};
                g->sources[i].owner=g->player_colors[id];
                if(id!=g->local_player && q->inventory.health>0 && !(q->motion.movement.flags&0x10) && weapon>=1 && weapon<=10){
                    unsigned pickup_animation=pickups[weapon-1];
                    g->sources[i].overhead_animation=(uint16_t)(weapon==1?SSA_ACTOR_CHAINSAW_BADGE:pickup_animation);
                    g->sources[i].overhead_frame=weapon==1?0:g->actor_animations.words[g->actor_animations.offsets[pickup_animation]];
                }}
            if(id!=g->local_player || g->player.pose.third_person)g->sources[i].flags&=UINT16_C(0xff7f);
            else g->sources[i].flags|=0x80;}
    }
    for(i=0;i<g->static_prop_count;++i){const SsaSpawnObject *p=&g->static_props[i];
        g->sources[n+i]=(SsaActorSource){.entity=&p->entity,.animation=p->animation,.flags=p->entity.body.flags,.facing=p->facing,
            .frame=(uint16_t)ssa_actor_decoration_frame(&g->actor_assets.resources[p->animation],g->decoration_ticks)};
        g->source_z_offsets[n+i]=0;
    }
    n+=g->static_prop_count;
    for(i=0;i<g->corpse_count;++i){SsaEntity *e=&g->corpses[i].entity;
        if(e->sector>=0 && (unsigned)e->sector<g->map.sector_count){
            const uint8_t *sector=g->map.data+g->map.sectors+20*(unsigned)e->sector;
            int floor=(int16_t)(sector[0]|(unsigned)sector[1]<<8);
            int64_t z=(int64_t)e->body.z+((int64_t)floor-e->body.floor)*65536;
            e->body.z=z<INT32_MIN?INT32_MIN:z>INT32_MAX?INT32_MAX:(int32_t)z;e->body.floor=(int16_t)floor;
        }
        g->sources[n+i]=(SsaActorSource){.entity=e,.animation=g->corpses[i].animation,.frame=g->corpses[i].frame,
            .flags=e->body.flags,.facing=g->corpses[i].facing,.owner=g->corpses[i].owner,.render_only=1};
        g->source_z_offsets[n+i]=0;
    }
    n+=g->corpse_count;
    for(i=0;i<g->coop_visuals.count;++i){
        const SsaCoopParticle *p=&g->coop_visuals.particles[i];
        uint16_t flags=p->entity.body.flags;
        if((flags&0x2000) && (g->player.pose.third_person || g->players[g->local_player].inventory.health<=0))
            flags=0x80;
        g->sources[n+i]=(SsaActorSource){.entity=&p->entity,.animation=p->animation.animation,
            .frame=p->animation.frame,.flags=flags,.render_only=1,
            .double_size=(uint8_t)classic_blood_size(g,p->animation.animation)};
        g->source_z_offsets[n+i]=0;
    }
    return 1;
}
int ssa_native_game_draw(SsaNativeGame *g)
{
    SsaRenderViewOps ops={render_event,g};const uint8_t *pixels;unsigned n;
    if(g && g->loaded && (g->players[g->local_player].motion.movement.flags&8)){
        SsaAutomapView map={0};SsaAutomapPoint points[100];uint8_t image[38400];unsigned i;
        const SsaEntity *body=&g->players[g->local_player].entity;int32_t sine,cosine,ex,ey;
        if(g->game.updating || g->error_line)return -1;
        map.x=map.player_x=body->body.x;map.y=map.player_y=body->body.y;
        map.heading=g->players[g->local_player].motion.movement.heading;map.facing=g->players[g->local_player].motion.facing;
        map.zoom=g->automap_zoom;map.scanline=g->automap_scanline;
        ssa_sincos(&g->math,(uint16_t)((unsigned)map.facing<<8),&sine,&cosine);
        ex=(int32_t)((int64_t)body->body.x+((int64_t)sine*64*map.zoom>>16));
        ey=(int32_t)((int64_t)body->body.y+((int64_t)cosine*64*map.zoom>>16));
        if(ssa_player_interaction_query_at(&g->automap_query,body,ex,ey)<0)return -1;
        map.contacts=g->automap_query.special_lines;map.contact_count=g->automap_query.special_count;
        map.entities=points;
        for(i=0;i<g->spawn.pool.active_count;++i){unsigned slot=g->spawn.pool.active_slots[i];
            SsaEntity *e=ssa_script_spawn_entity(&g->spawn,g->combat.reserved,slot);
            if(!e)return -1;
            points[map.entity_count++]=(SsaAutomapPoint){e->body.x,e->body.y};}
        if(ssa_automap_draw(image,sizeof image,&g->map,&g->math,&map)<0)return -1;
        for(i=0;i<38400;++i){unsigned at=0x46265c+2*image[i];g->rgb555[i]=(uint16_t)(g->rom[at]|(unsigned)g->rom[at+1]<<8);}
        return ssa_display_rgb888(g->rgb555,38400,g->rgb888,38400)<0?-1:1;
    }
    if(ssa_native_game_prepare_view(g)<0){fprintf(stderr,"Native view preparation failed.\n");return -1;}
    if(ssa_render_view_step(&g->render_view,&ops)<0){fprintf(stderr,"Native reference world rendering failed.\n");return -1;}
    pixels=ssa_world_scene_pixels(&g->world_scene);if(!pixels)return -1;
    if(g->custom.architecture){
        if(ssa_pc_scene_reference(&g->masked_reference_renderer,g,g->world_scene.framebuffer+SSA_SCENE_FRAME_PREFIX)<0)return -1;
        goto compose_reference;
    }
    if(g->surface_decals_enabled && ssa_surface_decals_reference(&g->surface_decals,&g->world_scene.planes,
        &g->render_view.camera,g->world_scene.framebuffer+SSA_SCENE_FRAME_PREFIX,SSA_SCENE_FRAME_BYTES)<0)return -1;
    if(g->surface_decals_enabled || g->water_reflections){
        if(ssa_water_begin(&g->water_render,&g->water_scene,&g->surface_decals,g->palette_effect.colors,
            g->render_view.camera.x/65536.0,g->render_view.camera.y/65536.0,g->render_view.camera.z/65536.0,
            g->frame_game.counter,g->surface_decals_enabled,g->water_reflections,120,120)<0)return -1;
        if(ssa_water_reference(&g->water_render,&g->world_scene.planes,&g->render_view.camera,
            g->world_scene.framebuffer+SSA_SCENE_FRAME_PREFIX,SSA_SCENE_FRAME_BYTES)<0)return -1;
        if(ssa_pc_renderer_reflect(&g->water_renderer,g,&g->render_view.camera,0,&g->water_render,NULL,
            g->world_scene.framebuffer+SSA_SCENE_FRAME_PREFIX)<0)return -1;}
    n=g->spawn.pool.active_count;
    if(g->sprite_shadows_enabled){SsaSpriteShadows shadows;
        if(ssa_sprite_shadows_prepare(&shadows,&g->map,&g->actor_assets,g->sources,n,&g->players[g->local_player].entity,
            &g->surface_decals,g->shadow_colors[0])<0 ||
           ssa_sprite_shadows_reference(&shadows,&g->actor_scene,&g->render_view.camera,g->frame_game.flags,
            g->sources,n+g->static_prop_count+g->corpse_count+g->coop_visuals.count,g->source_z_offsets)<0)return -1;
    }else if(ssa_actor_scene_draw_offsets(&g->actor_scene,&g->render_view.camera,g->frame_game.flags,g->sources,n+g->static_prop_count+g->corpse_count+g->coop_visuals.count,g->source_z_offsets)<0){
        fprintf(stderr,"Native reference actor rendering failed (%u sources).\n",n);return -1;}
    g->godrays.triangles=0;
    if(g->godrays_enabled && ssa_godrays_reference(&g->godrays,&g->actor_scene,&g->render_view.camera,g->palette_effect.colors)<0)return -1;
    if(g->map.masked_portals && ssa_pc_scene_reference(&g->masked_reference_renderer,g,
        g->world_scene.framebuffer+SSA_SCENE_FRAME_PREFIX)<0)return -1;
compose_reference:
    if(ssa_display_compose_gameplay(&g->registers,pixels,14400,
       g->palette_effect.colors,g->sprite_assets.palette,
       ((g->frame_game.counter && !g->coop_entry) || (g->coop_visuals.enabled && g->oam.count))?&g->oam:NULL,
       g->cache.tiles,sizeof(g->cache.tiles),g->rgb555,SSA_DISPLAY_PIXELS,
       g->players[g->local_player].inventory.health,g->players[g->local_player].inventory.stat_c4)<0){fprintf(stderr,"Native display composition failed.\n");return -1;}
    if((g->hud_style==SSA_HUD_CLASSIC || g->arena_mode) && !g->hud_suppressed){uint8_t canvas[38400],background[38400];unsigned i;
        if(ssa_native_game_hud_layers(g,canvas,background,sizeof canvas)!=1)return -1;
        for(i=0;i<38400;++i){if(canvas[i])g->rgb555[i]=ssa_classic_hud_blend555(g->sprite_assets.palette[canvas[i]]&0x7fff,g->rgb555[i],
                ssa_classic_hud_alpha(i%240,i/240,g->hud_netricsa_ticks,g->hud.boss_present && g->hud.boss_health>0));
            else if(background[i])g->rgb555[i]=ssa_classic_hud_darken555(g->rgb555[i]);}}
    {uint8_t cursor[SSA_CLASSIC_CROSSHAIR_PIXELS];int top,result=ssa_native_game_classic_crosshair(g,cursor,&top);unsigned i;
        if(result<0)return -1;
        if(result)for(i=0;i<SSA_CLASSIC_CROSSHAIR_PIXELS;++i){int y=top+(int)(i/SSA_CLASSIC_CROSSHAIR_SIZE);
            if(cursor[i] && y>=0 && y<160)g->rgb555[y*240+120-SSA_CLASSIC_CROSSHAIR_CENTER+i%SSA_CLASSIC_CROSSHAIR_SIZE]=g->sprite_assets.palette[cursor[i]]&0x7fff;}}
    return ssa_display_rgb888(g->rgb555,SSA_DISPLAY_PIXELS,g->rgb888,SSA_DISPLAY_PIXELS)<0?-1:1;
}
int ssa_native_game_classic_crosshair(const SsaNativeGame *g,uint8_t pixels[SSA_CLASSIC_CROSSHAIR_PIXELS],int *top)
{
    if(!g || !g->loaded || !pixels || !top)return -1;
    *top=g->crosshair_y-SSA_CLASSIC_CROSSHAIR_CENTER;memset(pixels,0,SSA_CLASSIC_CROSSHAIR_PIXELS);
    if(g->hud_style!=SSA_HUD_CLASSIC || g->hud_suppressed || g->finished ||
       g->players[g->local_player].inventory.health<=0 || (g->players[g->local_player].motion.movement.flags&0x18))return 0;
    return ssa_classic_hud_crosshair(&g->sprite_assets,g->crosshair_health,g->crosshair_maximum,pixels);
}
int ssa_native_game_classic_hud(const SsaNativeGame *g,uint8_t *canvas,size_t capacity)
{return ssa_native_game_classic_hud_layers(g,canvas,NULL,capacity);}
static void netricsa_weapons(SsaNetricsaJournal *next,const SsaNativeGame *g)
{
    unsigned owned=g->players[g->local_player].inventory.weapons&0x3ffu;
    /* Entry loadouts are familiar. Preserve unread discoveries already in
     * the carried journal instead of acknowledging all carried equipment. */
    if(!g->frame_game.counter)next->read_weapons|=(uint16_t)(owned&~next->weapons);
    next->weapons|=(uint16_t)owned;
    /* The first-level Schofield remains familiar even when picked up there. */
    if(g->level==0)next->read_weapons|=next->weapons&3u;
}
static int netricsa_history(SsaNetricsaJournal *j)
{
    uint32_t known,seen=0;unsigned i;
    if(j->order_count>22 || (j->weapons&~0x3ffu) || (j->enemies&~0xfffu) ||
       (j->read_weapons&~j->weapons) || (j->read_enemies&~j->enemies))return -1;
    known=(uint32_t)j->weapons|((uint32_t)j->enemies<<10);
    for(i=0;i<j->order_count;++i){unsigned id=j->order[i];uint32_t bit;
        if(id<1 || id>22)return -1;
        bit=UINT32_C(1)<<(id-1);
        if(!(known&bit) || (seen&bit))return -1;
        seen|=bit;
    }
    /* Snapshot-only discoveries join the end without changing live state.
     * Simultaneous discoveries have a stable weapon-then-enemy ID tie order. */
    for(i=0;i<22;++i)if((known&~seen)&(UINT32_C(1)<<i))j->order[j->order_count++]=(uint8_t)(i+1);
    return 1;
}
int ssa_native_game_netricsa_entries(SsaNetricsaJournal *out,const SsaNativeGame *g)
{
    SsaNetricsaJournal next;unsigned i;
    if(!out || !g || !g->loaded || g->game.updating)return -1;
    next=g->journal;netricsa_weapons(&next,g);
    for(i=0;i<12;++i)if(g->damage.enemy_kills[i])next.enemies|=(uint16_t)(1u<<i);
    /* Drains/hazards can kill without the ordinary damage statistics call. */
    for(i=0;i<100;++i){const SsaScriptActor *a=&g->spawn.actors[i];
        if(a->owned && a->entity.type>=0xcd && a->entity.type<=0xd8 &&
           a->activation.health<=0 && (a->entity.body.flags&0x20))next.enemies|=(uint16_t)(1u<<(a->entity.type-0xcd));}
    if(netricsa_history(&next)!=1)return -1;
    *out=next;return 1;
}
int ssa_native_game_netricsa_unread(const SsaNativeGame *g)
{
    SsaNetricsaJournal next;unsigned bits,count=0;
    if(ssa_native_game_netricsa_entries(&next,g)!=1)return -1;
    bits=(unsigned)(next.weapons&~next.read_weapons)|((unsigned)(next.enemies&~next.read_enemies)<<10);
    while(bits){count+=bits&1u;bits>>=1;}
    return (int)count;
}
int ssa_native_game_netricsa_latest(const SsaNativeGame *g)
{
    SsaNetricsaJournal j;uint32_t unread;unsigned i;
    if(ssa_native_game_netricsa_entries(&j,g)!=1)return -1;
    unread=(uint32_t)(j.weapons&~j.read_weapons)|((uint32_t)(j.enemies&~j.read_enemies)<<10);
    for(i=j.order_count;i>0;--i)if(unread&(UINT32_C(1)<<(j.order[i-1]-1)))return j.order[i-1];
    return 0;
}
static void netricsa_store(SsaNativeGame *g,const SsaNetricsaJournal *next)
{
    if(g->arena_mode){g->journal=*next;g->hud_netricsa_ticks=0;audio_netricsa_cancel(g);return;}
    unsigned weapons=next->weapons&~next->read_weapons;
    unsigned enemies=next->enemies&~next->read_enemies;
    if((weapons&~g->journal.weapons) || (enemies&~g->journal.enemies)){
        g->hud_netricsa_ticks=300;
        audio_netricsa_start(g);
    }
    if(!(weapons|enemies)){g->hud_netricsa_ticks=0;audio_netricsa_cancel(g);}
    g->journal=*next;
}
int ssa_native_game_netricsa_read(SsaNativeGame *g,unsigned weapons,unsigned enemies)
{
    SsaNetricsaJournal next;
    if(weapons>0x3ffu || enemies>0xfffu || ssa_native_game_netricsa_entries(&next,g)!=1)return -1;
    next.read_weapons|=(uint16_t)(weapons&next.weapons);next.read_enemies|=(uint16_t)(enemies&next.enemies);
    netricsa_store(g,&next);return 1;
}
int ssa_native_game_classic_hud_layers(const SsaNativeGame *g,uint8_t *canvas,uint8_t *background,size_t capacity)
{
    SsaHudSpriteState state;unsigned i,flashing=0;uint32_t high_score;int unread;
    if(!g || !g->loaded || !canvas || capacity<38400)return -1;
    if(g->hud_style!=SSA_HUD_CLASSIC || g->hud_suppressed){memset(canvas,0,38400);
        if(background)memset(background,0,38400);
        return 1;}
    unread=ssa_native_game_netricsa_unread(g);if(unread<0)return -1;
    state=g->hud;state.local_flags=g->players[g->local_player].motion.movement.flags;
    state.health=g->players[g->local_player].inventory.health;state.armor=g->players[g->local_player].inventory.stat_c4;
    state.score=g->score;high_score=g->high_score;
    /* Arena panels show this player's kills and the match leader's kills.
     * Campaign points/high scores are not competitive match statistics. */
    if(g->arena_mode){state.score=g->frags[g->local_player];high_score=0;
        for(i=0;i<g->player_count;++i)if(g->frags[i]>high_score)high_score=g->frags[i];}
    state.time=g->coop_visuals.enabled?(g->frame_game.counter>0x57e04?0x57e04:g->frame_game.counter):g->frame_game.elapsed;
    state.current_weapon=g->gameplay.weapon.requested;
    state.weapon_action=g->gameplay.weapon.current;
    memcpy(state.ammo,g->players[g->local_player].inventory.ammo,sizeof state.ammo);
    for(i=2;i<10;++i)if(g->hud_ammo_flash[i])flashing|=1u<<i;
    if(ssa_classic_hud_draw(&g->sprite_assets,&g->weapon_animations,&state,&g->inventory_rules,
        flashing,g->hud_health_flash,high_score,canvas,background,capacity)!=1)return -1;
    if(!g->arena_mode && !(state.local_flags&8) &&
       ssa_classic_hud_netricsa(&g->sprite_assets,&g->weapon_animations,(unsigned)unread,
           state.health>0 && !g->finished?g->hud_netricsa_ticks:0,
           state.boss_present && state.boss_health>0,canvas,background,capacity)!=1)return -1;
    if(!(state.local_flags&8) && state.health>0 && !g->finished && g->hud_use_available &&
       ssa_classic_hud_use(&g->sprite_assets,canvas,capacity)!=1)return -1;
    if(!(state.local_flags&8) && (g->coop_visuals.enabled?g->coop_visuals.notice_ticks:g->game.life_game.message_ticks) && g->hud_notice.length &&
       ssa_classic_hud_text(&g->hud_text,&g->sprite_assets,(const char *)g->hud_notice.text,
           g->hud_notice.id>=0x8c && g->hud_notice.id<=0xab?127:g->hud_notice.base_y,
           canvas,background,capacity)!=1)return -1;
    if(g->hud_weapon_ticks && !(state.local_flags&8) && state.health>0 && !g->finished)
        return ssa_classic_hud_weapon_wheel(&g->sprite_assets,&g->players[g->local_player].inventory,
            g->gameplay.weapon.requested,canvas,background,capacity);
    return 1;
}
int ssa_native_game_hud_layers(const SsaNativeGame *g,uint8_t *canvas,uint8_t *background,size_t capacity)
{
    unsigned target;
    if(ssa_native_game_classic_hud_layers(g,canvas,background,capacity)!=1)return -1;
    /* A separate green line above pickups (and the Classic weapon selector).
     * Target labels never change message timers or deterministic match state. */
    if(!g->arena_mode || g->hud_suppressed || g->finished ||
       g->players[g->local_player].inventory.health<=0 ||
       (g->players[g->local_player].motion.movement.flags&0x18) ||
       !g->hud_target_player)return 1;
    target=g->hud_target_player-1;
    if(target>=g->player_count || target==g->local_player ||
       g->players[target].inventory.health<=0)return 1;
    return ssa_classic_hud_text_green(&g->hud_text,&g->sprite_assets,g->player_names[target],
        g->hud_style==SSA_HUD_CLASSIC?91:36,canvas,background,capacity);
}
int ssa_native_game_hud_style(SsaNativeGame *g,unsigned style)
{
    unsigned previous;
    if(!g || !g->loaded || g->game.updating || g->error_line || style>SSA_HUD_CLASSIC)return -1;
    if(g->hud_style==style)return 1;
    previous=g->hud_style;g->hud_style=style;
    /* Pre-level menus have no sprite-controller/animation/cache frame yet.
     * In particular the alternate starting Colt still has previous_frameFFFF.
     * Save the choice now; the first normal frame builds its complete OAM. */
    if(!g->frame_game.counter){if(style==SSA_HUD_ORIGINAL)audio_netricsa_cancel(g);return 1;}
    if(ssa_native_game_build_oam(g,&g->oam,&g->sprites)!=1){g->hud_style=previous;return -1;}
    if(style==SSA_HUD_ORIGINAL)audio_netricsa_cancel(g);
    return 1;
}
int ssa_native_game_automap(SsaNativeGame *g,unsigned enabled)
{
    uint8_t counter;
    if(!g || !g->loaded || g->error_line || g->game.updating || enabled>1 ||
       (enabled && (g->finished || g->players[g->local_player].inventory.health<=0 || (g->frame_game.flags&1))))return -1;
    if(enabled){if(!(g->players[g->local_player].motion.movement.flags&8))g->automap_zoom=8192;
        g->players[g->local_player].motion.movement.flags|=8;}
    else g->players[g->local_player].motion.movement.flags&=(uint16_t)(UINT16_MAX ^ 8u);
    g->players[g->local_player].vertical.flags=g->players[g->local_player].motion.movement.flags;
    g->weapon.fire_inhibited=enabled;g->weapon.fire_pending_weapon=g->weapon.colt_pair_pending=0;
    /* Mode changes can present before the next simulation tick. Switch its
     * palette now, retaining the simulation-owned flash clock. */
    counter=g->palette_effect.counter;
    if(native_palette_step(g)<0)return -1;
    g->palette_effect.counter=counter;
    return 1;
}
int ssa_native_game_automap_zoom(SsaNativeGame *g,int steps)
{
    int64_t count=steps<0?-(int64_t)steps:steps;
    if(!g || !g->loaded || g->game.updating || g->error_line || !(g->players[g->local_player].motion.movement.flags&8) ||
       (g->frame_game.flags&1) || g->players[g->local_player].inventory.health<=0)return -1;
    if(count>256)count=256;
    while(count--){if(steps>0){g->automap_zoom+=g->automap_zoom>>4;if(g->automap_zoom>65536)g->automap_zoom=65536;}
        else{g->automap_zoom-=g->automap_zoom>>4;if(g->automap_zoom<4096)g->automap_zoom=4096;}}
    return 1;
}
static int update_use_prompt(SsaNativeGame *g)
{
    size_t i,j;g->hud_use_available=0;
    if(g->players[g->local_player].inventory.health<=0 || g->finished || (g->players[g->local_player].motion.movement.flags&8))return 1;
    if(ssa_player_interaction_query(&g->use_query,&g->players[g->local_player].entity,g->players[g->local_player].motion.facing,&g->math)<0)return -1;
    for(i=0;i<g->use_query.special_count;++i)for(j=0;j<g->level_runtime.switches.count;++j){
        const SsaSwitchEntry *s=&g->level_runtime.switches.entries[j];
        if(s->line==g->use_query.special_lines[i] && !(s->flags&1)){g->hud_use_available=1;return 1;}}
    return 1;
}
/* Environmental damage uses the ordinary armor/pain/death path, without
 * inheriting the last weapon's hit statistics, score or kill credit. Static
 * scenery and dormant encounters are deliberately outside this actor scan. */
static int lava_contact(const SsaNativeGame *g,const SsaEntity *e)
{
    const uint8_t *s;int floor;
    if(e->sector<0 || e->sector>=g->map.sector_count || (e->body.flags&0x20) ||
       (!(e->body.flags&0x10) && (e->body.flags&0x80)))return 0;
    s=g->map.data+g->map.sectors+(size_t)e->sector*20;
    if(g->custom.architecture){if(g->custom.surfaces[e->sector]!=2)return 0;}
    else if(g->level<6 || s[10]!=35)return 0;
    floor=(int)(s[0]|(unsigned)s[1]<<8);if(floor>=32768)floor-=65536;
    return e->body.z<=(int32_t)floor*65536;
}
static int lava_step(SsaNativeGame *g)
{
    SsaEntity source={0};unsigned i,credit;uint32_t *hits;int result=0;
    /* Arena rules/protocol remain unchanged. A paused or completed campaign
     * advances neither exposure nor damage. Every renderer shares this tick. */
    if(g->arena_mode || (g->frame_game.flags&1) || g->finished)return 0;
    g->lava_ticks+=g->frame_game.ticks;
    if(g->lava_ticks<30)return 0;
    g->lava_ticks%=30;
    credit=g->damage.credit_player;hits=g->damage.shot_hit_count;
    g->damage.credit_player=0;g->damage.shot_hit_count=NULL;
    for(i=0;i<g->player_count;++i){SsaPlayerSpawn *p=&g->players[i];
        if(p->inventory.health>0 && lava_contact(g,&p->entity) &&
           ssa_combat_runtime_damage(&g->combat,&p->entity,&source,NULL,10,&g->combat_ops)<0){result=-1;goto done;}}
    for(i=0;i<100;++i){SsaScriptActor *a=&g->spawn.actors[i];
        if(g->spawn.pool.occupied[i] && a->owned && a->entity.type>=0xcd && a->entity.type<=0xd8 &&
           a->activation.health>0 && lava_contact(g,&a->entity) &&
           ssa_combat_runtime_damage(&g->combat,&a->entity,&source,NULL,10,&g->combat_ops)<0){result=-1;goto done;}}
done:
    g->damage.credit_player=credit;g->damage.shot_hit_count=hits;return result;
}
#include "native_ledge_rescue.inc"
int ssa_native_game_tick(SsaNativeGame *g)
{
    SsaGameRuntimeInput in={0};const SsaEntity *peers[SSA_MAX_PLAYERS];unsigned old_weapon,old_variant,old_request,old_requested_variant,i;
    SsaNetricsaJournal journal;
    uint32_t shot_before;int16_t old_health;
    if(!g || !g->loaded || g->error_line || g->coop_entry)return -1;
    SsaLedgeBefore ledge;ssa_native_ledge_capture(g,&ledge);
    /* Commit the entry baseline before this frame can collect a new weapon.
     * Pre-level snapshots apply the same rule without mutating the game. */
    if(!g->frame_game.counter)netricsa_weapons(&g->journal,g);
    memcpy(g->hud_ammo_before,g->players[g->local_player].inventory.ammo,sizeof g->hud_ammo_before);
    shot_before=g->weapon.shot_serial;
    if(!(g->frame_game.flags&1))g->hud_health_flash=g->hud_health_flash>g->frame_game.ticks?
        (uint8_t)(g->hud_health_flash-g->frame_game.ticks):0;
    if(!(g->frame_game.flags&1))g->hud_netricsa_ticks=g->hud_netricsa_ticks>g->frame_game.ticks?
        (uint16_t)(g->hud_netricsa_ticks-g->frame_game.ticks):0;
    hud_health_update(g);
    if(!(g->frame_game.flags&1))g->hud_weapon_ticks=g->hud_weapon_ticks>g->frame_game.ticks?
        (uint16_t)(g->hud_weapon_ticks-g->frame_game.ticks):0;
    if(!(g->frame_game.flags&1))for(i=2;i<10;++i)
        g->hud_ammo_flash[i]=g->hud_ammo_flash[i]>g->frame_game.ticks?
            (uint8_t)(g->hud_ammo_flash[i]-g->frame_game.ticks):0;
    if(g->players[g->local_player].inventory.health<=0 && (g->players[g->local_player].motion.movement.flags&8)){
        g->players[g->local_player].motion.movement.flags&=(uint16_t)(UINT16_MAX ^ 8u);
        g->players[g->local_player].vertical.flags=g->players[g->local_player].motion.movement.flags;g->weapon.fire_inhibited=0;
    }
    if(!g->arena_mode && (g->gba_view || !g->vertical_aim)){g->player.pitch=0;g->player.free_aim=0;g->input.pending_pitch=0;}
    old_weapon=g->gameplay.weapon.current;old_variant=g->alternates.variant;old_health=g->players[g->local_player].inventory.health;
    old_request=g->gameplay.weapon.requested;old_requested_variant=g->alternates.requested_variant;
    for(i=0;i<g->player_count;++i)peers[i]=&g->players[i].entity;
    for(i=0;i<g->player_count;++i){
        in.entities.players[i].motion=(SsaMotionFrame){peers,(uint8_t)g->player_count,1,0,0};
        /* Each agreed arena command is authoritative here. Original linked
         * play moved only GAME+68 and received the other players' positions. */
        if(g->arena_mode)in.entities.players[i].motion.local_player=(uint8_t)i;
        in.entities.players[i].motion.slot=(uint8_t)i;
        in.entities.players[i].controls_enabled=1;in.entities.players[i].footsteps_muted=0;
        in.entities.players[i].camera_counter=(uint16_t)g->frame_game.counter;
    }
    in.entities.enemies.ticks=1;in.entities.enemies.speed_factor=65536;
    in.entities.enemies.level_counter=(uint16_t)g->frame_game.counter;
    in.entities.enemies.floor_policy=g->arena_mode?0:(g->custom.architecture?2:1);
    if(ssa_game_runtime_step(&g->game,&in,&g->game_ops)<0){g->error_line=__LINE__;return -1;}
    if(!(g->frame_game.flags&1) && !g->finished){
        g->decoration_ticks+=g->frame_game.ticks;
        ssa_native_game_balance_tick(g,g->frame_game.ticks);
    }
    for(i=0;i<g->player_count;++i)if(g->arena_respawn_effect[i].pending){
        if(ssa_projectile_runtime_particle(&g->projectiles,g->arena_respawn_effect[i].id,g->arena_respawn_effect[i].x,
            g->arena_respawn_effect[i].y,g->arena_respawn_effect[i].z,&g->combat_ops)<0){g->error_line=__LINE__;return -1;}
        g->arena_respawn_effect[i].pending=0;
    }
    if(g->arena_mode)for(i=0;i<g->player_count;++i)if(g->players[i].inventory.weapons&2)g->players[i].inventory.ammo[1]=999;
    if(lava_step(g)<0){g->error_line=__LINE__;return -1;}
    SsaScriptSpawnOps rescue_effects={rescue_particle,NULL,g};
    if(ssa_native_ledge_step(g,&ledge,&g->mover_ops,&rescue_effects)<0){g->error_line=__LINE__;return -1;}
    if(update_use_prompt(g)<0){g->error_line=__LINE__;return -1;}
    if(ssa_native_game_netricsa_entries(&journal,g)!=1){g->error_line=__LINE__;return -1;}
    netricsa_store(g,&journal);
    if(g->players[g->local_player].inventory.health<=0 || g->finished)g->hud_netricsa_ticks=0;
    if(!g->hud_netricsa_ticks || g->hud_style!=SSA_HUD_CLASSIC)audio_netricsa_cancel(g);
    /* Legacy sinks round .1075s of sound plus a half-duration gap to10
     * frames. Windows measures the sound and gap in output samples. */
    if(!(g->frame_game.flags&1) && g->hud_netricsa_repeat==1 && g->hud_netricsa_ticks<=290){
        g->hud_netricsa_repeat=0;(void)sound(g,0x0b);
    }
    hud_health_update(g);
    for(i=2;i<10;++i)if(g->players[g->local_player].inventory.ammo[i]<g->hud_ammo_before[i])g->hud_ammo_flash[i]=40;
    if(g->players[g->local_player].motion.movement.flags&8)g->automap_scanline=(uint8_t)(g->automap_scanline+g->frame_game.ticks);
    if(ssa_weapon_selection_changed(old_weapon,old_variant,g->gameplay.weapon.current,g->alternates.variant,
       old_health,g->players[g->local_player].inventory.health)){
        g->previous_weapon=old_weapon;g->alternates.previous_variant=g->alternates.dual_colts?old_variant:0;
        if(!g->hud_weapon_dismissed)g->hud_weapon_ticks=180;
    }
    if(old_request!=g->gameplay.weapon.requested || old_requested_variant!=g->alternates.requested_variant){
        g->hud_weapon_ticks=180;g->hud_weapon_dismissed=0;
    }
    /* Arena input bypasses the campaign sampler. Only this observer's agreed
     * input and committed attacks dismiss their selector; another player's
     * shots must not affect it. The serial also catches released buffered fire. */
    {const SsaPcInputSample *sample=g->arena_mode?&g->arena_input[g->local_player]:&g->input_runtime.sample;
        if((sample->enabled && ((sample->held|sample->pressed)&1)) || shot_before!=g->weapon.shot_serial ||
           g->players[g->local_player].inventory.health<=0 || g->finished){g->hud_weapon_ticks=0;g->hud_weapon_dismissed=1;}}
    if(g->players[g->local_player].inventory.health<=0){g->previous_weapon=0;g->alternates.previous_variant=0;}
    if(native_palette_step(g)<0){g->error_line=__LINE__;return -1;}
    if(g->arena_mode && ssa_combat_runtime_hurt_step(&g->combat,g->palette_effect.counter)<0){g->error_line=__LINE__;return -1;}
    audio_listener(g);
    audio_world_sync(g);
    if(g->notice_ticks)--g->notice_ticks;
    return 1;
}
int ssa_native_game_step(SsaNativeGame *g)
{return ssa_native_game_tick(g)<0?-1:ssa_native_game_draw(g);}
static int selection_available(SsaNativeGame *g,unsigned player,unsigned weapon,unsigned variant)
{
    SsaAlternateWeapons *alt=ssa_native_player_alternates(g,player);
    if(weapon<1 || weapon>10 || variant>1)return 0;
    if(!(g->players[player].inventory.weapons&(1u<<(weapon-1))) || !g->players[player].inventory.ammo[weapon-1])return 0;
    return !variant || (alt->enabled && alt->dual_colts && weapon==2);
}
int ssa_native_game_weapon_selection(const SsaNativeGame *g,SsaWeaponSelection *s)
{
    if(!g || !s || !g->loaded || g->local_player>=g->player_count || g->game.updating)return -1;
    memset(s,0,sizeof *s);
    for(unsigned i=0;i<10;++i)if((g->players[g->local_player].inventory.weapons&(1u<<i)) &&
        g->players[g->local_player].inventory.ammo[i])s->available|=1u<<i;
    s->dual=g->alternates.enabled && g->alternates.dual_colts;
    s->weapon=g->gameplay.weapon.requested;s->variant=g->alternates.requested_variant;
    s->previous=g->previous_weapon;s->previous_variant=g->alternates.previous_variant;
    if(g->arena_mode && !g->coop_entry)
        (void)ssa_weapon_selection_set(s,g->arena_requested_weapon,g->arena_requested_variant);
    return 1;
}
int ssa_native_game_select_weapon(SsaNativeGame *g,unsigned weapon)
{
    SsaWeaponSelection s;
    if(!g || g->coop_entry || weapon<1 || weapon>10 || ssa_native_game_weapon_selection(g,&s)!=1)return -1;
    return ssa_weapon_selection_direct(&s,weapon)?select_variant(g,s.weapon,s.variant):0;
}
static int select_variant_player(SsaNativeGame *g,unsigned player,unsigned weapon,unsigned variant)
{
    SsaAlternateWeapons *alt=ssa_native_player_alternates(g,player);SsaPlayerGameplay *gp=ssa_native_player_gameplay(g,player);
    SsaWeaponRuntime *wr=ssa_native_player_weapon(g,player);
    if(!selection_available(g,player,weapon,variant))return 0;
    if(player==g->local_player && (gp->weapon.requested!=weapon || alt->requested_variant!=variant)){
        g->hud_weapon_ticks=180;g->hud_weapon_dismissed=0;
    }
    gp->weapon.requested=(uint16_t)weapon;
    alt->requested_variant=variant;
    if(alt->enabled && weapon==2 && gp->weapon.current==2){
        gp->weapon.flags&=~0x2100u;
        g->players[player].motion.movement.weapon_flags=gp->weapon.flags;return 1;
    }
    ssa_weapon_switch_request(wr,weapon);
    g->players[player].motion.movement.weapon_flags=gp->weapon.flags;return 1;
}
static int select_variant(SsaNativeGame *g,unsigned weapon,unsigned variant)
{
    if(g->arena_mode){
        if(!selection_available(g,g->local_player,weapon,variant))return 0;
        g->arena_requested_weapon=weapon;g->arena_requested_variant=variant;return 1;
    }
    return select_variant_player(g,g->local_player,weapon,variant);
}
int ssa_native_game_arena_rules(SsaNativeGame *g,unsigned rules)
{
    unsigned i,enhanced=(rules&SSA_ARENA_ENHANCED_WEAPONS)!=0;
    if(!g || !g->loaded || !g->arena_mode || g->game.updating || g->frame_game.counter ||
       (rules&~SSA_ARENA_RULES_ALL))return -1;
    g->arena_rules=rules;g->vertical_aim=(rules&SSA_ARENA_VERTICAL_AIM)!=0;
    for(i=0;i<g->player_count;++i){SsaAlternateWeapons *alt=ssa_native_player_alternates(g,i);
        memset(alt,0,sizeof *alt);alt->enabled=enhanced;alt->left_y=0xdc00;
        ssa_native_player_weapon(g,i)->alternate_shotgun=enhanced;
    }
    g->actor_scene.screen_mirrors=enhanced;g->pickup.repeat_weapon=enhanced?2:0;
    g->pickup.collect_owned_weapons=1;return 1;
}

int ssa_native_game_cycle_weapon(SsaNativeGame *g,int steps)
{
    SsaWeaponSelection s;
    if(!g || g->coop_entry || ssa_native_game_weapon_selection(g,&s)!=1 || s.weapon<1 || s.weapon>10)return -1;
    return ssa_weapon_selection_cycle(&s,steps)?select_variant(g,s.weapon,s.variant):0;
}
int ssa_native_game_previous_weapon(SsaNativeGame *g)
{
    SsaWeaponSelection s;
    if(!g || g->coop_entry || ssa_native_game_weapon_selection(g,&s)!=1)return -1;
    return ssa_weapon_selection_previous(&s)?select_variant(g,s.weapon,s.variant):0;
}
int ssa_native_game_init(SsaNativeGame *g,const uint8_t *rom,size_t size,unsigned level)
{return ssa_native_game_init_loadout(g,rom,size,level,0);}
static int init_players(SsaNativeGame *g,const uint8_t *rom,size_t size,unsigned level,unsigned setting,unsigned count,unsigned local,unsigned limit,SsaRoomPreview *preview,const SsaSpawnMarker *coop_starts)
{
    SsaEntity *reserved[100]={0};SsaActorAnimation *states[100]={0};SsaPlayerRuntime *players[SSA_MAX_PLAYERS];
    SsaPlayerGameplay *gameplays[SSA_MAX_PLAYERS];SsaWeaponRuntime *weapons[SSA_MAX_PLAYERS];SsaWeaponObject *object;unsigned i,n;
    if(!g || g->rom || !rom || size!=0x800000 || level>15 || setting>36 || (setting && (setting-1)%12!=level))return -1;
    g->player_count=count;g->local_player=local;g->arena_mode=limit!=0;g->arena_rules=SSA_ARENA_RULES_DEFAULT;
    g->coop_entry=coop_starts!=NULL;g->coop_rules=SSA_ARENA_THIRDPERSON|SSA_ARENA_JUMP;if(g->coop_entry)g->hud_suppressed=1;
    g->coop_original=g->coop_entry && !preview;
    g->rom=rom;g->rom_size=size;g->level=level;g->music_mode=2;
    g->fov_offset=SSA_FOV_DEFAULT_OFFSET;
#define INIT(x) do{if(!(x)){g->error_line=__LINE__;return -1;}}while(0)
    INIT(ssa_math_tables_load(&g->math,rom,size));
    if(preview){
        g->room_preview=1;g->custom=preview->gameplay;g->map=preview->map;memset(&preview->map,0,sizeof(preview->map));
        g->textures=preview->textures;memset(&preview->textures,0,sizeof(preview->textures));
        memcpy(g->preview_palette,preview->palette,sizeof(g->preview_palette));
        INIT(ssa_level_runtime_init_static(&g->level_runtime,&g->map,rom,size)==0);
        INIT(custom_switches_init(g));
        if(g->custom.mover_count)custom_movers_init(g);
    }else{
        INIT(ssa_map_assets_load(&g->map,rom,size,level));
        INIT(ssa_level_runtime_init(&g->level_runtime,&g->map,rom,size,level)==0);
        INIT(ssa_texture_assets_load(&g->textures,rom,size)==1);
    }
    INIT(ssa_sprite_assets_load(&g->sprite_assets,rom,size)==1);
    INIT(ssa_sky_assets_load(&g->sky,rom,size)==1);INIT(ssa_visibility_tables_load(&g->visibility_tables,rom,size)==1);
    INIT(ssa_wall_render_tables_load(&g->wall_tables,rom,size)==1);INIT(ssa_spawn_definitions_load(&g->definitions,rom,size));
    INIT(ssa_actor_animations_load(&g->actor_animations,rom,size)==1);INIT(ssa_actor_assets_load(&g->actor_assets,rom,size)==1);
    INIT(ssa_inventory_rules_load(&g->inventory_rules,rom,size)==0);INIT(ssa_weapon_rules_load(&g->weapon_rules,rom,size)==1);
    INIT(ssa_weapon_animations_load(&g->weapon_animations,rom,size)==1);INIT(ssa_weapon_loadouts_load(&g->loadouts,rom,size)==1);
    INIT(ssa_pickup_respawn_data_load(&g->pickup_data,rom,size)==1);INIT(ssa_particle_rules_load(&g->particle_rules,rom,size)==1);
    INIT(ssa_world_init(&g->world,&g->map,100+(g->map.sector_tree?SSA_ACTOR_STATIC_LIMIT:0)));INIT(ssa_slide_init(&g->slide,&g->map));
    INIT(ssa_map_collision_init(&g->automap_query,&g->map));g->automap_zoom=8192;
    INIT(ssa_map_collision_init(&g->use_query,&g->map));
    INIT(ssa_weapon_aim_init(&g->camera_trace,&g->world,&g->math)==1);
    INIT(ssa_spawn_plan_load(&g->plan,&g->map,&g->definitions,level,g->coop_original?1:g->arena_mode && count==1?2:count,100-count));
    if(g->coop_original)INIT(!g->plan.dropped_count);
    if(preview && preview->object_count){
        INIT(!g->plan.object_count);free(g->plan.objects);
        g->plan.objects=NULL;
        if(g->map.sector_tree){
            g->static_prop_count=preview->object_count;
            memcpy(g->static_props,preview->objects,preview->object_count*sizeof(*g->static_props));
        }else{
            g->plan.objects=calloc(preview->object_count,sizeof(*g->plan.objects));INIT(g->plan.objects);
            g->plan.object_count=preview->object_count;
            memcpy(g->plan.objects,preview->objects,preview->object_count*sizeof(*g->plan.objects));
        }
        for(i=0;i<(preview->decoration_count?preview->decoration_count:preview->object_count);++i){SsaActorResource *r=&g->actor_assets.resources[SSA_ACTOR_STATIC_FIRST+i];
            if(preview->decoration_count){*r=preview->decorations[i];memset(&preview->decorations[i],0,sizeof(preview->decorations[i]));continue;}
            r->images=calloc(1,sizeof(*r->images));INIT(r->images);
            r->count=r->directions=r->frames=1;r->mip_flags=2;
            r->images[0]=preview->images[i];preview->images[i].pixels=NULL;
        }
    }
    if(preview && g->custom.enabled)INIT(custom_plan(g));
    INIT(ssa_spawn_plan_insert(&g->plan,&g->world));
    if(g->coop_entry || (preview && g->arena_mode)){
        unsigned start_count=g->coop_entry?count:preview->arena_start_count;
        SsaSpawnMarker *starts=malloc(start_count*sizeof(*starts));INIT(starts);
        memcpy(starts,g->coop_entry?coop_starts:preview->arena_starts,start_count*sizeof(*starts));
        free(g->plan.player_starts);g->plan.player_starts=starts;g->plan.player_count=start_count;
        if(!g->coop_entry && preview->arena_pad_count){SsaSpawnMarker *pads=malloc(preview->arena_pad_count*sizeof(*pads));INIT(pads);
            memcpy(pads,preview->arena_pads,preview->arena_pad_count*sizeof(*pads));
            free(g->plan.teleport_starts);g->plan.teleport_starts=pads;g->plan.teleport_count=preview->arena_pad_count;}
        INIT(g->coop_entry?ssa_players_spawn_coop_entry(g->players,&g->world,&g->plan,count,local):ssa_players_spawn_arena_exact(g->players,&g->world,&g->plan,count,local));
    }else if(preview){
        g->plan.player_starts[0]=preview->start;g->plan.player_count=1;
        INIT(ssa_player_spawn_marker(g->players,&g->world,&g->plan,&preview->start,preview->heading));
    }else INIT((g->arena_mode?ssa_players_spawn_arena(g->players,&g->world,&g->plan,count,local):ssa_players_spawn(g->players,&g->world,&g->plan,count,local)));
    /* Bit80 also controls the original respawn timer. Keep it canonical;
     * prepare_view hides only the observing player's render snapshot. */
    if(g->arena_mode)for(i=0;i<count;++i)g->players[i].entity.body.flags&=UINT16_C(0xff7f);
    for(i=0;i<count;++i){SsaSlide *slide=i==local?&g->slide:&g->remote_slides[i];
        players[i]=ssa_native_player_runtime(g,i);gameplays[i]=ssa_native_player_gameplay(g,i);weapons[i]=ssa_native_player_weapon(g,i);
        INIT(g->players[i].active);if(i!=local)INIT(ssa_slide_init(slide,&g->map));
        INIT(ssa_player_runtime_init(players[i],&g->players[i],&g->world,slide,&g->math)==0);
        players[i]->remote_footsteps=(uint8_t)g->arena_mode;
        players[i]->arena_mode=(uint8_t)g->arena_mode;
        INIT(ssa_player_gameplay_init(gameplays[i],players[i],&g->plan)==0);
        gameplays[i]->life_game.arena_mode=(uint8_t)g->arena_mode;gameplays[i]->immediate_use=1;gameplays[i]->life_game.continue_flag=3;gameplays[i]->life_game.input_state=1;
    }
    INIT(ssa_script_spawn_init(&g->spawn,&g->level_runtime,&g->world)==0);
    INIT(ssa_script_spawn_adopt_plan(&g->spawn,&g->plan)==0);
    for(i=0;i<g->static_prop_count;++i)INIT(ssa_world_insert(&g->world,&g->static_props[i].entity));
    g->spawn.scenery_count=g->static_prop_count;
    g->spawn.before_release=corpse_capture;g->spawn.release_context=g;
    if(g->custom.enabled && !g->arena_mode)custom_hide(g);
    n=(unsigned)g->plan.object_count;
    for(i=0;i<n;++i)reserved[i]=&g->spawn.actors[i].entity;
    for(i=0;i<count;++i){reserved[n+i]=&g->players[i].entity;states[n+i]=ssa_native_player_animation(g,i);}
    g->damage.local_player=(uint8_t)local;g->damage.kill_limit=(uint8_t)limit;
    g->damage.arena_mode=g->arena_mode;g->damage.player_count=(uint8_t)count;g->damage.difficulty=(uint8_t)(setting?(setting-1)/12:1);
    if(setting)g->gameplay.life_game.continue_flag=(uint8_t)(g->damage.difficulty==0?5:g->damage.difficulty==1?3:2);
    INIT(ssa_combat_runtime_init(&g->combat,&g->spawn,reserved,n+count,players,count,&g->damage,&g->score)==0);
    g->combat.arena_authority=g->arena_mode;g->combat.boss_projectile_immunity=1;
    g->combat.coop_campaign=g->coop_entry;
    g->combat.coop_original=g->coop_original;
    g->combat.prion_balance=1;
    g->touch_ops=(SsaPickupRuntimeOps){pickup_event,g};
    INIT(ssa_pickup_runtime_init(&g->pickup,&g->combat,&g->inventory_rules,&g->touch_ops)==0);
    if(g->coop_entry)g->world.execute_special=ssa_pickup_runtime_execute_coop;
    /* Always allow unowned ammo and duplicate guns for ammo, independent of
     * enhanced weapons. That option changes only the second Colt policy. */
    g->pickup.pc_pickups=1;
    g->pickup.collect_owned_weapons=1;
    INIT(ssa_enemy_queries_init(&g->queries,&g->spawn,&g->math,reserved,n+count)==0);
    INIT(ssa_projectile_runtime_init(&g->projectiles,&g->combat,&g->math)==0);
    INIT(ssa_projectile_runtime_bind_sprites(&g->projectiles,&g->actor_assets)==0);
    INIT(ssa_projectile_runtime_bind_particles(&g->projectiles,&g->particle_rules,particle_sound,g)==0);
    /* Reserve original weapon slot before1240C initializes its payload. */
    for(i=0;i<84;++i)g->sprites.objects[i]=i<count?&weapons[i]->object:&g->sprite_objects[i];
    INIT(ssa_sprite_pool_init(&g->sprite_pool,&g->sprites)==1);
    for(i=0;i<count;++i){INIT(ssa_sprite_pool_allocate(&g->sprite_pool,&object)==1);INIT(object==&weapons[i]->object);}
    INIT(ssa_weapon_runtimes_start(weapons,gameplays,&g->combat,&g->inventory_rules,&g->weapon_rules,
        &g->weapon_animations,&g->loadouts,setting,0)==0);
    if(g->custom.loadout)INIT(custom_loadout(g));
    /*1240C initializes payloads, including allocator bookkeeping bytes. */
    for(i=0;i<count;++i){weapons[i]->object.slot=(uint16_t)i;weapons[i]->object.active_index=(uint16_t)i;}
    /* Select the strongest starting weapon in PC order without changing the
     * ROM loadout contents or the recovered initialization routine. */
    for(i=0;i<count;++i){
    gameplays[i]->weapon.requested=1;
    INIT(ssa_weapon_cycle_pc(&g->players[i].inventory,&gameplays[i]->weapon,-1)>0);
    if(g->custom.loadout)gameplays[i]->weapon.requested=g->custom.selected;
    gameplays[i]->weapon.current=gameplays[i]->weapon.requested;
    INIT(ssa_weapon_runtime_respawn(weapons[i],(uint16_t)(gameplays[i]->weapon.current-1),3)==0);
    weapons[i]->credited_kills=&g->frags[i];
    INIT(ssa_weapon_runtime_bind_projectiles(weapons[i],&g->projectiles)==0);
    weapons[i]->unlimited_ranged=1;g->projectiles.unlimited_player_range=1;
    g->projectiles.ballistic_player_rockets=1;
    g->projectiles.ballistic_player_prion=1;
    g->projectiles.ballistic_player_cannon=1;
    g->projectiles.rolling_cannonballs=1;
    g->projectiles.ceiling_impacts=1;
    weapons[i]->time_strike_requires_target=1;
    g->projectiles.time_strike_gba_clock=1;
    g->projectiles.time_strike_impact_sound=0x1e;
    /* Tommy/minigun: seven original GBA refreshes per shot. Chainsaw uses
     * its original measured mean (85 intervals/584 refreshes), with PC reach. */
    weapons[i]->automatic_period=7;weapons[i]->automatic_gba_clock=1;
    weapons[i]->double_minigun=0;weapons[i]->clocked_chainsaw=SSA_CHAINSAW_GBA_CADENCE;
    weapons[i]->chainsaw_range=192;weapons[i]->double_chainsaw=1;
    weapons[i]->buffer_fire=1;
    weapons[i]->finish_fire_before_switch=1;
    weapons[i]->pc_weapon_order=1;
    }
    if(!g->coop_entry)INIT(ssa_hud_sprites_create(&g->sprite_pool,g->arena_mode?2:1,0,level)==(g->arena_mode?63:74));
    /* PC scoreboard keeps every participant legible. The serial version marks
     * remote scores as semi-transparent OBJ, unsupported by this compositor. */
    if(g->arena_mode)for(i=0;i<g->sprites.active_count;++i){SsaWeaponObject *o=g->sprites.objects[g->sprites.active[i]];
        o->flags&=~UINT32_C(0x04000000);
        if(o->type==17 || (o->type==4 && o->animation>=0xdb && o->animation<=0xde))o->flags&=~UINT32_C(1);
    }
    INIT(ssa_hud_glyphs_load(&g->hud,rom,size)==1);INIT(ssa_hud_notice_init(&g->hud_notice,rom,size,0)==1);
    INIT(ssa_classic_hud_text_load(&g->hud_text,rom,size)==1);
    INIT(ssa_sprite_cache_init(&g->cache)==1);
    INIT(ssa_palette_effect_init(&g->palette_effect,rom,size,level)==1);
    if(preview)INIT(ssa_palette_effect_custom_init(&g->preview_effect,&g->palette_effect,rom,size,g->preview_palette)==1);
    for(i=0;i<256;++i)g->custom_actor_palette[i]=(uint8_t)i;
    if(g->map.sector_tree){unsigned j,k,a;
        /* New cell scenes may reuse duplicate world colors for imported art.
         * Original actors retain their reference RGB555 colors via index remap. */
        for(i=1;i<256;++i){unsigned color=g->preview_effect.reference[i],best=UINT_MAX,index=i;
            if(g->preview_palette[i]==color)continue;
            for(j=1;j<256;++j){unsigned c=g->preview_palette[j];int r=(int)(color&31)-(int)(c&31),b=(int)(color>>10)-(int)(c>>10),v=(int)((color>>5)&31)-(int)((c>>5)&31);
                unsigned distance=(unsigned)(r*r+b*b+v*v);if(distance<best){best=distance;index=j;}}
            g->custom_actor_palette[i]=(uint8_t)index;}
        for(a=0;a<SSA_ACTOR_ORIGINAL_RESOURCES;++a)for(j=0;j<g->actor_assets.resources[a].count;++j){SsaActorImage *im=&g->actor_assets.resources[a].images[j];
            for(k=0;k<(unsigned)im->width*im->height;++k)im->pixels[k]=g->custom_actor_palette[im->pixels[k]];}
        if(!g->custom.sky)for(a=0;a<2;++a){
            for(k=0;k<sizeof g->sky.pixels[a];++k)g->sky.pixels[a][k]=g->custom_actor_palette[g->sky.pixels[a][k]];
            for(k=0;k<sizeof g->sky.upper[a];++k)g->sky.upper[a][k]=g->custom_actor_palette[g->sky.upper[a][k]];
        }
    }
    /* Unauthored custom skies use the same extended original banks as campaign
     * maps. Only an authored 640x120 panorama replaces that sky layout. */
    if(g->custom.sky)g->sky.upper_enabled[0]=g->sky.upper_enabled[1]=0;
    if(g->custom.sky){unsigned x,y,k;for(k=0;k<2;++k)for(y=0;y<120;++y)for(x=0;x<768;++x)
        g->sky.pixels[k][y*768+x]=g->custom.sky_pixels[y*640+x%640];}
    if(g->arena_mode){unsigned c;for(c=0;c<SSA_MAX_PLAYERS;++c){g->player_colors[c]=(uint8_t)c;
            snprintf(g->player_names[c],sizeof g->player_names[c],"Player %u",c+1);}
        INIT(ssa_actor_assets_player_colors(&g->actor_assets,g->palette_effect.colors)==1);
        INIT(arena_chainsaw_badge(g)==1);}
    INIT(ssa_godray_palette(&g->godrays.palette,g->palette_effect.colors)==1);
    /* Rome color35 is lava; color255 is a black death pit, not an emitter.
     * Custom material tags override palette inference completely. */
    g->godrays.materials.lava_color=!preview && level>5?35:0;
    if(g->custom.architecture){g->godrays.materials.surfaces=g->custom.surfaces;
        g->godrays.materials.count=g->map.sector_count;}
    INIT(ssa_surface_decals_init(&g->surface_decals,g->palette_effect.colors,level)==1);
    if(g->custom.architecture){g->surface_decals.level=UINT_MAX;memset(g->surface_decals.water_floor,0,256);
        memset(g->surface_decals.lava_floor,0,256);g->surface_decals.material_map=&g->map;g->surface_decals.materials=g->custom.surfaces;
        for(i=0;i<g->map.sector_count;++i){unsigned color=g->map.data[g->map.sectors+20*i+10];
            if(g->custom.surfaces[i]==1)g->surface_decals.water_floor[color]=1;
            if(g->custom.surfaces[i]==2)g->surface_decals.lava_floor[color]=1;}
        for(i=0;i<g->map.sector_count;++i){unsigned color=g->map.data[g->map.sectors+20*i+10];
            if(g->custom.surfaces[i]!=2 && g->surface_decals.lava_floor[color])g->surface_decals.lava_floor[color]=2;}}
    ssa_sprite_shadow_palette(g->shadow_colors,g->palette_effect.colors);
    INIT(ssa_sprite_oam_init(&g->oam,rom,size)==1);INIT(ssa_display_registers_default(&g->registers)==1);
    g->oam.local_index=(uint8_t)local;
    for(i=0;i<count;++i)INIT(ssa_actor_animation_set(ssa_native_player_animation(g,i),g->players[i].animation,g->players[i].animation_ticks)==1);
    INIT(ssa_actor_animation_runtime_init(&g->actor_runtime,&g->spawn,&g->actor_animations,reserved,states,n+count)==0);
    g->actor_runtime.fast_converted=1;
    INIT(ssa_pickup_respawn_runtime_init(&g->pickup_respawn,&g->combat,&g->plan,&g->pickup_data)==0);
    if(preview && g->arena_mode)g->pickup_respawn.arena_schedule=preview->arena_pickup_schedule;
    INIT(ssa_entity_runtime_init(&g->entities,&g->combat,&g->projectiles,&g->queries,gameplays,0)==0);
    g->entities.fast_converted=1;
    g->entities.nearest_converted=1;
    INIT(ssa_enemy_control_runtime_init(&g->enemies,&g->combat,&g->projectiles,&g->queries,&g->math,
        &g->entities.dispatch.walk_count,rom,size)==0);
    if(g->custom.boss_actor){g->enemies.boss_script=custom_boss_summon;g->enemies.boss_context=g;custom_boss_refresh(g);}
    g->enemies.crowd_slide=1;
    INIT(ssa_enemy_navigation_speeds(g->enemy_speeds,rom,size)==1);
    g->entities.enemy_speeds=g->enemy_speeds;
    g->combat_ops=(SsaCombatRuntimeOps){combat_event,g};g->player_ops=(SsaLevelPlayerOps){player_event,player_animation,player_sound,g};
    g->cd_ops=(SsaCombatCdOps){&g->combat_ops,cd_event,g};g->enemy_ops=(SsaEnemyControlRuntimeOps){&g->combat_ops,enemy_event,g};
    g->projectile_ops=(SsaProjectileRuntimeOps){&g->combat_ops,projectile_particle,g};
    for(i=0;i<count;++i)g->entity_ops.players[i]=&g->player_ops;
    g->entity_ops.enemies=&g->cd_ops;g->entity_ops.projectiles=&g->projectile_ops;
    g->entity_ops.before=entity_before;g->entity_ops.context=g;g->entity_ops.after=NULL;
    INIT(ssa_entity_runtime_bind_generic(&g->entities,&g->enemies,&g->enemy_ops)==0);
    g->script_ops=(SsaScriptSpawnOps){script_particle,script_event,g};g->mover_ops=(SsaSectorMoverOps){mover_sound,g};
    g->pickup_ops=(SsaPickupRespawnRuntimeOps){pickup_particle,g};g->weapon_ops=(SsaWeaponRuntimeOps){&g->combat_ops,weapon_event,weapon_impact,g};
    g->sprite_ops=(SsaSpriteDispatchOps){sprite_handler,NULL,g};
    g->frame_game.ticks=1;g->frame.game=&g->frame_game;g->frame.local_index=(uint8_t)local;
    INIT(ssa_game_runtime_init(&g->game,&g->frame,&g->entities,&g->actor_runtime,&g->pickup_respawn,
        &g->sprites,&g->weapon_animations,weapons,&g->weapon_game)==0);
    g->game.enemy_crowd_slide=1;
    g->game_ops.entities=&g->entity_ops;g->game_ops.scripts=&g->script_ops;g->game_ops.movers=&g->mover_ops;
    g->game_ops.pickups=&g->pickup_ops;for(i=0;i<count;++i)g->game_ops.weapons[i]=&g->weapon_ops;g->game_ops.sprites=&g->sprite_ops;
    g->game_ops.external=external;g->game_ops.before=stage_before;g->game_ops.context=g;
    INIT(ssa_pc_input_init(&g->input,64)==1);INIT(ssa_pc_input_runtime_init(&g->input_runtime,&g->input,&g->game,local)==0);
    INIT(ssa_map_texture_bindings_init(&g->bindings,&g->map,&g->textures,(unsigned)ssa_texture_assets_family(level))==1);
    INIT(ssa_water_scene_init(&g->water_scene,&g->bindings,&g->math,&g->sky,g->palette_effect.colors)==1);
    g->surface_decals.edge_scene=&g->water_scene;
    INIT(ssa_world_scene_init(&g->world_scene,&g->bindings,&g->math,&g->visibility_tables,&g->wall_tables,&g->sky,level)==1);
    INIT(ssa_actor_scene_init(&g->actor_scene,&g->world_scene,&g->world,&g->actor_assets,&g->math)==1);
    g->render_view.math=&g->math;g->render_view.players[0].flags=4;g->render_view.ticks=1;
    g->loaded=1;
#undef INIT
    return 1;
}
int ssa_native_game_init_loadout(SsaNativeGame *g,const uint8_t *rom,size_t size,unsigned level,unsigned setting)
{return init_players(g,rom,size,level,setting,1,0,0,NULL,NULL);}
int ssa_native_game_init_arena(SsaNativeGame *g,const uint8_t *rom,size_t size,unsigned level,unsigned count,unsigned local,unsigned limit)
{if(level<12 || level>15 || count<1 || count>SSA_MAX_PLAYERS || local>=count || !limit || limit>100)return -1;
 return init_players(g,rom,size,level,0,count,local,limit,NULL,NULL);}
int ssa_native_game_init_room(SsaNativeGame *g,const uint8_t *rom,size_t size,const void *zip,size_t length)
{SsaRoomPreview *preview;int result;
 if(!g || g->rom)return -1;
 preview=calloc(1,sizeof(*preview));if(!preview)return -1;
 if(ssa_room_preview_load(preview,zip,length)!=1){free(preview);return -1;}
 result=init_players(g,rom,size,0,0,1,0,0,preview,NULL);
 if(result==1){g->reload_map=malloc(length);if(!g->reload_map){ssa_native_game_free(g);result=-1;}
     else{memcpy(g->reload_map,zip,length);g->reload_map_size=length;}}
 ssa_room_preview_free(preview);free(preview);return result;}
int ssa_native_game_init_arena_preview(SsaNativeGame *g,const uint8_t *rom,size_t size,const void *zip,size_t length,unsigned count,unsigned local,unsigned limit)
{SsaRoomPreview *preview;int result;
 if(!g || g->rom || count<1 || count>SSA_MAX_PLAYERS || local>=count || !limit || limit>100)return -1;
 preview=calloc(1,sizeof(*preview));if(!preview)return -1;
 if(ssa_arena_preview_load(preview,zip,length)!=1 || count>preview->arena_player_limit){ssa_room_preview_free(preview);free(preview);return -1;}
 result=init_players(g,rom,size,0,0,count,local,limit,preview,NULL);
 ssa_room_preview_free(preview);free(preview);return result;}
int ssa_native_game_init_coop_entry(SsaNativeGame *g,const uint8_t *rom,size_t size,const void *zip,size_t length,
                                  const SsaSpawnMarker *starts,unsigned count,unsigned local,unsigned exit_sector){
    SsaRoomPreview *preview;SsaSpawnMarker admitted[SSA_MAX_PLAYERS];int result;
    if(!g || g->rom || g->loaded || g->game.updating || !rom || size!=0x800000 || !starts || count<1 || count>SSA_MAX_PLAYERS || local>=count)return -1;
    memcpy(admitted,starts,count*sizeof(*starts));preview=calloc(1,sizeof(*preview));if(!preview)return -1;
    if(ssa_room_preview_load(preview,zip,length)!=1 || ssa_room_preview_coop_starts(preview,admitted,count,exit_sector)!=1){
        ssa_room_preview_free(preview);free(preview);return -1;}
    result=init_players(g,rom,size,0,0,count,local,0,preview,admitted);
    ssa_room_preview_free(preview);free(preview);if(result!=1)ssa_native_game_free(g);return result;
}
#include "native_coop_original.inc"
static int carry_valid(const SsaNativeCarry *s)
{
    unsigned i;SsaNetricsaJournal journal;
    if(!(s && s->inventory.health>0 && s->inventory.pending_count<=SSA_PENDING_WEAPON_CAPACITY &&
        (s->inventory.weapons&1) && !(s->inventory.weapons&~0x3ffu) && s->weapon>=1 && s->weapon<=10 &&
        (s->inventory.weapons&(1u<<(s->weapon-1))) && s->inventory.ammo[s->weapon-1]>0 && s->third_person<=1 &&
        s->previous_weapon<=10 && s->alternate_weapons<=1 && s->dual_colts<=1 &&
        s->weapon_variant<=1 && s->previous_variant<=1 && s->colt_rounds[0]<=6 && s->colt_rounds[1]<=6 &&
        (!s->weapon_variant || (s->weapon==2 && s->dual_colts && s->alternate_weapons)) &&
        (!s->previous_variant || (s->previous_weapon==2 && s->dual_colts)) &&
        !(s->journal.weapons&~0x3ffu) && !(s->journal.enemies&~0xfffu) &&
        !(s->journal.read_weapons&~s->journal.weapons) && !(s->journal.read_enemies&~s->journal.enemies)))return 0;
    journal=s->journal;if(netricsa_history(&journal)!=1)return 0;
    for(i=0;i<s->inventory.pending_count;++i)if(s->inventory.pending_weapons[i]<1 || s->inventory.pending_weapons[i]>10)return 0;
    return 1;
}
int ssa_native_game_weapon_progress(SsaWeaponProgress *saved,SsaWeaponProgressStats stats[10],const SsaNativeGame *g)
{
    SsaWeaponProgress next={0};SsaWeaponProgressStats rows[10];unsigned i;
    if(!saved || !stats || !g || !g->loaded || g->coop_entry || g->error_line || g->game.updating || g->world.query_active ||
       g->combat.updating || g->spawn.updating || g->player.updating || g->weapon.updating)return -1;
    for(i=0;i<10;++i){rows[i].owned=rows[i].ammo=0;rows[i].shots=g->weapon_game.shots[i];rows[i].hits=g->weapon.hits[i];}
    if(ssa_weapon_progress_capture(&next,rows,&g->players[g->local_player].inventory,&g->gameplay.weapon,0)!=1)return -1;
    *saved=next;memcpy(stats,rows,sizeof rows);return 1;
}
int ssa_native_game_carry_capture(SsaNativeCarry *out,const SsaNativeGame *g)
{
    SsaNativeCarry next={0};SsaWeaponProgress saved;SsaWeaponProgressStats stats[10];unsigned i;
    if(!out || ssa_native_game_weapon_progress(&saved,stats,g)!=1)return -1;
    next.inventory=g->players[g->local_player].inventory;next.inventory.weapons=saved.weapons;
    memcpy(next.inventory.ammo,saved.ammo,sizeof saved.ammo);
    next.score=g->score;next.weapon=saved.requested;
    next.third_person=g->player.view.third_person!=0;
    next.previous_weapon=g->previous_weapon;
    next.alternate_weapons=g->alternates.enabled;next.dual_colts=g->alternates.dual_colts;
    next.weapon_variant=saved.requested==2?g->alternates.requested_variant:0;
    next.previous_variant=g->alternates.previous_variant;
    memcpy(next.colt_rounds,g->alternates.rounds,sizeof next.colt_rounds);
    if(ssa_native_game_netricsa_entries(&next.journal,g)!=1)return -1;
    if(next.weapon<1 || next.weapon>10 || !(next.inventory.weapons&(1u<<(next.weapon-1))) || next.inventory.ammo[next.weapon-1]<=0){
        next.weapon=1;next.weapon_variant=0;
        for(i=1;i<=10;++i)if((next.inventory.weapons&(1u<<(i-1))) && next.inventory.ammo[i-1]>0)next.weapon=i;
    }
    if(!carry_valid(&next))return -1;
    *out=next;return 1;
}
int ssa_native_game_carry_apply(SsaNativeGame *g,const SsaNativeCarry *s)
{
    SsaWeaponProgress saved;
    if(!g || !g->loaded || g->coop_entry || g->error_line || g->game.updating || g->world.query_active ||
       g->combat.updating || g->spawn.updating || g->player.updating || g->weapon.updating ||
       g->frame_game.counter || !carry_valid(s))return -1;
    g->players[g->local_player].inventory=s->inventory;g->score=s->score;
    g->journal=s->journal;
    saved.current=s->weapon;saved.requested=(uint16_t)s->weapon;saved.weapons=s->inventory.weapons;
    memcpy(saved.ammo,s->inventory.ammo,sizeof saved.ammo);
    g->player.view.third_person=(uint8_t)s->third_person;
    g->previous_weapon=s->previous_weapon;
    g->alternates.enabled=s->alternate_weapons;g->alternates.dual_colts=s->dual_colts;
    g->actor_scene.screen_mirrors=s->alternate_weapons;
    g->alternates.variant=g->alternates.requested_variant=s->weapon_variant;
    g->alternates.previous_variant=s->previous_variant;g->alternates.weapon=s->weapon;
    g->alternates.left_y=s->weapon_variant?0x5000:0xdc00;
    memcpy(g->alternates.rounds,s->colt_rounds,sizeof g->alternates.rounds);
    if(g->alternates.enabled && s->colt_rounds[0]==6){
        g->alternates.reload_phase=1;g->alternates.reload_dual=s->dual_colts;
    }
    g->pickup.repeat_weapon=s->alternate_weapons && !s->dual_colts?2:0;
    g->pickup.collect_owned_weapons=1;
    g->gameplay.weapon.flags&=~UINT32_C(0x1400);
    return ssa_weapon_progress_restore(&g->players[g->local_player].inventory,&g->gameplay.weapon,&g->weapon.object,&saved);
}
int ssa_native_game_carry_next(SsaNativeCarry *out,const SsaNativeGame *g)
{
    SsaNativeCarry next;unsigned current;
    if(!out || !g || !g->finished || ssa_native_game_carry_capture(&next,g)!=1)return -1;
    current=g->gameplay.weapon.current;
    if(current>=1 && current<=10 && (next.inventory.weapons&(1u<<(current-1))) && next.inventory.ammo[current-1]>0)
        {next.weapon=current;next.weapon_variant=current==2?g->alternates.variant:0;}
    if(!ssa_balance_classic(g->damage.alternate_balance)){next.inventory.health=100;next.inventory.stat_c4=next.inventory.stat_c6=0;}
    next.inventory.pending_count=0;
    memset(next.inventory.pending_weapons,0,sizeof next.inventory.pending_weapons);
    *out=next;return 1;
}
int ssa_native_game_init_campaign(SsaNativeGame *g,const uint8_t *rom,size_t size,
    unsigned level,unsigned difficulty,const SsaNativeCarry *progress)
{
    static const uint8_t continues[]={5,3,2};
    if(level>=12 || difficulty>=3 || (progress && !carry_valid(progress)))return -1;
    if(ssa_native_game_init_loadout(g,rom,size,level,!progress && level?difficulty*12+level+1:0)!=1)return -1;
    g->damage.difficulty=(uint8_t)difficulty;
    g->gameplay.life_game.continue_flag=g->game.life_game.continue_flag=continues[difficulty];
    return progress?ssa_native_game_carry_apply(g,progress):1;
}
void ssa_native_game_free(SsaNativeGame *g)
{
    unsigned i;
    if(!g || g->game.updating)return;
    /* Teardown releases actors too; only live sessions retain enemy bodies. */
    g->spawn.before_release=NULL;
    free(g->reload_map);g->reload_map=NULL;g->reload_map_size=0;
    audio_unbind(g);
    if(g->input_runtime.input)(void)ssa_pc_input_runtime_free(&g->input_runtime);
    if(g->game.frame)(void)ssa_game_runtime_free(&g->game);
    if(g->enemies.combat)(void)ssa_enemy_control_runtime_free(&g->enemies);
    if(g->entities.combat)(void)ssa_entity_runtime_free(&g->entities);
    if(g->pickup_respawn.combat)(void)ssa_pickup_respawn_runtime_free(&g->pickup_respawn);
    if(g->actor_runtime.spawn)(void)ssa_actor_animation_runtime_free(&g->actor_runtime);
    if(g->camera_trace.world)(void)ssa_weapon_aim_free(&g->camera_trace);
    if(g->projectiles.combat)(void)ssa_projectile_runtime_free(&g->projectiles);
    for(i=0;i<g->player_count;++i)if(ssa_native_player_weapon(g,i)->player)(void)ssa_weapon_runtime_free(ssa_native_player_weapon(g,i));
    if(g->pickup.loaded)(void)ssa_pickup_runtime_free(&g->pickup);
    if(g->combat.spawn)(void)ssa_combat_runtime_free(&g->combat);
    if(g->queries.spawn)(void)ssa_enemy_queries_free(&g->queries);
    if(g->actor_scene.loaded)(void)ssa_actor_scene_free(&g->actor_scene);
    if(g->world_scene.loaded)(void)ssa_world_scene_free(&g->world_scene);
    for(i=0;i<g->player_count;++i){
        if(ssa_native_player_gameplay(g,i)->runtime)(void)ssa_player_gameplay_free(ssa_native_player_gameplay(g,i));
        if(ssa_native_player_runtime(g,i)->player)(void)ssa_player_runtime_free(ssa_native_player_runtime(g,i));
        if(i!=g->local_player)ssa_slide_free(&g->remote_slides[i]);
    }
    if(g->spawn.world)(void)ssa_script_spawn_free(&g->spawn);
    ssa_world_free(&g->world);ssa_slide_free(&g->slide);
    ssa_map_collision_free(&g->automap_query);
    ssa_map_collision_free(&g->use_query);
    (void)ssa_spawn_plan_free(&g->plan);
    if(g->level_runtime.map)(void)ssa_level_runtime_free(&g->level_runtime);
    if(g->masked_reference_renderer){ssa_pc_renderer_free(g->masked_reference_renderer);free(g->masked_reference_renderer);}
    if(g->water_renderer){ssa_pc_renderer_free(g->water_renderer);free(g->water_renderer);}
    ssa_water_free(&g->water_render);ssa_water_scene_free(&g->water_scene);
    free(g->decal_storage);g->decal_storage=NULL;
    ssa_map_texture_bindings_free(&g->bindings);ssa_texture_assets_free(&g->textures);
    ssa_sprite_assets_free(&g->sprite_assets);ssa_actor_assets_free(&g->actor_assets);ssa_map_assets_free(&g->map);
    memset(g,0,sizeof(*g));
}
