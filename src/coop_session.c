#include "native_player_access.h"
#include "ssa/coop_session.h"
#include "coop_internal.h"
#include "coop_digest_internal.h"
#include "coop_transition_internal.h"
#include <stdlib.h>
#include <string.h>

/* Value-only entry state, never a native world copy or a mid-map save. */
typedef struct CoopEntry {
    SsaInventory inventory[SSA_MAX_PLAYERS];
    uint16_t selected[SSA_MAX_PLAYERS];
    uint8_t view[SSA_MAX_PLAYERS];
    struct {unsigned dual,variant,requested,rounds[2];} alternate[SSA_MAX_PLAYERS];
    uint32_t score;
    unsigned valid,carry;
} CoopEntry;
typedef struct CoopMusic CoopMusic;
struct SsaCoopSession {
    SsaCoopPreview preview;
    SsaNativeGame *game;
    const uint8_t *rom;size_t rom_size;
    unsigned map,observer,status,busy,friendly_fire,player_lifecycle;
    uint32_t generation;
    CoopEntry entry;
    CoopMusic *music;
    uint64_t music_seen;
    unsigned music_selection,original_command;
    uint32_t music_tick;
    uint64_t sounds_seen;
    unsigned sounds_enabled,sounds_error,emitters_started,emitters_stopped;
    unsigned footsteps_enabled,footsteps_error;
    uint64_t footsteps_emitted;
    unsigned player_sounds_enabled,player_sounds_error,player_sound_loops[SSA_MAX_PLAYERS];
    uint64_t player_sounds_emitted;
    unsigned enemy_sounds_enabled,enemy_sounds_error,enemy_sounds_resume;
    uint64_t enemy_sounds_emitted;
    uint8_t enemy_sound_loops[100];
    uint32_t enemy_sound_generations[100];
    unsigned mover_sounds_enabled,mover_sounds_error;
    uint32_t mover_sound_active;
    uint64_t mover_sounds_emitted;
    unsigned damage_sounds_enabled,damage_sounds_error;
    uint64_t damage_sounds_emitted;
    uint32_t damage_sound_flash[SSA_MAX_PLAYERS];
    uint8_t damage_sound_counter;
    unsigned effect_sounds_enabled,effect_sounds_error;
    uint64_t effect_sounds_emitted;
    SsaWeaponImpactState effect_impact;
};
static int capture_entry(CoopEntry *out,SsaNativeGame *g,unsigned carry){
    CoopEntry entry={0};
    /* An eligible exit can coincide with a teammate's admitted attack. Validate
     * that live state; only value inventory/selection enters the next world. */
    if(carry>1 || !ssa_coop_weapons_valid(g,1,g->coop_weapon_attacks))return 0;
    entry.valid=1;entry.carry=carry;entry.score=g->score;
    for(unsigned i=0;i<g->player_count;++i){
        SsaInventory *v=&entry.inventory[i];*v=g->players[i].inventory;
        unsigned selected=ssa_native_player_gameplay(g,i)->weapon.requested,count=v->pending_count;
        if(v->health<=0 || v->stat_c4<0 || v->stat_c6<0 || !(v->weapons&1) || (v->weapons&~1023u))return 0;
        for(unsigned j=0;j<10;++j)if(v->ammo[j]<0)return 0;
        /* Match ordinary campaign capture's usable-weapon fallback, followed
         * by original LIFO pickup settlement on a private inventory copy. */
        if(selected<1 || selected>10 || !(v->weapons&(1u<<(selected-1))) || !v->ammo[selected-1]){
            selected=1;
            for(unsigned j=1;j<=10;++j)if((v->weapons&(1u<<(j-1))) && v->ammo[j-1]>0)selected=j;
        }
        if(!(v->weapons&(1u<<(selected-1))) || v->ammo[selected-1]<=0)return 0;
        SsaWeaponControl control={0};control.current=control.requested=(uint16_t)selected;
        for(unsigned j=0;j<count;++j){control.flags=0;if(ssa_weapon_update_pc(v,&control,&g->inventory_rules,1)<0)return 0;}
        selected=control.requested;
        if(selected<1 || selected>10 || !(v->weapons&(1u<<(selected-1))) || v->ammo[selected-1]<=0)return 0;
        if(!ssa_balance_classic(g->damage.alternate_balance)){v->health=100;v->stat_c4=v->stat_c6=0;}v->pending_count=0;memset(v->pending_weapons,0,sizeof v->pending_weapons);
        entry.selected[i]=(uint16_t)selected;entry.view[i]=(uint8_t)!!ssa_native_player_runtime(g,i)->view.third_person;
        if(g->coop_rules&SSA_ARENA_ENHANCED_WEAPONS){const SsaAlternateWeapons *a=ssa_native_player_alternates_const(g,i);
            if(a->dual_colts>1 || a->variant>1 || a->requested_variant>1 || a->rounds[0]>6 || a->rounds[1]>6)return 0;
            entry.alternate[i].dual=a->dual_colts;entry.alternate[i].variant=a->variant;entry.alternate[i].requested=a->requested_variant;
            memcpy(entry.alternate[i].rounds,a->rounds,sizeof a->rounds);}
    }
    *out=entry;return 1;
}
static int apply_entry(SsaNativeGame *g,const CoopEntry *entry){
    if(!entry->valid)return 1; /* Original open/retry retains authored defaults. */
    g->score=entry->score;
    for(unsigned i=0;i<g->player_count;++i){
        ssa_native_player_runtime(g,i)->view.third_person=(g->coop_rules&SSA_ARENA_THIRDPERSON)?entry->view[i]:0;
        if(entry->carry){
            SsaPlayerSpawn *p=&g->players[i];SsaPlayerGameplay *gp=ssa_native_player_gameplay(g,i);
            SsaWeaponRuntime *wr=ssa_native_player_weapon(g,i);
            SsaWeaponProgress saved={0};saved.current=saved.requested=entry->selected[i];
            saved.weapons=entry->inventory[i].weapons;memcpy(saved.ammo,entry->inventory[i].ammo,sizeof saved.ammo);
            p->inventory=entry->inventory[i];p->entity_health=p->inventory.health;gp->weapon.flags&=~UINT32_C(0x1400);
            if(ssa_weapon_progress_restore(&p->inventory,&gp->weapon,&wr->object,&saved)!=1)return 0;
            p->motion.movement.weapon_flags=gp->weapon.flags;
            g->coop_weapon_controls=1;
            if(g->coop_rules&SSA_ARENA_ENHANCED_WEAPONS){SsaAlternateWeapons *a=ssa_native_player_alternates(g,i);
                a->dual_colts=entry->alternate[i].dual;a->variant=entry->selected[i]==2?entry->alternate[i].requested:0;
                a->requested_variant=a->variant;a->weapon=entry->selected[i];a->left_y=a->variant?0x5000:0xdc00;
                memcpy(a->rounds,entry->alternate[i].rounds,sizeof a->rounds);
                if(a->rounds[0]==6){a->reload_phase=1;a->reload_dual=a->variant;}}
        }
    }
    return 1;
}
static int entry_ready(SsaNativeGame *g){
    /* Reuse full traversal admission without simulating a frame. This candidate
     * is still private; restore its pause bit before publication or retirement. */
    SsaCoopMoveCommand commands[SSA_MAX_PLAYERS]={0};uint16_t flags=g->frame_game.flags;
    g->frame_game.flags|=1;
    int result=ssa_coop_preview_traverse(g,0,commands,g->player_count);
    g->frame_game.flags=flags;return result==0 && !g->error_line;
}
static int idle(const SsaCoopSession *s){
    const SsaNativeGame *g=s?s->game:NULL;
    if(!s || s->busy || !g || !g->loaded || !g->coop_entry || (!g->room_preview && !g->coop_original) ||
       g->arena_mode || g->rom!=s->rom || g->rom_size!=s->rom_size ||
       g->coop_rules!=s->preview.rules || g->coop_rules_set!=s->preview.rules_set || g->damage.difficulty!=ssa_balance_base(s->preview.balance_revision,s->preview.difficulty) ||
       (ssa_balance_classic(s->preview.balance_revision) && g->damage.balance_difficulty!=s->preview.difficulty) ||
       g->damage.alternate_balance!=s->preview.balance_revision || g->coop_balance_revision!=s->preview.balance_revision ||
       s->friendly_fire>1 || g->combat.coop_friendly_fire!=s->friendly_fire ||
       s->player_lifecycle>1 || g->coop_player_lifecycle!=s->player_lifecycle || g->coop_player_sounds || g->coop_enemy_sounds || g->coop_mover_sounds ||
       g->combat.coop_damage_cue || g->combat.coop_damage_context || g->coop_effect_sounds ||
       g->player_count!=s->preview.player_count || g->local_player!=s->observer ||
       g->game.updating || g->frame.updating || g->world.query_active ||
       g->level_runtime.updating || g->level_runtime.movers.updating ||
       g->level_runtime.switches.updating)return 0;
    for(unsigned i=0;i<g->player_count;++i){
        const SsaPlayerRuntime *r=ssa_native_player_runtime_const(g,i);
        if(r->updating)return 0;
    }
    return 1;
}
#include "coop_music.inc"
#include "coop_sounds.inc"
#include "coop_footsteps.inc"
#include "coop_player_sounds.inc"
#include "coop_enemy_sounds.inc"
#include "coop_mover_sounds.inc"
#include "coop_damage_sounds.inc"
#include "coop_effect_sounds.inc"
#include "coop_visuals.inc"
#include "coop_respawn.inc"
#include "coop_digest_session.inc"
static void retire_game(SsaNativeGame *g){if(g){ssa_native_game_free(g);free(g);}}
int ssa_coop_session_open(SsaCoopSession **out,const void *data,size_t length,
    unsigned map,unsigned observer,const uint8_t *rom,size_t size,const SsaLoadControl *control){
    SsaCoopSession *s;
    if(!out || *out || !rom || size!=0x800000 || !ssa_load_continue(control))return -1;
    s=calloc(1,sizeof(*s));if(!s)return -1;
    s->game=calloc(1,sizeof(*s->game));
    if(!s->game || ssa_coop_preview_load_controlled(&s->preview,data,length,control)!=1 ||
       !ssa_load_continue(control) || ssa_coop_preview_build_entry(&s->preview,map,observer,s->game,rom,size)!=1 ||
       !visuals_open(s->game) || !ssa_load_continue(control) || *out)goto fail;
    s->rom=rom;s->rom_size=size;s->map=map;s->observer=observer;s->original_command=2;
    s->status=SSA_COOP_SESSION_ACTIVE;s->generation=1;*out=s;return 1;
fail:retire_game(s->game);ssa_coop_preview_free(&s->preview);free(s);return -1;
}
int ssa_coop_session_info(const SsaCoopSession *s,SsaCoopSessionInfo *out){
    SsaCoopSessionInfo info={0};if(!s || !s->game || !out)return -1;
    info.generation=s->generation;info.tick=s->game->frame_game.counter;info.status=s->status;
    info.map=s->map;info.observer=s->observer;info.players=s->preview.player_count;info.friendly_fire=s->friendly_fire;
    info.player_lifecycle=s->player_lifecycle;
    memcpy(info.identity,s->preview.identity,sizeof info.identity);*out=info;return 1;
}
SsaNativeGame *ssa_coop_session_game(SsaCoopSession *s){return s && !s->busy?s->game:NULL;}
unsigned ssa_coop_session_initial_map(const SsaCoopSession *s){return s && !s->busy?s->preview.start_map:(unsigned)-1;}
int ssa_coop_session_friendly_fire_set(SsaCoopSession *s,uint32_t generation,uint32_t tick,unsigned enabled){
    if(!idle(s) || enabled>1 || generation!=s->generation || tick!=s->game->frame_game.counter ||
       s->status!=SSA_COOP_SESSION_ACTIVE || s->game->error_line || s->game->combat.updating ||
       s->game->combat.explosion.updating || s->game->damage.updating || s->game->spawn.updating)return -1;
    if(enabled==s->friendly_fire)return 1;
    if(s->generation==UINT32_MAX)return -1;
    s->friendly_fire=enabled;s->game->combat.coop_friendly_fire=enabled;++s->generation;return 1;
}
int ssa_coop_session_at_exit(const SsaCoopSession *s){
    if(!idle(s) || s->status!=SSA_COOP_SESSION_ACTIVE)return 0;
    const SsaNativeGame *g=s->game;
    if(g->error_line || g->finished || (!g->custom.enabled && !g->coop_original) || !g->frame_game.counter || (g->frame_game.flags&1) ||
       s->map>=s->preview.campaign.count || !ssa_coop_projectiles_valid(g,1) || !ssa_coop_pickups_valid(g,1))return 0;
    unsigned exit=s->preview.campaign.exits[s->map],at_exit=0;
    if(!g->coop_original && exit>=g->map.sector_count)return 0;
    for(unsigned i=0;i<g->player_count;++i){const SsaPlayerSpawn *p=&g->players[i];
        if(!p->active || p->entity.owner!=&g->world || p->entity.player_index!=i ||
           p->inventory.health<=0 || (p->entity.body.flags&(s->player_lifecycle?0x20:0xa0)) ||
           p->entity.sector<0 || (unsigned)p->entity.sector>=g->map.sector_count)return 0;
        if((unsigned)p->entity.sector==exit)at_exit=1;
    }
    return g->coop_original?g->coop_original_exit!=0:g->custom.exit_ankh?g->custom.ankh_collected!=0:at_exit;
}
int ssa_coop_session_step(SsaCoopSession *s,uint32_t generation,uint32_t tick,const SsaCoopMoveCommand *cmd,unsigned count){
    int result;SsaCoopFootsteps steps={0};SsaCoopPlayerSounds cues={0};SsaCoopEnemySounds enemies={0};SsaCoopMoverSounds movers={0};SsaCoopDamageSounds damage={0};SsaCoopEffectSounds effects={0};
    if(!idle(s) || generation!=s->generation || tick!=s->game->frame_game.counter || s->status!=SSA_COOP_SESSION_ACTIVE)return -1;
    s->busy=1;
    unsigned requested=s->game->gameplay.weapon.requested;
    uint32_t serial=s->game->weapon.shot_serial;
    effects.impact=s->effect_impact;s->game->coop_effect_sounds=&effects;
    s->game->coop_enemy_sounds=&enemies; /* Keep loop history while muted too. */
    s->game->coop_mover_sounds=&movers;
    damage.players=s->game->player_count;s->game->combat.coop_damage_cue=ssa_coop_damage_cue;s->game->combat.coop_damage_context=&damage;
    if(s->music && s->player_sounds_enabled && !s->player_sounds_error)s->game->coop_player_sounds=&cues;
    result=s->footsteps_enabled && !s->footsteps_error && s->music?
        ssa_coop_traverse_footsteps(s->game,tick,cmd,count,&steps):ssa_coop_preview_traverse(s->game,tick,cmd,count);
    s->game->coop_player_sounds=NULL;
    s->game->coop_effect_sounds=NULL;
    s->game->coop_enemy_sounds=NULL;
    s->game->combat.coop_damage_cue=NULL;s->game->combat.coop_damage_context=NULL;
    if(result==1)ssa_coop_mover_sound_capture(s->game); /* Native final world sync. */
    s->game->coop_mover_sounds=NULL;
    if(result==1)visuals_tick(s->game,&effects,&damage,cmd,requested,serial);
    if(result==SSA_COOP_TRAVERSE_FATAL)s->status=SSA_COOP_SESSION_FATAL;
    else if(s->game->error_line)s->status=SSA_COOP_SESSION_FAILED;
    else if(result==1){music_events(s,enemies.music);footsteps_tick(s,&steps);player_sounds_tick(s,&cues);enemy_sounds_tick(s,&enemies);mover_sounds_tick(s,&movers);damage_sounds_tick(s,&damage);effect_sounds_tick(s,&effects);sounds_tick(s);}
    s->busy=0;return result;
}
struct SsaCoopTransition {
    SsaCoopSession *owner;
    SsaNativeGame *next;
    CoopMusic *music;
    CoopEntry entry;
    uint32_t generation,tick;
    unsigned map,advance,complete;
};
void ssa_coop_discard(SsaCoopTransition **handle){
    SsaCoopTransition *p=handle?*handle:NULL;
    if(!p)return;
    music_free(p->music);
    retire_game(p->next);
    free(p);
    *handle=NULL;
}
int ssa_coop_prepare(SsaCoopSession *s,uint32_t generation,uint32_t tick,unsigned advance,
                     const SsaLoadControl *control,SsaCoopTransition **out,SsaCoopDigest *digest){
    if(!out || *out || !idle(s) || generation!=s->generation || generation==UINT32_MAX ||
       tick!=s->game->frame_game.counter || s->game->error_line || advance>1 ||
       s->status!=(unsigned)(advance?SSA_COOP_SESSION_ACTIVE:SSA_COOP_SESSION_FATAL))return -1;
    if(advance && !ssa_coop_session_at_exit(s))return 0;
    SsaCoopTransition *p=calloc(1,sizeof *p);
    if(!p)return -1;
    p->owner=s;p->generation=generation;p->tick=tick;p->advance=advance;
    p->complete=advance && s->map+1==s->preview.campaign.count;
    p->map=s->map+(advance && !p->complete);
    p->entry=s->entry;
    s->busy=1;
    if(advance){
        CoopEntry captured;
        if(!capture_entry(&captured,s->game,s->preview.campaign.inventory_carry))goto fail;
        if(!p->complete)p->entry=captured;
    }
    if(!ssa_load_continue(control))goto fail;
    if(!p->complete){
        p->next=calloc(1,sizeof *p->next);
        if(!p->next || ssa_coop_preview_build_entry(&s->preview,p->map,s->observer,p->next,s->rom,s->rom_size)!=1)goto fail;
        p->next->combat.coop_friendly_fire=s->friendly_fire;
        p->next->coop_player_lifecycle=s->player_lifecycle;
        if(!apply_entry(p->next,&p->entry) || (advance && !entry_ready(p->next)) || !visuals_open(p->next))goto fail;
        if(s->music && !(p->music=music_prepare(s,p->map,s->music->mixer.sample_rate,0,s->music->gameplay,2)))goto fail;
        if(!ssa_load_continue(control))goto fail;
    }
    if(*out || (digest && projected_digest(s,p->complete?s->game:p->next,&p->entry,generation+1,p->map,
           p->complete?SSA_COOP_SESSION_COMPLETE:SSA_COOP_SESSION_ACTIVE,digest)!=1))goto fail;
    *out=p;s->busy=0;
    return p->complete?2:1;
fail:
    ssa_coop_discard(&p);s->busy=0;return -1;
}
int ssa_coop_publish(SsaCoopSession *s,SsaCoopTransition **handle){
    SsaCoopTransition *p=handle?*handle:NULL;
    if(!p || p->owner!=s || !idle(s) || s->generation!=p->generation ||
       s->game->frame_game.counter!=p->tick || s->game->error_line ||
       s->status!=(unsigned)(p->advance?SSA_COOP_SESSION_ACTIVE:SSA_COOP_SESSION_FATAL))return -1;
    s->busy=1;
    int result=p->complete?2:1;
    if(!p->complete){
        SsaNativeGame *old=s->game;
        s->game=p->next;p->next=NULL;
        s->entry=p->entry;s->map=p->map;
        music_commit(s,p->music);p->music=NULL;
        retire_game(old);
    }
    ++s->generation;
    s->status=p->complete?SSA_COOP_SESSION_COMPLETE:SSA_COOP_SESSION_ACTIVE;
    ssa_coop_discard(handle);s->busy=0;
    return result;
}
static int change_map(SsaCoopSession *s,uint32_t generation,uint32_t tick,unsigned advance,const SsaLoadControl *control){
    SsaCoopTransition *p=NULL;
    int r=ssa_coop_prepare(s,generation,tick,advance,control,&p,NULL);
    if(r>0)r=ssa_coop_publish(s,&p);
    ssa_coop_discard(&p);
    return r;
}
int ssa_coop_session_advance(SsaCoopSession *s,uint32_t generation,uint32_t tick,const SsaLoadControl *control){
    return change_map(s,generation,tick,1,control);
}
int ssa_coop_session_retry(SsaCoopSession *s,uint32_t generation,uint32_t tick,const SsaLoadControl *control){
    return change_map(s,generation,tick,0,control);
}
int ssa_coop_session_close(SsaCoopSession **handle){
    SsaCoopSession *s;if(!handle)return -1;if(!(s=*handle))return 1;
    if(s->busy || !idle(s))return -1;
    s->busy=1;music_free(s->music);retire_game(s->game);ssa_coop_preview_free(&s->preview);free(s);*handle=NULL;return 1;
}
