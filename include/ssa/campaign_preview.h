#ifndef SSA_CAMPAIGN_PREVIEW_H
#define SSA_CAMPAIGN_PREVIEW_H
#include "ssa/native_game.h"
#include "ssa/mod_screen.h"
#include "ssa/sound_bank.h"
typedef struct SsaAmbientEmitter {int16_t x,y,z;uint16_t sound,radius,start,stop,loop;} SsaAmbientEmitter;
enum {SSA_CAMPAIGN_PREVIEW_MAPS=16,SSA_CAMPAIGN_CHECKPOINT_BYTES=128};
/* Owned archive, immutable map payloads; zero-init/free outside game updates.
 * Checkpoints are map-entry values, never world pointers or mid-map snapshots. */
typedef struct SsaCampaignPreview {
    uint8_t *storage;size_t size;
    const uint8_t *maps[SSA_CAMPAIGN_PREVIEW_MAPS];size_t map_sizes[SSA_CAMPAIGN_PREVIEW_MAPS];
    uint8_t *reload_maps[SSA_CAMPAIGN_PREVIEW_MAPS]; /* Optional owned live artwork revisions. */
    const uint8_t *music[SSA_CAMPAIGN_PREVIEW_MAPS];size_t music_sizes[SSA_CAMPAIGN_PREVIEW_MAPS];
    unsigned music_gain[SSA_CAMPAIGN_PREVIEW_MAPS],music_repeat[SSA_CAMPAIGN_PREVIEW_MAPS],xm_music;
    SsaModPanel panels[SSA_MOD_PANELS];unsigned panel_count;
    char id[128],title[128],map_ids[SSA_CAMPAIGN_PREVIEW_MAPS][128];uint8_t identity[32];
    uint16_t exits[SSA_CAMPAIGN_PREVIEW_MAPS];
    unsigned static_sprites,masked_portals,gameplay,movers,switches,architecture,sector_tree,teleports,wide_coordinates,events,decorations;
    unsigned count,inventory_carry,index,complete,has_entry;
    SsaNativeCarry entry;SsaNativeGame *active;
    unsigned event_music,event_music_count,map_event_counts[SSA_CAMPAIGN_PREVIEW_MAPS];
    const uint8_t *event_tracks[64];unsigned event_sizes[64],event_gains[64],event_repeat[64];
    /* 0: unbound, 1..64: track+1, 65535: silence. */
    uint16_t music_events[SSA_CAMPAIGN_PREVIEW_MAPS][64];
    SsaSoundBank sounds;unsigned campaign_sounds,ambient_emitters;
    uint16_t sound_events[SSA_CAMPAIGN_PREVIEW_MAPS][64];
    unsigned emitter_counts[SSA_CAMPAIGN_PREVIEW_MAPS];
    SsaAmbientEmitter emitters[SSA_CAMPAIGN_PREVIEW_MAPS][16];
} SsaCampaignPreview;
#include "ssa/load_control.h"
int ssa_campaign_preview_load(SsaCampaignPreview *,const void *,size_t);
int ssa_campaign_preview_load_controlled(SsaCampaignPreview *,const void *,size_t,const SsaLoadControl *);
void ssa_campaign_preview_free(SsaCampaignPreview *);
int ssa_campaign_preview_begin(SsaCampaignPreview *,SsaNativeGame *,const uint8_t *,size_t);
/* Current map artwork only; other maps/audio/presentation/metadata must match.
 * Keeps existing audio borrows and entry state. Same 1/0/-1 contract as game. */
int ssa_campaign_preview_reload_art(SsaCampaignPreview *,SsaNativeGame *,const SsaCampaignPreview *);
int ssa_campaign_preview_checkpoint(SsaCampaignPreview *,const SsaNativeGame *);
int ssa_campaign_preview_at_exit(const SsaCampaignPreview *,const SsaNativeGame *);
/* 0 not at exit, 1 next game ready, 2 campaign complete, -1 failure.
 * Caller retires old game only after success; failed construction retains state. */
int ssa_campaign_preview_advance(SsaCampaignPreview *,const SsaNativeGame *,SsaNativeGame *);
int ssa_campaign_checkpoint_encode(const SsaCampaignPreview *,uint8_t *,size_t);
int ssa_campaign_checkpoint_decode(SsaCampaignPreview *,const void *,size_t);
/* One-shot music events, highest newly fired event index wins on a shared tick.
 * Selection is a track index, or 65535 for silence. No world mutation. */
int ssa_campaign_music_event(const SsaCampaignPreview *,const SsaNativeGame *,uint64_t *seen,unsigned *selection);
#endif
