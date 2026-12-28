#include "ssa/coop_audio_device.h"
#include <stdlib.h>
#include <string.h>
struct SsaCoopAudioDevice {
    SsaCoopSession *owner;SsaCoopAudioSink sink;SsaCoopAudioDeviceInfo info;
    unsigned busy,enabled,queued[SSA_COOP_AUDIO_BUFFER_LIMIT];
    int16_t pcm[SSA_COOP_AUDIO_BUFFER_LIMIT][2*SSA_COOP_AUDIO_BLOCK_MAX];
};
static int reset(SsaCoopAudioDevice *d){
    if(d->sink.reset(d->sink.context)!=1)return 0;
    memset(d->queued,0,sizeof d->queued);d->info.queued=0;++d->info.resets;return 1;
}
static int failure(SsaCoopAudioDevice *d,unsigned error){
    d->info.error=error;d->info.suspended=1;(void)reset(d);d->busy=0;return -1;
}
int ssa_coop_audio_device_open_buffered(SsaCoopAudioDevice **out,SsaCoopSession *s,const SsaCoopAudioSink *sink,unsigned gain,unsigned buffers){
    SsaCoopSessionInfo session;SsaCoopMusicInfo music;SsaCoopAudioDevice *d;
    if(!out || *out || !sink || !sink->ready || !sink->write || !sink->reset || !sink->close || gain>100 ||
       buffers<SSA_COOP_AUDIO_BUFFERS || buffers>SSA_COOP_AUDIO_BUFFER_LIMIT ||
       ssa_coop_session_info(s,&session)!=1 || ssa_coop_session_music_info(s,&music)!=1 || !music.enabled ||
       (music.sample_rate!=8000 && music.sample_rate!=44100 && music.sample_rate!=48000) ||
       session.generation!=music.generation || session.tick!=music.tick)return -1;
    d=calloc(1,sizeof *d);if(!d)return -1;
    d->owner=s;d->sink=*sink;d->enabled=1;
    d->info.rate=music.sample_rate;d->info.block_frames=music.sample_rate/100;d->info.gain=gain;
    d->info.buffers=buffers;
    d->info.generation=session.generation;d->info.tick=session.tick;d->info.frames=music.frames;
    d->info.suspended=music.suspended;*out=d;return 1;
}
int ssa_coop_audio_device_open(SsaCoopAudioDevice **out,SsaCoopSession *s,const SsaCoopAudioSink *sink,unsigned gain){
    return ssa_coop_audio_device_open_buffered(out,s,sink,gain,SSA_COOP_AUDIO_BUFFERS);
}
int ssa_coop_audio_device_pump(SsaCoopAudioDevice *d,SsaCoopSession *s,uint32_t generation,uint32_t tick){
    SsaCoopSessionInfo session;SsaCoopMusicInfo music;
    if(!d || d->busy || d->info.error || s!=d->owner ||
       ssa_coop_session_info(s,&session)!=1 || ssa_coop_session_music_info(s,&music)!=1 ||
       generation!=session.generation || tick!=session.tick || generation!=music.generation || tick!=music.tick)return -1;
    d->busy=1;
    if(music.enabled && music.sample_rate!=d->info.rate)return failure(d,SSA_COOP_AUDIO_FORMAT_ERROR);
    /* Session mutations either retain the PCM cursor or replace the mixer at0.
     * A pause/generation change must not hide consumption by a second reader. */
    if(music.enabled && music.frames!=d->info.frames && music.frames!=0)return failure(d,SSA_COOP_AUDIO_READER_ERROR);
    if(!music.enabled || music.suspended){
        if(d->info.queued && !reset(d))return failure(d,SSA_COOP_AUDIO_RESET_ERROR);
        d->info.suspended=1;
    }else{
        unsigned changed=d->info.suspended || !d->enabled || generation!=d->info.generation || music.frames<d->info.frames;
        if(changed && d->info.queued && !reset(d))return failure(d,SSA_COOP_AUDIO_RESET_ERROR);
        d->info.suspended=0;
    }
    d->info.generation=generation;d->info.tick=tick;d->info.frames=music.frames;d->enabled=music.enabled;
    if(d->info.suspended){d->busy=0;return 0;}
    for(unsigned i=0;i<d->info.buffers;++i){
        if(d->queued[i]){int ready=d->sink.ready(d->sink.context,i);
            if(ready<0 || ready>1)return failure(d,SSA_COOP_AUDIO_READY_ERROR);
            if(!ready)continue;
            d->queued[i]=0;--d->info.queued;++d->info.recycled;
        }
        if(ssa_coop_session_music_render(s,generation,tick,d->pcm[i],d->info.block_frames)!=1)return failure(d,SSA_COOP_AUDIO_RENDER_ERROR);
        d->info.frames+=d->info.block_frames;
        for(unsigned j=0;j<2*d->info.block_frames;++j){int sample=d->pcm[i][j];unsigned peak=(unsigned)(sample<0?-sample:sample);
            if(peak>d->info.peak)d->info.peak=peak;
            d->pcm[i][j]=(int16_t)(sample*(int)d->info.gain/100);
        }
        if(d->sink.write(d->sink.context,i,d->pcm[i],d->info.block_frames)!=1)return failure(d,SSA_COOP_AUDIO_WRITE_ERROR);
        d->queued[i]=1;++d->info.queued;++d->info.submitted;
    }
    d->busy=0;return 1;
}
int ssa_coop_audio_device_suspend(SsaCoopAudioDevice *d){
    if(!d || d->busy)return -1;
    d->busy=1;
    d->info.suspended=1;
    if(d->info.queued && !reset(d))return failure(d,SSA_COOP_AUDIO_RESET_ERROR);
    d->busy=0;
    return d->info.error?-1:1;
}
int ssa_coop_audio_device_gain(SsaCoopAudioDevice *d,unsigned gain){
    if(!d || d->busy || d->info.error || gain>100)return -1;
    if(gain==d->info.gain)return 1;
    d->busy=1;
    if(d->info.queued && !reset(d))return failure(d,SSA_COOP_AUDIO_RESET_ERROR);
    d->info.gain=gain;d->busy=0;return 1;
}
int ssa_coop_audio_device_info(const SsaCoopAudioDevice *d,SsaCoopAudioDeviceInfo *out){
    if(!d || !out)return -1;
    *out=d->info;return 1;
}
int ssa_coop_audio_device_close(SsaCoopAudioDevice **handle){
    SsaCoopAudioDevice *d;if(!handle)return -1;if(!(d=*handle))return 1;if(d->busy)return -1;
    d->busy=1;
    if(d->sink.close(d->sink.context)!=1){d->info.error=SSA_COOP_AUDIO_RESET_ERROR;d->info.suspended=1;d->busy=0;return -1;}
    free(d);*handle=NULL;return 1;
}
