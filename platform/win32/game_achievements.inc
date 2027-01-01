#include "../../src/native_player_access.h"
static void achievement_dismiss(App *a){
    /* Retain seen bits: disabling popups discards pending notifications,
     * without making a later profile merge replay them. */
    a->achievement_queue.head=a->achievement_queue.count=0;
    a->achievement_toast_until=0;
}
static int achievement_clear(App *a){
    if(!ssa_win32_achievements_clear(&a->achievement_store))return 0;
    memset(&a->achievement_tracker,0,sizeof a->achievement_tracker);
    memset(&a->achievement_queue,0,sizeof a->achievement_queue);
    achievement_dismiss(a);a->achievement_save_at=0;
    return 1;
}
static void achievement_notify(App *a,uint64_t unlocked){
    ssa_achievement_queue_push(&a->achievement_queue,unlocked);
    if(!a->settings.achievement_popups)achievement_dismiss(a);
}
/* Read-only observers. No pointers into checked worlds survive these calls. */
static void achievement_event(App *a,unsigned id){
    if(!a->achievements_ready || a->smoke || a->startup_test)return;
    uint64_t unlocked=ssa_achievements_event(&a->achievement_store.data,id);
    achievement_notify(a,unlocked);if(unlocked)a->achievement_save_at=0;
}
static void achievement_observe(App *a,const SsaNativeGame *g,unsigned mode,uint32_t generation,unsigned map,unsigned complete){
    if(!a->achievements_ready || !g || !g->loaded || g->local_player>=g->player_count)return;
    const SsaInventory *inventory=&g->players[g->local_player].inventory;
    SsaAchievementSample sample={0};sample.mode=mode;sample.generation=generation;sample.map=map;
    sample.tick=g->frame_game.counter;sample.players=g->player_count;
    sample.elapsed=mode==SSA_ACH_COOP?g->frame_game.counter:g->frame_game.elapsed;
    sample.par_seconds=ssa_completion_par_seconds(g->rom,g->rom_size,map);
    /* Native balance maps Classic Normal/Hard/Serious/Mental to original 1/2. */
    sample.mental_difficulty=ssa_balance_classic(g->damage.alternate_balance) && g->damage.balance_difficulty==SSA_DIFFICULTY_MENTAL;
    const SsaCombatMilestones *milestones=&g->combat.milestones[g->local_player];
    sample.prion_kills=milestones->prion_kills;sample.chainsaw_bosses=milestones->chainsaw_bosses;
    sample.cannon_gunrillas=milestones->cannon_gunrillas;sample.strike_kamikazes=milestones->strike_kamikazes;
    sample.rocket_crabs=milestones->rocket_crabs;
    sample.tommygun_pickups=g->pickup.tommygun_pickups[g->local_player];
    sample.normal_or_higher=g->damage.difficulty>=1 && g->damage.difficulty<=2;
    memcpy(sample.kills,mode==SSA_ACH_COOP?milestones->enemy_kills:g->damage.enemy_kills,sizeof sample.kills);sample.frags=g->frags[g->local_player];
    sample.alive=inventory->health>0;
    sample.weapons=inventory->weapons;sample.dual=g->alternates.enabled && g->alternates.dual_colts;
    sample.base_campaign=mode==SSA_ACH_COOP?g->coop_original:mode==SSA_ACH_SOLO && !g->room_preview && !a->custom_campaign_enabled;
    sample.complete=complete;sample.won=g->damage.winner==g->local_player+1;
    sample.eligible=!g->damage.god_mode && !a->smoke && !a->startup_test;
    sample.boss_infections=g->projectiles.boss_infections[g->local_player];
    sample.werebull_infections=g->projectiles.werebull_infections[g->local_player];
    const SsaWeaponRuntime *weapon=ssa_native_player_weapon_const(g,g->local_player);
    const SsaWeaponControl *wp=weapon->controller.control;
    if(wp && wp->current==9){sample.strike_firing=!!(wp->flags&0x400);
        sample.strike_empty=!!(wp->flags&0x1000) && !weapon->controller.aim.target;}
    const SsaEntity *body=&g->players[g->local_player].entity;
    sample.position_valid=sample.base_campaign && g->level==map;
    sample.x=body->body.x;sample.y=body->body.y;sample.z=body->body.z;sample.vz=body->body.velocity_z;sample.sector=body->sector;
    if(sample.position_valid && map==1 && g->map.sector_count>73){
        const uint8_t *sector=g->map.data+g->map.sectors+73*20;
        sample.barrier_raised=(sector[0]|(unsigned)sector[1]<<8)==128;
    }
    if(sample.position_valid && map==1 && g->map.sector_count>101){
        const uint8_t *sector=g->map.data+g->map.sectors+101*20;
        sample.tommy_wall_open=(sector[2]|(unsigned)sector[3]<<8)!=0;
        for(unsigned i=0;i<g->level_runtime.movers.count;++i){const uint8_t *m=g->level_runtime.movers.records[i];
            if((m[0]|(unsigned)m[1]<<8)==101 && (m[14]&1))sample.tommy_wall_open=1;}
    }
    uint64_t unlocked=ssa_achievements_observe(&a->achievement_store.data,&a->achievement_tracker,&sample);
    achievement_notify(a,unlocked);if(unlocked)a->achievement_save_at=0;
}
static void achievement_service(App *a,uint64_t now,unsigned force){
    if(!a->achievements_ready || a->achievement_store.read_only || (!force && now<a->achievement_save_at))return;
    uint64_t before=a->achievement_store.data.unlocked;
    if(!ssa_win32_achievements_store(&a->achievement_store)){
        a->menu_notice="Could not save achievements.";a->menu_notice_ticks=300;
        a->achievement_save_at=now+10000;return;
    }
    achievement_notify(a,a->achievement_store.data.unlocked&~before);a->achievement_save_at=now+10000;
}
static const SsaUiOverlay *achievement_layer_at(App *a,const SsaUiOverlay *base,uint64_t now){
    if(!a->settings.achievement_popups){achievement_dismiss(a);return base;}
    if(!a->achievements_ready || a->screen_active || a->coop.confirm_leave)return base;
    if(now>=a->achievement_toast_until){
        unsigned id=ssa_achievement_queue_peek(&a->achievement_queue);
        if(id==SSA_ACH_ID_LIMIT)return base;
        if(!a->menu){a->menu=calloc(1,sizeof *a->menu);if(!a->menu)return base;
            if(ssa_menu_init(a->menu,a->rom,a->rom_size,!a->no_music)!=1){free(a->menu);a->menu=NULL;return base;}
            a->menu->achievements=&a->achievement_store.data;}
        if(!ssa_menu_achievement_toast(a->menu,id,&a->achievement_foreground))return base;
        unsigned scroll=a->menu->scroll&511;
        if(!ssa_menu_achievement_animate(a->menu,&a->achievement_foreground,scroll,&a->achievement_toast))return base;
        ssa_achievement_queue_pop(&a->achievement_queue);a->achievement_toast_until=now+3500;
        a->achievement_toast_started=now;a->achievement_scroll_start=scroll;a->achievement_scroll_drawn=scroll;
    }
    /* Match the menu's 64-pixel scroll every eight 60-Hz ticks. Presentation
     * uses elapsed time, never blocks, and only rebuilds when the phase changes. */
    uint64_t elapsed=now>=a->achievement_toast_started?now-a->achievement_toast_started:0;
    unsigned scroll=(a->achievement_scroll_start+(unsigned)((elapsed*3/400)&7)*64)&511;
    if(scroll!=a->achievement_scroll_drawn){
        if(!ssa_menu_achievement_animate(a->menu,&a->achievement_foreground,scroll,&a->achievement_toast))return base;
        a->achievement_scroll_drawn=scroll;
    }
    if(!base)return &a->achievement_toast;
    a->achievement_composed=*base;
    a->achievement_composed.panel=a->achievement_toast.panel;
    for(unsigned y=SSA_ACH_TOAST_Y;y<SSA_ACH_TOAST_Y+SSA_ACH_TOAST_HEIGHT;++y)
    for(unsigned x=SSA_ACH_TOAST_X;x<SSA_ACH_TOAST_X+SSA_ACH_TOAST_WIDTH;++x){unsigned at=y*240+x;
        if(a->achievement_toast.pixels[at]&0x1000000)a->achievement_composed.pixels[at]=a->achievement_toast.pixels[at];}
    return &a->achievement_composed;
}
static const SsaUiOverlay *achievement_layer(App *a,const SsaUiOverlay *base){
    return achievement_layer_at(a,base,GetTickCount64());
}
