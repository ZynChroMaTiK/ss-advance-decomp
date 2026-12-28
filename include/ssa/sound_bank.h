#ifndef SSA_SOUND_BANK_H
#define SSA_SOUND_BANK_H
#include <stddef.h>
#include <stdint.h>
enum {SSA_SOUND_TARGETS=110,SSA_SOUND_CUSTOM=64,SSA_SOUND_BANK_MAX=32*1024*1024};
typedef struct SsaPcm {
    const uint8_t *data;unsigned bytes,rate,frames,gain,flags,priority,voices;
} SsaPcm;
/* flags: bit0 stereo, bit1 loop, bit2 non-positioned. Owns encoded LE PCM. */
typedef struct SsaSoundBank {uint8_t *storage;size_t size;unsigned count;SsaPcm sounds[SSA_SOUND_TARGETS];} SsaSoundBank;
int ssa_sound_bank_load(SsaSoundBank *,const void *,size_t,unsigned limit);
int ssa_sound_bank_merge(SsaSoundBank *,const SsaSoundBank *);
void ssa_sound_bank_free(SsaSoundBank *);
#endif
