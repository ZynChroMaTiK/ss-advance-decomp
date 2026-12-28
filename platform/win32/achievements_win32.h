#ifndef SSA_ACHIEVEMENTS_WIN32_H
#define SSA_ACHIEVEMENTS_WIN32_H
#include "ssa/achievements.h"
#include <wchar.h>
typedef struct SsaAchievementStore {
    SsaAchievements data,committed;
    wchar_t path[32768];
    unsigned enabled,read_only;
} SsaAchievementStore;
int ssa_win32_achievements_open(SsaAchievementStore *,const wchar_t *,unsigned);
/* Nonblocking writer lock, additive counter deltas, atomic replacement. On
 * failure retain pending progress for a later retry. Never overwrite corruption. */
int ssa_win32_achievements_store(SsaAchievementStore *);
/* Explicit Clear Data reset, using the same lock and atomic replacement.
 * May replace a corrupt profile. On failure retain the current state. */
int ssa_win32_achievements_clear(SsaAchievementStore *);
#endif
