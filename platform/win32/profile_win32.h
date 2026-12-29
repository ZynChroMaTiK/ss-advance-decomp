#ifndef SSA_PROFILE_WIN32_H
#define SSA_PROFILE_WIN32_H
#include "ssa/profile.h"
#include "ssa/difficulty_progress.h"
#include "ssa/level_progress.h"
#include "ssa/settings.h"
#include "ssa/scores.h"
#include "ssa/controls.h"
#include <wchar.h>
enum { SSA_SAVE_LANGUAGE,SSA_SAVE_COMPLETE,SSA_SAVE_CLEAR };
typedef struct SsaWin32Profile {
 SsaProfile data;
 wchar_t path[32768];
 unsigned enabled,last_error;
} SsaWin32Profile;
/* Missing files are a clean first launch. Corrupt/unreadable files report an
 * error and use defaults in memory; no file is changed merely by loading it. */
int ssa_win32_serious_open(const SsaWin32Profile *,SsaSeriousProgress *);
int ssa_win32_serious_store(const SsaWin32Profile *,SsaSeriousProgress *,const uint8_t key[32],unsigned levels,unsigned level,unsigned clear);
int ssa_win32_level_progress_open(const SsaWin32Profile *,SsaLevelProgress *);
int ssa_win32_level_progress_store(const SsaWin32Profile *,SsaLevelProgress *,const uint8_t key[32],unsigned levels,unsigned level,unsigned revision,unsigned difficulty,unsigned clear);
int ssa_win32_profile_open(SsaWin32Profile *,const wchar_t *,unsigned enabled);
/* Serialize concurrent writers, reload the latest file, apply only this event,
 * then flush and atomically replace it. Clear does not merge old progress. */
int ssa_win32_profile_store(SsaWin32Profile *,unsigned action,unsigned value);
int ssa_win32_settings_read(SsaSettings *,const wchar_t *);
int ssa_win32_settings_write(const SsaSettings *,const wchar_t *);
int ssa_win32_controls_read(SsaControls *,const wchar_t *);
int ssa_win32_controls_write(const SsaControls *,const wchar_t *);
typedef struct SsaWin32Scores {
 SsaScores data,defaults;
 wchar_t path[32768];
 unsigned enabled,last_error,last_rank;
} SsaWin32Scores;
int ssa_win32_scores_open(SsaWin32Scores *,const uint8_t *,size_t,const wchar_t *,unsigned enabled);
/* Re-read under an exclusive lock, merge ONE submitted record, flush and
 * replace atomically. clear resets to ROM defaults. Failed writes retain the
 * result in memory. Existing progress/settings files are not changed. */
int ssa_win32_scores_store(SsaWin32Scores *,unsigned clear,uint32_t,const char name[12]);
#endif
