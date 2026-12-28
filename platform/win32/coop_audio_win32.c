#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <stdlib.h>
#include "coop_audio_win32.h"
struct SsaCoopWin32Audio {
    SsaCoopAudioDevice *output;HWAVEOUT device;WAVEHDR headers[SSA_COOP_AUDIO_BUFFER_LIMIT];
    unsigned prepared[SSA_COOP_AUDIO_BUFFER_LIMIT],error;DWORD thread;
};
static int native_result(SsaCoopWin32Audio *a,MMRESULT r){if(r==MMSYSERR_NOERROR)return 1;a->error=r;return -1;}
static int ready(void *v,unsigned slot){SsaCoopWin32Audio *a=v;return (a->headers[slot].dwFlags&WHDR_DONE)!=0;}
static int write_pcm(void *v,unsigned slot,const int16_t *pcm,unsigned frames){
    SsaCoopWin32Audio *a=v;WAVEHDR *h=&a->headers[slot];
    if(!a->prepared[slot]){
        h->lpData=(LPSTR)pcm;h->dwBufferLength=(DWORD)(frames*2*sizeof(*pcm));
        if(native_result(a,waveOutPrepareHeader(a->device,h,sizeof *h))!=1)return -1;
        a->prepared[slot]=1;
    }
    return native_result(a,waveOutWrite(a->device,h,sizeof *h));
}
static int reset_device(void *v){SsaCoopWin32Audio *a=v;return a->device?native_result(a,waveOutReset(a->device)):1;}
static int close_device(void *v){SsaCoopWin32Audio *a=v;
    if(!a->device)return 1;
    if(reset_device(a)!=1)return -1;
    for(unsigned i=0;i<SSA_COOP_AUDIO_BUFFER_LIMIT;++i)if(a->prepared[i]){
        if(native_result(a,waveOutUnprepareHeader(a->device,&a->headers[i],sizeof a->headers[i]))!=1)return -1;
        a->prepared[i]=0;
    }
    if(native_result(a,waveOutClose(a->device))!=1)return -1;
    a->device=NULL;return 1;
}
int ssa_coop_win32_audio_open_buffered(SsaCoopWin32Audio **out,SsaCoopSession *s,unsigned gain,unsigned buffers){
    SsaCoopWin32Audio *a;SsaCoopAudioDeviceInfo info;WAVEFORMATEX f={0};
    if(!out || *out)return -1;
    a=calloc(1,sizeof *a);if(!a)return -1;
    SsaCoopAudioSink sink={a,ready,write_pcm,reset_device,close_device};
    if(ssa_coop_audio_device_open_buffered(&a->output,s,&sink,gain,buffers)!=1){free(a);return -1;}
    (void)ssa_coop_audio_device_info(a->output,&info);
    f.wFormatTag=WAVE_FORMAT_PCM;f.nChannels=2;f.nSamplesPerSec=info.rate;f.wBitsPerSample=16;
    f.nBlockAlign=4;f.nAvgBytesPerSec=info.rate*4;
    if(waveOutOpen(&a->device,WAVE_MAPPER,&f,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){
        a->device=NULL;(void)ssa_coop_audio_device_close(&a->output);free(a);return -1;
    }
    a->thread=GetCurrentThreadId();*out=a;return 1;
}
int ssa_coop_win32_audio_open(SsaCoopWin32Audio **out,SsaCoopSession *s,unsigned gain){
    return ssa_coop_win32_audio_open_buffered(out,s,gain,SSA_COOP_AUDIO_BUFFERS);
}
int ssa_coop_win32_audio_pump(SsaCoopWin32Audio *a,SsaCoopSession *s,uint32_t generation,uint32_t tick){
    return a && a->thread==GetCurrentThreadId()?ssa_coop_audio_device_pump(a->output,s,generation,tick):-1;
}
int ssa_coop_win32_audio_suspend(SsaCoopWin32Audio *a){
    return a && a->thread==GetCurrentThreadId()?ssa_coop_audio_device_suspend(a->output):-1;
}
int ssa_coop_win32_audio_gain(SsaCoopWin32Audio *a,unsigned gain){
    return a && a->thread==GetCurrentThreadId()?ssa_coop_audio_device_gain(a->output,gain):-1;
}
int ssa_coop_win32_audio_info(const SsaCoopWin32Audio *a,SsaCoopAudioDeviceInfo *out,unsigned *error){
    if(!a || a->thread!=GetCurrentThreadId() || !out || !error)return -1;
    if(ssa_coop_audio_device_info(a->output,out)!=1)return -1;
    *error=a->error;return 1;
}
int ssa_coop_win32_audio_close(SsaCoopWin32Audio **handle){SsaCoopWin32Audio *a;
    if(!handle)return -1;if(!(a=*handle))return 1;
    if(a->thread!=GetCurrentThreadId() || ssa_coop_audio_device_close(&a->output)!=1)return -1;
    free(a);*handle=NULL;return 1;
}
