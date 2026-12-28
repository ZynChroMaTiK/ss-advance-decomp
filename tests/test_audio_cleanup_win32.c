/* Real adapter, mixer, worker and Windows events; only driver/OS failure
 * boundaries are substituted. No real audio output in this fixture. */
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _CRT_SECURE_NO_WARNINGS
#include "../platform/win32/audio_win32.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static volatile LONG checks;static unsigned cases;
#define CHECK(x) do{InterlockedIncrement(&checks);if(!(x)){fprintf(stderr,"audio cleanup line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static struct {
    unsigned open_fail,prepare_fail,write_fail,reset_fail,unprepare_fail,close_fail;
    unsigned midi_init_fail,midi_reset_fail,midi_close_fail,event_fail,thread_fail,signal_fail,wait_fail;
    unsigned prepared,writes,resets,unprepares[3],closes,midi_closes,events,workers;
    HANDLE callback;SsaWin32Audio *audio;
    HANDLE close_handle_fail;
} driver;
static UINT WINAPI fake_midi_count(void){return 1;}
static MMRESULT WINAPI fake_midi_caps(UINT_PTR id,LPMIDIOUTCAPSW caps,UINT size){
    CHECK(!id && size==sizeof *caps);memset(caps,0,size);wcscpy(caps->szPname,L"Microsoft GS Wavetable Synth");return 0;
}
static MMRESULT WINAPI fake_midi_open(LPHMIDIOUT out,UINT id,DWORD_PTR cb,DWORD_PTR instance,DWORD flags){
    CHECK(!id && !cb && !instance && flags==CALLBACK_NULL);*out=(HMIDIOUT)&driver.midi_closes;return 0;
}
static MMRESULT WINAPI fake_midi_send(HMIDIOUT out,DWORD message){
    (void)message;CHECK(out==(HMIDIOUT)&driver.midi_closes);return driver.midi_init_fail?MMSYSERR_ERROR:0;
}
static MMRESULT WINAPI fake_midi_reset(HMIDIOUT out){
    CHECK(out==(HMIDIOUT)&driver.midi_closes);return driver.midi_reset_fail?MMSYSERR_ERROR:0;
}
static MMRESULT WINAPI fake_midi_close(HMIDIOUT out){
    CHECK(out==(HMIDIOUT)&driver.midi_closes);if(driver.midi_close_fail)return MMSYSERR_ERROR;
    ++driver.midi_closes;return 0;
}
#define midiOutGetNumDevs fake_midi_count
#define midiOutGetDevCapsW fake_midi_caps
#define midiOutOpen fake_midi_open
#define midiOutShortMsg fake_midi_send
#define midiOutReset fake_midi_reset
#define midiOutClose fake_midi_close
#define release midi_release
#include "../platform/win32/midi_win32.c"
#undef release
#undef midiOutGetNumDevs
#undef midiOutGetDevCapsW
#undef midiOutOpen
#undef midiOutShortMsg
#undef midiOutReset
#undef midiOutClose
static MMRESULT WINAPI fake_open(LPHWAVEOUT out,UINT id,LPCWAVEFORMATEX f,DWORD_PTR cb,DWORD_PTR instance,DWORD flags){
    CHECK(id==WAVE_MAPPER && f->nSamplesPerSec==48000 && f->nChannels==2 && f->wBitsPerSample==16);
    CHECK(cb && !instance && flags==CALLBACK_EVENT);driver.callback=(HANDLE)cb;
    if(driver.open_fail)return MMSYSERR_NODRIVER;*out=(HWAVEOUT)&driver;return 0;
}
static unsigned header_index(LPWAVEHDR h){
    for(unsigned i=0;i<3;++i)if(h==&driver.audio->headers[i])return i;
    CHECK(0);return 0;
}
static MMRESULT WINAPI fake_prepare(HWAVEOUT out,LPWAVEHDR h,UINT size){
    unsigned i=header_index(h);CHECK(out==(HWAVEOUT)&driver && size==sizeof *h && !h->dwFlags);
    CHECK(h->lpData==(LPSTR)driver.audio->pcm[i] && h->dwBufferLength==sizeof driver.audio->pcm[i]);
    if(driver.prepare_fail==i+1)return MMSYSERR_NOMEM;
    h->dwFlags=WHDR_PREPARED;++driver.prepared;return 0;
}
static MMRESULT WINAPI fake_write(HWAVEOUT out,LPWAVEHDR h,UINT size){
    CHECK(out==(HWAVEOUT)&driver && size==sizeof *h && (h->dwFlags&WHDR_PREPARED) && !driver.audio->closing);
    ++driver.writes;if(driver.write_fail==driver.writes)return MMSYSERR_ERROR;
    h->dwFlags=(h->dwFlags&~WHDR_DONE)|WHDR_INQUEUE;return 0;
}
static MMRESULT WINAPI fake_reset(HWAVEOUT out){
    CHECK(out==(HWAVEOUT)&driver && driver.callback && SetEvent(driver.callback));++driver.resets;
    if(driver.reset_fail)return MMSYSERR_NOTSUPPORTED;
    for(unsigned i=0;i<3;++i)if(driver.audio->prepared[i]){
        driver.audio->headers[i].dwFlags&=~WHDR_INQUEUE;driver.audio->headers[i].dwFlags|=WHDR_DONE;
    }return 0;
}
static MMRESULT WINAPI fake_unprepare(HWAVEOUT out,LPWAVEHDR h,UINT size){
    unsigned i=header_index(h);CHECK(out==(HWAVEOUT)&driver && size==sizeof *h && (h->dwFlags&WHDR_PREPARED));
    CHECK(!(h->dwFlags&WHDR_INQUEUE));++driver.unprepares[i];
    if(driver.unprepare_fail==i+1)return WAVERR_STILLPLAYING;
    h->dwFlags&=~WHDR_PREPARED;return 0;
}
static MMRESULT WINAPI fake_close(HWAVEOUT out){
    CHECK(out==(HWAVEOUT)&driver && SetEvent(driver.callback));
    for(unsigned i=0;i<3;++i)CHECK(!(driver.audio->headers[i].dwFlags&(WHDR_PREPARED|WHDR_INQUEUE)));
    if(driver.close_fail)return MMSYSERR_ERROR;++driver.closes;return 0;
}
static HANDLE WINAPI fake_event(LPSECURITY_ATTRIBUTES sa,BOOL manual,BOOL initial,LPCWSTR name){
    if(++driver.events==driver.event_fail)return NULL;return CreateEventW(sa,manual,initial,name);
}
static HANDLE WINAPI fake_thread(LPSECURITY_ATTRIBUTES sa,SIZE_T stack,LPTHREAD_START_ROUTINE start,LPVOID context,DWORD flags,LPDWORD id){
    if(driver.thread_fail)return NULL;++driver.workers;return CreateThread(sa,stack,start,context,flags,id);
}
static BOOL WINAPI fake_signal(HANDLE event){
    if(driver.signal_fail && event==driver.audio->stop_event)return FALSE;return SetEvent(event);
}
static DWORD WINAPI fake_wait(HANDLE handle,DWORD timeout){
    if(driver.wait_fail && handle==driver.audio->thread)return WAIT_FAILED;return WaitForSingleObject(handle,timeout);
}
static BOOL WINAPI fake_close_handle(HANDLE handle){
    if(handle==driver.close_handle_fail)return FALSE;return CloseHandle(handle);
}
#define waveOutOpen fake_open
#define waveOutPrepareHeader fake_prepare
#define waveOutWrite fake_write
#define waveOutReset fake_reset
#define waveOutUnprepareHeader fake_unprepare
#define waveOutClose fake_close
#define CreateEventW fake_event
#define CreateThread fake_thread
#define SetEvent fake_signal
#define WaitForSingleObject fake_wait
#define CloseHandle fake_close_handle
#include "../platform/win32/audio_win32.c"
#undef waveOutOpen
#undef waveOutPrepareHeader
#undef waveOutWrite
#undef waveOutReset
#undef waveOutUnprepareHeader
#undef waveOutClose
#undef CreateEventW
#undef CreateThread
#undef SetEvent
#undef WaitForSingleObject
#undef CloseHandle
static void *read_file(const char *path,size_t *size){
    FILE *f=fopen(path,"rb");long n;void *p;CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);
    *size=(size_t)n;p=malloc(*size);CHECK(p && fread(p,1,*size,f)==*size);fclose(f);return p;
}
static void clear_faults(void){
    driver.open_fail=driver.prepare_fail=driver.write_fail=driver.reset_fail=driver.unprepare_fail=driver.close_fail=0;
    driver.midi_init_fail=driver.midi_reset_fail=driver.midi_close_fail=0;
    driver.event_fail=driver.thread_fail=driver.signal_fail=driver.wait_fail=0;
    driver.close_handle_fail=NULL;
}
static DWORD WINAPI foreign_close(void *context){
    SsaWin32Audio *a=context;CHECK(!ssa_win32_audio_close(a) && !ssa_win32_audio_quiesce(a));return 0;
}
static void inert(SsaWin32Audio *a){
    SsaAudio *snapshot=malloc(sizeof *snapshot);unsigned writes=driver.writes;SsaSettings settings=SSA_SETTINGS_DEFAULT;
    CHECK(snapshot && a->closing && !ssa_win32_audio_active(a));memcpy(snapshot,&a->mixer,sizeof *snapshot);
    CHECK(!ssa_win32_audio_pump(a));CHECK(!ssa_win32_audio_restart(a,0));CHECK(!ssa_win32_audio_begin_level(a,0));
    CHECK(!ssa_win32_audio_begin_story(a,0));CHECK(!ssa_win32_audio_screen(a,0,8));
    CHECK(ssa_win32_audio_settings(a,&settings));CHECK(!ssa_win32_audio_position(a));
    ssa_win32_audio_play(a,1);ssa_win32_audio_stop(a,1);ssa_win32_audio_play_at(a,1,NULL);
    ssa_win32_audio_listen(a,NULL);ssa_win32_audio_move(a,1,NULL);ssa_win32_audio_music(a,8,0);
    ssa_win32_audio_source(a,SSA_AUDIO_SOURCE_STOP,1,1,NULL);ssa_win32_audio_toggle_mute(a);
    ssa_win32_audio_map_skip(a);ssa_win32_audio_menu_command(a,8,0,1);ssa_win32_audio_fade(a,5);
    ssa_win32_audio_end_custom_music(a);ssa_win32_audio_stop_custom_sound(a,1);
    CHECK(ssa_win32_audio_custom_music(a,NULL,0,65536,0,0));CHECK(ssa_win32_audio_original_music(a,NULL));
    CHECK(ssa_win32_audio_prepare_event_music(a,NULL));CHECK(ssa_win32_audio_event_music(a,0));
    CHECK(ssa_win32_audio_original_sounds(a,NULL));CHECK(ssa_win32_audio_campaign_sounds(a,NULL));
    CHECK(ssa_win32_audio_custom_sound(a,0,1,NULL,0));
    CHECK(!ssa_win32_audio_load_soundfont(a,L"soundfonts/SC-55.sf2"));CHECK(!ssa_win32_audio_load_xm_style(a,L"music/xm"));
    CHECK(!memcmp(snapshot,&a->mixer,sizeof *snapshot) && driver.writes==writes);free(snapshot);
    SsaWin32AudioStatus status=ssa_win32_audio_status(a);
    CHECK(status.closing && !status.music_active && !status.midi_available && !status.soundfont_available);
}
static void released(SsaWin32Audio *a){
    CHECK(!a->device && !a->thread && !a->stop_event && !a->buffer_event && !a->synchronized && !a->midi);
    CHECK(!a->mixer.loaded && !a->owner_thread && !a->close_error && !a->xm && !a->soundfont_path);
    for(unsigned i=0;i<3;++i)CHECK(!a->prepared[i] && !a->queued[i]);
    CHECK(ssa_win32_audio_close(a));++cases;
}
int main(int argc,char **argv){
    size_t rom_size,xm_size;CHECK(argc==3);void *rom=read_file(argv[1],&rom_size),*xm=read_file(argv[2],&xm_size);
    SsaWin32Audio *a=calloc(1,sizeof *a);CHECK(a && ssa_win32_audio_close(NULL));
    /* Normal open, live worker, wrong-thread close, each shutdown boundary,
     * repeated failures, exact retained buffers, successful retry and reopen. */
    for(unsigned fault=0;fault<10;++fault){
        memset(&driver,0,sizeof driver);driver.audio=a;CHECK(ssa_win32_audio_open(a,rom,rom_size,0,1,0));
        CHECK(driver.workers==1 && driver.writes==3 && ssa_win32_audio_active(a));
        HANDLE thread=CreateThread(NULL,0,foreign_close,a,0,NULL);CHECK(thread && WaitForSingleObject(thread,5000)==WAIT_OBJECT_0);CloseHandle(thread);
        CHECK(!a->closing && a->device && !a->close_error);
        CHECK(ssa_win32_audio_custom_music(a,xm,xm_size,65536,1,1));a->soundfont_path=_wcsdup(L"retained-path");CHECK(a->soundfont_path);
        SsaXm *saved=a->xm;HANDLE callback=a->buffer_event;int16_t pcm[3][SSA_AUDIO_BLOCK*2];memcpy(pcm,a->pcm,sizeof pcm);
        if(fault==1)driver.reset_fail=1;
        if(fault>=2 && fault<=4)driver.unprepare_fail=fault-1;
        if(fault==5)driver.close_fail=1;
        if(fault==6)driver.midi_reset_fail=1;
        if(fault==7)driver.midi_close_fail=1;
        if(fault==8)driver.signal_fail=1;
        if(fault==9)driver.wait_fail=1;
        if(fault){
            for(unsigned attempt=0;attempt<3;++attempt){
                CHECK(!ssa_win32_audio_close(a));CHECK(a->xm==saved && a->soundfont_path && a->mixer.loaded && a->owner_thread==GetCurrentThreadId());
                CHECK(a->buffer_event==callback && SetEvent(callback) && a->synchronized && a->close_error && a->thread && a->stop_event);
                CHECK(!memcmp(pcm,a->pcm,sizeof pcm));CHECK(!ssa_win32_audio_open(a,rom,rom_size,0,1,0));inert(a);
                if(fault==1 || fault>=8)for(unsigned i=0;i<3;++i)CHECK(a->prepared[i] && a->queued[i] && !driver.unprepares[i]);
                if(fault>=2 && fault<=4)for(unsigned i=0;i<3;++i){
                    CHECK(a->prepared[i]==(unsigned)(i>=fault-2));if(i<fault-2)CHECK(driver.unprepares[i]==1);
                }
                if(fault>=5 && fault<=7)for(unsigned i=0;i<3;++i)CHECK(!a->prepared[i] && driver.unprepares[i]==1);
            }
        }
        clear_faults();CHECK(ssa_win32_audio_close(a));released(a);CHECK(driver.closes==1 && driver.midi_closes==1);
        DWORD flags;CHECK(!GetHandleInformation(callback,&flags));
    }
    /* Startup rollback fails too: every partial prepare/write, event/thread
     * allocation, and original-error retention while close has its own error. */
    for(unsigned start=0;start<10;++start)for(unsigned cleanup=0;cleanup<3;++cleanup){
        memset(&driver,0,sizeof driver);driver.audio=a;
        if(start==0)driver.open_fail=1;
        if(start>=1 && start<=3)driver.prepare_fail=start;
        if(start>=4 && start<=6)driver.write_fail=start-3;
        if(start==7)driver.event_fail=1;
        if(start==8)driver.event_fail=2;
        if(start==9)driver.thread_fail=1;
        if(cleanup==1)driver.reset_fail=1;
        if(cleanup==2)driver.close_fail=1;
        CHECK(!ssa_win32_audio_open(a,rom,rom_size,0,1,0));unsigned error=a->last_error;CHECK(error);
        if(cleanup && start!=0 && start!=7){CHECK(a->device && a->owner_thread && a->close_error && a->buffer_event);inert(a);}
        clear_faults();CHECK(ssa_win32_audio_close(a));CHECK(a->last_error==error);released(a);
    }
    /* Failed MIDI initialization returns ownership while disabling selection. */
    memset(&driver,0,sizeof driver);driver.audio=a;driver.midi_init_fail=1;
    CHECK(ssa_win32_audio_open(a,rom,rom_size,0,1,0));CHECK(a->midi && a->midi->error && !ssa_win32_audio_status(a).midi_available);
    driver.midi_close_fail=1;CHECK(!ssa_win32_audio_close(a) && a->midi && a->mixer.loaded);
    clear_faults();CHECK(ssa_win32_audio_close(a));released(a);
    for(unsigned slot=0;slot<3;++slot){
        memset(&driver,0,sizeof driver);driver.audio=a;CHECK(ssa_win32_audio_open(a,rom,rom_size,0,1,0));
        driver.close_handle_fail=slot==0?a->thread:slot==1?a->stop_event:a->buffer_event;
        HANDLE retained=driver.close_handle_fail;
        for(unsigned attempt=0;attempt<2;++attempt){
            CHECK(!ssa_win32_audio_close(a) && a->mixer.loaded && a->synchronized && a->owner_thread && a->close_error);
            CHECK(!a->device && !a->midi && driver.closes==1 && driver.midi_closes==1);
            CHECK((slot==0?a->thread:slot==1?a->stop_event:a->buffer_event)==retained);inert(a);
        }
        clear_faults();CHECK(ssa_win32_audio_close(a));released(a);
        DWORD flags;CHECK(!GetHandleInformation(retained,&flags));
    }
    free(a);free(xm);free(rom);
    printf("{\"result\":\"pass\",\"cases\":%u,\"checks\":%u,\"physical_audio\":false}\n",cases,(unsigned)checks);return 0;
}
