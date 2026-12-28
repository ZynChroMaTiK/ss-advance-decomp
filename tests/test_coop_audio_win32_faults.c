#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ssa/coop_session.h"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"waveOut fault line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
struct SsaCoopSession {unsigned suspended;uint64_t frames;};
int ssa_coop_session_info(const SsaCoopSession *s,SsaCoopSessionInfo *out){if(!s)return -1;memset(out,0,sizeof *out);out->generation=1;return 1;}
int ssa_coop_session_music_info(const SsaCoopSession *s,SsaCoopMusicInfo *out){if(!s)return -1;memset(out,0,sizeof *out);out->generation=1;out->enabled=1;out->sample_rate=48000;out->frames=s->frames;out->suspended=s->suspended;return 1;}
int ssa_coop_session_music_render(SsaCoopSession *s,uint32_t gen,uint32_t tick,int16_t *out,size_t frames){CHECK(gen==1 && !tick && !s->suspended);for(size_t i=0;i<2*frames;++i)out[i]=1234;s->frames+=frames;return 1;}
static struct {unsigned fault,unprepare_calls,closed;WAVEHDR *headers[12];unsigned count;} model;
static MMRESULT WINAPI test_open(LPHWAVEOUT out,UINT id,LPCWAVEFORMATEX f,DWORD_PTR callback,DWORD_PTR instance,DWORD flags){
    CHECK(id==WAVE_MAPPER && f->nChannels==2 && f->nSamplesPerSec==48000 && f->wBitsPerSample==16 && f->nBlockAlign==4 && !callback && !instance && flags==CALLBACK_NULL);
    if(model.fault==1)return MMSYSERR_ERROR;*out=(HWAVEOUT)&model;return MMSYSERR_NOERROR;
}
static MMRESULT WINAPI test_prepare(HWAVEOUT d,LPWAVEHDR h,UINT size){CHECK(d==(HWAVEOUT)&model && size==sizeof *h);
    if(model.fault==2)return MMSYSERR_ERROR;CHECK(model.count<12);model.headers[model.count++]=h;h->dwFlags|=WHDR_PREPARED;return 0;}
static MMRESULT WINAPI test_write(HWAVEOUT d,LPWAVEHDR h,UINT size){CHECK(d==(HWAVEOUT)&model && size==sizeof *h && (h->dwFlags&WHDR_PREPARED) && h->lpData && h->dwBufferLength==1920);
    CHECK(((const int16_t *)h->lpData)[0]==1234);h->dwFlags|=WHDR_INQUEUE;h->dwFlags&=~WHDR_DONE;return model.fault==3?MMSYSERR_ERROR:0;}
static MMRESULT WINAPI test_reset(HWAVEOUT d){CHECK(d==(HWAVEOUT)&model);if(model.fault==4)return MMSYSERR_ERROR;
    for(unsigned i=0;i<model.count;++i){model.headers[i]->dwFlags&=~WHDR_INQUEUE;model.headers[i]->dwFlags|=WHDR_DONE;}return 0;}
static MMRESULT WINAPI test_unprepare(HWAVEOUT d,LPWAVEHDR h,UINT size){CHECK(d==(HWAVEOUT)&model && size==sizeof *h && !(h->dwFlags&WHDR_INQUEUE) && (h->dwFlags&WHDR_PREPARED));
    CHECK(((const int16_t *)h->lpData)[0]==1234);++model.unprepare_calls;if(model.fault==5 && model.unprepare_calls==2)return MMSYSERR_ERROR;
    h->dwFlags&=~WHDR_PREPARED;return 0;}
static MMRESULT WINAPI test_close(HWAVEOUT d){CHECK(d==(HWAVEOUT)&model);for(unsigned i=0;i<model.count;++i)CHECK(!(model.headers[i]->dwFlags&(WHDR_PREPARED|WHDR_INQUEUE)));
    if(model.fault==6)return MMSYSERR_ERROR;++model.closed;return 0;}
#define waveOutOpen test_open
#define waveOutPrepareHeader test_prepare
#define waveOutWrite test_write
#define waveOutReset test_reset
#define waveOutUnprepareHeader test_unprepare
#define waveOutClose test_close
/* Actual Windows adapter, with only WinMM entry points substituted. */
#include "../platform/win32/coop_audio_win32.c"
int main(void){
    for(unsigned buffers=3;buffers<=12;buffers+=9)for(unsigned fault=1;fault<=6;++fault){memset(&model,0,sizeof model);SsaCoopSession s={0};SsaCoopWin32Audio *a=NULL;model.fault=fault;
        if(fault==1){CHECK(ssa_coop_win32_audio_open(&a,&s,100)==-1 && !a && !model.closed);continue;}
        CHECK(ssa_coop_win32_audio_open_buffered(&a,&s,100,buffers)==1);
        if(fault<=3)CHECK(ssa_coop_win32_audio_pump(a,&s,1,0)==-1);
        else{CHECK(ssa_coop_win32_audio_pump(a,&s,1,0)==1);if(fault==4){s.suspended=1;CHECK(ssa_coop_win32_audio_pump(a,&s,1,0)==-1);}}
        if(fault>=4){SsaCoopWin32Audio *same=a;CHECK(ssa_coop_win32_audio_close(&a)==-1 && a==same && !model.closed);
            SsaCoopAudioDeviceInfo info;unsigned error;CHECK(ssa_coop_win32_audio_info(a,&info,&error)==1 && info.error && error);
            for(unsigned i=0;i<model.count;++i)CHECK(((const int16_t *)model.headers[i]->lpData)[0]==1234);
        }
        model.fault=0;CHECK(ssa_coop_win32_audio_close(&a)==1 && !a && model.closed==1);
    }
    puts("PASS waveOut adapter faults: open, prepare, write, reset, partial unprepare and close; failed close retains driver headers and PCM until retry");return 0;
}
