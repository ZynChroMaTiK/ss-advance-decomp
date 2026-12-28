#ifndef SSA_MUSIC_REPLACEMENTS_H
#define SSA_MUSIC_REPLACEMENTS_H
#include <stddef.h>
#include <stdint.h>
#include "ssa/load_control.h"
enum {SSA_MUSIC_FIRST=110,SSA_MUSIC_COUNT=24,SSA_MUSIC_BANK_LIMIT=64*1024*1024};
/* Zero initialized, owned encoded XM. Indexed by original song minus 110. */
typedef struct SsaMusicReplacements {
    uint8_t *storage;size_t size;
    const uint8_t *tracks[SSA_MUSIC_COUNT];
    unsigned sizes[SSA_MUSIC_COUNT],gains[SSA_MUSIC_COUNT],repeat[SSA_MUSIC_COUNT];
} SsaMusicReplacements;
int ssa_music_replacements_load(SsaMusicReplacements *,const void *,size_t);
int ssa_music_replacements_load_controlled(SsaMusicReplacements *,const void *,size_t,const SsaLoadControl *);
/* Atomic last-matching-track merge; copies bytes and never borrows the layer. */
int ssa_music_replacements_merge(SsaMusicReplacements *,const SsaMusicReplacements *);
void ssa_music_replacements_free(SsaMusicReplacements *);
#endif
