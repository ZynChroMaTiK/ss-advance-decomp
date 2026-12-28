#ifndef SSA_MOD_BROWSER_H
#define SSA_MOD_BROWSER_H
#include <stdint.h>
enum {SSA_MOD_BROWSER_MODS=32,SSA_MOD_BROWSER_CAMPAIGNS=64,SSA_MOD_BROWSER_LEVELS=16};
typedef struct SsaModLoadingProgress {
    unsigned percent,stage,current,total,resources;
    char title[64],detail[64];
} SsaModLoadingProgress;
typedef struct SsaBrowserMod {
    char title[64],status[96];uint8_t key[32];
    unsigned enabled,available,discovery_order,deferred;
} SsaBrowserMod;
typedef struct SsaBrowserCampaign {
    char title[64],levels[SSA_MOD_BROWSER_LEVELS][64];
    unsigned mod,count,completed,mental_unlocked;uint8_t identity[32],progress_identity[32];
} SsaBrowserCampaign;
/* Host-only co-op choices, assembled from the current loaded catalogue.
 * The built-in Advance campaign does not consume installed-mod slots.
 * Retain the existing spare capacity for frontend-authored catalog entries. */
enum {SSA_COOP_CATALOG_CAMPAIGNS=SSA_MOD_BROWSER_CAMPAIGNS+2};
typedef struct SsaCoopCatalog {
    unsigned count;
    SsaBrowserCampaign campaigns[SSA_COOP_CATALOG_CAMPAIGNS];
} SsaCoopCatalog;
typedef struct SsaModBrowser {
    unsigned mod_count,campaign_count,arena_count;
    SsaBrowserMod mods[SSA_MOD_BROWSER_MODS];
    SsaBrowserCampaign campaigns[SSA_MOD_BROWSER_CAMPAIGNS];
    struct SsaBrowserArena {char title[64];unsigned mod,player_limit;uint8_t identity[32];} arenas[SSA_MOD_BROWSER_CAMPAIGNS];
} SsaModBrowser;
#endif
