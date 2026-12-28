#ifndef SSA_COOP_AUDIO_WIN32_H
#define SSA_COOP_AUDIO_WIN32_H
#include "ssa/coop_audio_device.h"
typedef struct SsaCoopWin32Audio SsaCoopWin32Audio;
/* Private owner-thread output. No callbacks/worker enter the game. The session
 * must have PCM attached; caller opts into desired original/authored consumers.
 * Open starts no playback. gain0 mutes only this output for device validation. */
int ssa_coop_win32_audio_open(SsaCoopWin32Audio **,SsaCoopSession *,unsigned gain);
int ssa_coop_win32_audio_open_buffered(SsaCoopWin32Audio **,SsaCoopSession *,unsigned gain,unsigned buffers);
int ssa_coop_win32_audio_pump(SsaCoopWin32Audio *,SsaCoopSession *,uint32_t,uint32_t);
int ssa_coop_win32_audio_gain(SsaCoopWin32Audio *,unsigned);
int ssa_coop_win32_audio_suspend(SsaCoopWin32Audio *);
int ssa_coop_win32_audio_info(const SsaCoopWin32Audio *,SsaCoopAudioDeviceInfo *,unsigned *native_error);
/* Close before the session. Failure retains the handle and driver buffers for
 * retry; never free a buffer still owned by waveOut. Does not detach session PCM. */
int ssa_coop_win32_audio_close(SsaCoopWin32Audio **);
#endif
