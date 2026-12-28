#ifndef SSA_COOP_AUDIO_DEVICE_H
#define SSA_COOP_AUDIO_DEVICE_H
#include "ssa/coop_session.h"

/* Private serialized PCM output adapter, not a launch mode. The caller owns the
 * session and its already attached music/SFX consumers. Close this adapter before
 * closing/replacing the session. No worker or device callback touches the session.
 * All calls, session mutations and PCM reads must be serialized on the owner
 * thread. While attached, this adapter is the exclusive music_render reader.
 * Pump regularly (normally once per display frame); no simulation tick is run. */
typedef struct SsaCoopAudioDevice SsaCoopAudioDevice;
enum {SSA_COOP_AUDIO_BUFFERS=3,SSA_COOP_AUDIO_BUFFER_LIMIT=12,SSA_COOP_AUDIO_BLOCK_MAX=480};
enum {SSA_COOP_AUDIO_OK=0,SSA_COOP_AUDIO_READY_ERROR=1,SSA_COOP_AUDIO_WRITE_ERROR=2,
      SSA_COOP_AUDIO_RESET_ERROR=3,SSA_COOP_AUDIO_RENDER_ERROR=4,
      SSA_COOP_AUDIO_FORMAT_ERROR=5,SSA_COOP_AUDIO_READER_ERROR=6};
/* Trusted sink callbacks must not reenter the session. ready:0 busy,1 returned,
 * -1 failure. Other operations return1 on success. write borrows immutable PCM
 * until ready/reset/close. Successful reset returns ALL buffers. Successful close
 * releases ALL buffers and sink resources. Failed close must retain resources so
 * it can be retried; the adapter retains its PCM memory until close succeeds. */
typedef struct SsaCoopAudioSink {
    void *context;
    int (*ready)(void *,unsigned);
    int (*write)(void *,unsigned,const int16_t *,unsigned);
    int (*reset)(void *);
    int (*close)(void *);
} SsaCoopAudioSink;
typedef struct SsaCoopAudioDeviceInfo {
    unsigned rate,block_frames,gain,suspended,error,queued,peak,buffers;
    uint32_t generation,tick;
    uint64_t frames,submitted,recycled,resets;
} SsaCoopAudioDeviceInfo;
/* Open publishes no audio and does not take sink ownership on failure. Supported
 * output rates:8000/44100/48000Hz, stereo signed16, three10ms blocks. gain0..100
 * scales output only (0 is a local mute, never a system-volume change). */
int ssa_coop_audio_device_open(SsaCoopAudioDevice **,SsaCoopSession *,const SsaCoopAudioSink *,unsigned gain);
/* Same ownership/format rules, with 3..12 ten-ms buffers. The interactive
 * frontend uses 120ms to cover rendering and short verification stalls. */
int ssa_coop_audio_device_open_buffered(SsaCoopAudioDevice **,SsaCoopSession *,const SsaCoopAudioSink *,unsigned gain,unsigned buffers);
/* Exact current generation/tick required. Invalid/stale calls change nothing.
 * 1:active pump,0:suspended,-1:rejected or device error. Pause, fatal/error,
 * completion and PCM detach flush queued output and freeze decoding. Retry,
 * advance, respawn/rule generation changes and same-rate reattachment flush old
 * output before refilling. Cancellation without an epoch change retains output.
 * Rate changes require close/reopen. External PCM consumption latches an error.
 * Every flush discards up to the configured count of decoded10ms buffers; transport is not
 * rewound. Hardware latency is not measured here. Sink/render failure flushes
 * best-effort and latches this adapter only. Gameplay/consumer flags are untouched. */
int ssa_coop_audio_device_pump(SsaCoopAudioDevice *,SsaCoopSession *,uint32_t generation,uint32_t tick);
/* Flush even if the session is still active, e.g. a network exit or failure.
 * Does not read the session. The next active pump resumes at its PCM cursor. */
int ssa_coop_audio_device_suspend(SsaCoopAudioDevice *);
int ssa_coop_audio_device_gain(SsaCoopAudioDevice *,unsigned);
int ssa_coop_audio_device_info(const SsaCoopAudioDevice *,SsaCoopAudioDeviceInfo *);
/* Idempotent. Failed close returns-1 and keeps *handle alive for a retry. */
int ssa_coop_audio_device_close(SsaCoopAudioDevice **);
#endif
