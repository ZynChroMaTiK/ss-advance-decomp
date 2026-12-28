#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "audio_win32.h"
#include "ssa/campaign_preview.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int ssa_win32_audio_active(const SsaWin32Audio *a)
{return a && a->device && !a->closing;}
static int close_handle(HANDLE *handle)
{
    if(*handle){if(!CloseHandle(*handle))return 0;*handle=NULL;}return 1;
}
int ssa_win32_audio_quiesce(SsaWin32Audio *a)
{
    if(!a)return 1;
    if(a->owner_thread && a->owner_thread!=GetCurrentThreadId())return 0;
    if((a->stop_event && !SetEvent(a->stop_event)) ||
       (a->thread && WaitForSingleObject(a->thread,INFINITE)!=WAIT_OBJECT_0)){
        a->close_error=MMSYSERR_ERROR;return 0;
    }
    return 1;
}
int ssa_win32_audio_close(SsaWin32Audio *a)
{
    unsigned i;MMRESULT result;
    if(!a)return 1;
    if(a->owner_thread && a->owner_thread!=GetCurrentThreadId())return 0;
    if(a->synchronized)EnterCriticalSection(&a->mutex);
    a->closing=1;
    if(a->synchronized)LeaveCriticalSection(&a->mutex);
    if(!ssa_win32_audio_quiesce(a))return 0;
    if(a->mixer.loaded)(void)ssa_audio_set_synth(&a->mixer,NULL);
    /* No refills after closing starts. Record each successful release so a
     * retry never unprepares a header twice or loses a driver-owned buffer. */
    if(a->device){
        if(!a->close_reset){
            result=waveOutReset(a->device);
            if(result!=MMSYSERR_NOERROR){a->close_error=result;return 0;}
            a->close_reset=1;
            for(i=0;i<SSA_AUDIO_BUFFERS;++i)a->queued[i]=0;
        }
        for(i=0;i<SSA_AUDIO_BUFFERS;++i)if(a->prepared[i]){
            result=waveOutUnprepareHeader(a->device,&a->headers[i],sizeof(WAVEHDR));
            if(result!=MMSYSERR_NOERROR){a->close_error=result;return 0;}
            a->prepared[i]=0;
        }
        result=waveOutClose(a->device);
        if(result!=MMSYSERR_NOERROR){a->close_error=result;return 0;}
        a->device=NULL;
    }
    /* Detach callbacks while their contexts are still alive. MIDI also keeps
     * its handle on failure; do not release its mixer or the borrowed ROM. */
    if(!ssa_win32_midi_close(a->midi)){a->close_error=a->midi->error;return 0;}
    a->midi=NULL;a->music_style=SSA_MUSIC_ORIGINAL;
    /* Driver callbacks and the worker are finished. Keep any kernel handle
     * whose release fails, and retry before deleting the lock or mixer. */
    if(!close_handle(&a->thread) || !close_handle(&a->stop_event) || !close_handle(&a->buffer_event)){
        a->close_error=MMSYSERR_ERROR;return 0;
    }
    a->mixer.xm=NULL;ssa_xm_free(a->xm);a->xm=NULL;
    a->mixer.original_xm=a->mixer.xm_style_current=NULL;
    for(i=0;i<SSA_MUSIC_COUNT;++i){a->mixer.original_tracks[i]=NULL;ssa_xm_free(a->original_tracks[i]);a->original_tracks[i]=NULL;}
    for(i=0;i<SSA_AUDIO_XM_STYLE_TRACKS;++i){a->mixer.xm_style_tracks[i]=NULL;ssa_xm_free(a->xm_style_tracks[i]);a->xm_style_tracks[i]=NULL;}
    for(i=0;i<64;++i){ssa_xm_free(a->event_tracks[i]);a->event_tracks[i]=NULL;}
    a->mixer.original_sounds=NULL;ssa_sound_bank_free(&a->original_sounds);ssa_sound_bank_free(&a->campaign_sounds);
    ssa_soundfont_free(a->soundfont);a->soundfont=NULL;
    free(a->soundfont_path);a->soundfont_path=NULL;
    if(a->synchronized){DeleteCriticalSection(&a->mutex);a->synchronized=0;}
    memset(&a->mixer,0,sizeof a->mixer);
    a->owner_thread=0;a->close_error=0;return 1;
}
static int pump(SsaWin32Audio *a)
{
    unsigned i,j;MMRESULT result;
    if(!a->device || a->closing || a->last_error)return 0;
    /* Clear before scanning all headers: a completion during this scan stays
     * signaled for the next wake. Clearing afterward could lose that wake. */
    ResetEvent(a->buffer_event);
    for(i=0;i<SSA_AUDIO_BUFFERS;++i){
        if(a->queued[i] && !(a->headers[i].dwFlags&WHDR_DONE))continue;
        if(a->queued[i])++a->recycled;
        if(ssa_audio_render(&a->mixer,a->pcm[i],SSA_AUDIO_BLOCK)<0){a->last_error=MMSYSERR_ERROR;return 0;}
        for(j=0;j<SSA_AUDIO_BLOCK*2;++j){int value=a->pcm[i][j];unsigned magnitude=(unsigned)(value<0?-value:value);
            if(magnitude>a->peak)a->peak=magnitude;}
        result=waveOutWrite(a->device,&a->headers[i],sizeof(WAVEHDR));
        if(result!=MMSYSERR_NOERROR){a->last_error=result;return 0;}
        a->queued[i]=1;++a->submitted;
    }
    return 1;
}
int ssa_win32_audio_soundfont_available(const SsaWin32Audio *a)
{
    DWORD attributes;
    if(!a || a->closing || !a->soundfont || !a->soundfont_path)return 0;
    attributes=GetFileAttributesW(a->soundfont_path);
    return attributes!=INVALID_FILE_ATTRIBUTES && !(attributes&FILE_ATTRIBUTE_DIRECTORY);
}
int ssa_win32_audio_load_soundfont(SsaWin32Audio *a,const wchar_t *path)
{
    FILE *f=NULL;void *data;long size;SsaSoundFont *s;wchar_t *saved_path;
    if(!a || a->closing || !a->synchronized || !path || _wfopen_s(&f,path,L"rb") || !f)return 0;
    if(fseek(f,0,SEEK_END) || (size=ftell(f))<12 || size>64*1024*1024){fclose(f);return 0;}
    rewind(f);data=malloc((size_t)size);
    if(!data){fclose(f);return 0;}
    if(fread(data,1,(size_t)size,f)!=(size_t)size){free(data);fclose(f);return 0;}
    fclose(f);s=ssa_soundfont_load(data,(size_t)size,a->mixer.sample_rate);free(data);
    if(!s)return 0;
    saved_path=_wcsdup(path);if(!saved_path){ssa_soundfont_free(s);return 0;}
    EnterCriticalSection(&a->mutex);
    if(a->music_style==SSA_MUSIC_SOUNDFONT){(void)ssa_audio_set_synth(&a->mixer,NULL);a->music_style=SSA_MUSIC_ORIGINAL;}
    ssa_soundfont_free(a->soundfont);a->soundfont=s;
    free(a->soundfont_path);a->soundfont_path=saved_path;
    LeaveCriticalSection(&a->mutex);return 1;
}
SsaWin32AudioStatus ssa_win32_audio_status(SsaWin32Audio *a)
{
    SsaWin32AudioStatus s={0};
    if(!a)return s;
    if(a->synchronized)EnterCriticalSection(&a->mutex);
    s.soundfont_available=ssa_win32_audio_soundfont_available(a);
    s.midi_error=a->midi?a->midi->error:0;
    s.midi_available=a->midi && !s.midi_error && !a->closing;
    s.last_error=a->last_error;s.music_active=a->mixer.players[0].active || a->mixer.xm_playing;
    s.closing=a->closing;s.close_error=a->close_error;
    if(a->closing)s.music_active=0;
    if(a->synchronized)LeaveCriticalSection(&a->mutex);
    return s;
}
int ssa_win32_audio_settings(SsaWin32Audio *a,const SsaSettings *settings)
{
    int result=1;SsaAudioSynth synth={0};
    if(!a || !settings || settings->music_style>=SSA_MUSIC_STYLES || settings->music_volume>100 || settings->sound_volume>100)return 0;
    if(a->closing)return 1;
    if(!a->synchronized)return settings->music_style==0;
    EnterCriticalSection(&a->mutex);
    if((settings->music_style==SSA_MUSIC_SOUNDFONT && !ssa_win32_audio_soundfont_available(a)) ||
       (settings->music_style==SSA_MUSIC_MIDI && (!a->midi || a->midi->error)))result=0;
    else{
        unsigned previous_music=a->mixer.music_volume,previous_sounds=a->mixer.sound_volume;
        /* A newly attached MIDI backend may emit held notes immediately.
         * Establish the requested volume before attachment, including zero. */
        (void)ssa_audio_set_volume(&a->mixer,settings->music_volume,settings->sound_volume);
        if(settings->music_style!=a->music_style){SsaAudioSynth previous=a->mixer.synth;
            if(settings->music_style==SSA_MUSIC_SOUNDFONT)synth=ssa_soundfont_synth(a->soundfont);
            else if(settings->music_style==SSA_MUSIC_MIDI)synth=ssa_win32_midi_synth(a->midi);
            if(a->mixer.custom_music)memset(&synth,0,sizeof(synth));
            result=ssa_audio_set_synth(&a->mixer,synth.context?&synth:NULL)==1;
            if(result){a->music_style=settings->music_style;
                ssa_audio_enable_xm_style(&a->mixer,a->music_style==SSA_MUSIC_XM);}
            else{
                (void)ssa_audio_set_volume(&a->mixer,previous_music,previous_sounds);
                (void)ssa_audio_set_synth(&a->mixer,previous.context?&previous:NULL);
            }
        }
        if(a->music_style==SSA_MUSIC_MIDI)ssa_win32_midi_volume(a->midi);
    }
    LeaveCriticalSection(&a->mutex);return result;
}
int ssa_win32_audio_pump(SsaWin32Audio *a)
{
    int result;
    if(!a || !a->synchronized)return 0;
    EnterCriticalSection(&a->mutex);result=pump(a);LeaveCriticalSection(&a->mutex);return result;
}
void ssa_win32_audio_end_custom_music(SsaWin32Audio *a){SsaAudioSynth synth={0};
    if(!a || a->closing || !a->synchronized)return;
    EnterCriticalSection(&a->mutex);
    if(a->mixer.custom_music){
        ssa_audio_set_xm(&a->mixer,NULL,1,0);ssa_xm_free(a->xm);a->xm=NULL;
        for(unsigned i=0;i<64;++i){ssa_xm_free(a->event_tracks[i]);a->event_tracks[i]=NULL;a->event_gains[i]=0;}
        if(a->music_style==SSA_MUSIC_SOUNDFONT && a->soundfont)synth=ssa_soundfont_synth(a->soundfont);
        else if(a->music_style==SSA_MUSIC_MIDI && a->midi)synth=ssa_win32_midi_synth(a->midi);
        (void)ssa_audio_set_synth(&a->mixer,synth.context?&synth:NULL);
    }
    LeaveCriticalSection(&a->mutex);
}
int ssa_win32_audio_custom_music(SsaWin32Audio *a,const void *data,size_t size,unsigned gain,unsigned repeat,unsigned enabled){
    SsaXm *next=NULL,*old;
    if(!a || a->closing || !a->synchronized)return 1;
    if(gain>4u*65536 || repeat>1 || enabled>1)return 0;
    if(size){next=ssa_xm_load(data,size,a->mixer.sample_rate,repeat);if(!next)return 0;}
    EnterCriticalSection(&a->mutex);old=a->xm;a->xm=next;
    (void)ssa_audio_set_synth(&a->mixer,NULL);
    ssa_audio_set_xm(&a->mixer,next,gain/65536.0,1);a->mixer.music_enabled=enabled;
    LeaveCriticalSection(&a->mutex);ssa_xm_free(old);return 1;
}
int ssa_win32_audio_load_xm_style(SsaWin32Audio *a,const wchar_t *directory){
    SsaXm *next[SSA_AUDIO_XM_STYLE_TRACKS]={0},*old[SSA_AUDIO_XM_STYLE_TRACKS];
    unsigned char index[8+5*SSA_AUDIO_XM_STYLE_TRACKS];wchar_t path[1024];
    unsigned gains[SSA_AUDIO_XM_STYLE_TRACKS],repeats[SSA_AUDIO_XM_STYLE_TRACKS];
    FILE *file=NULL;void *data=NULL;long size;size_t total=0,index_size;unsigned i;
    if(!a || a->closing || !a->synchronized || !directory)return 0;
    if(_snwprintf_s(path,1024,_TRUNCATE,L"%ls/index.bin",directory)<0 || _wfopen_s(&file,path,L"rb") || !file)return 0;
    index_size=fread(index,1,sizeof index,file);
    if(fgetc(file)!=EOF || ferror(file))goto fail;
    if(index_size==8+SSA_AUDIO_XM_STYLE_TRACKS && !memcmp(index,"SSAXMD01",8)){
        for(i=0;i<SSA_AUDIO_XM_STYLE_TRACKS;++i){repeats[i]=index[8+i];gains[i]=65536;}
    }else if(index_size==sizeof index && !memcmp(index,"SSAXMD02",8)){
        for(i=0;i<SSA_AUDIO_XM_STYLE_TRACKS;++i){const unsigned char *p=index+8+5*i;
            repeats[i]=p[0];gains[i]=p[1]|(unsigned)p[2]<<8|(unsigned)p[3]<<16|(unsigned)p[4]<<24;}
    }else goto fail;
    for(i=0;i<SSA_AUDIO_XM_STYLE_TRACKS;++i)if(repeats[i]>1 || gains[i]>4u*65536)goto fail;
    fclose(file);file=NULL;
    for(i=0;i<SSA_AUDIO_XM_STYLE_TRACKS;++i){
        if(_snwprintf_s(path,1024,_TRUNCATE,L"%ls/%03u.xm",directory,SSA_MUSIC_FIRST+i)<0 ||
           _wfopen_s(&file,path,L"rb") || !file)goto fail;
        if(fseek(file,0,SEEK_END) || (size=ftell(file))<336 || size>8*1024*1024 ||
           total+(size_t)size>SSA_MUSIC_BANK_LIMIT)goto fail;
        rewind(file);data=malloc((size_t)size);if(!data)goto fail;
        if(fread(data,1,(size_t)size,file)!=(size_t)size || fgetc(file)!=EOF || ferror(file))goto fail;
        fclose(file);file=NULL;
        next[i]=ssa_xm_load(data,(size_t)size,a->mixer.sample_rate,repeats[i]);
        free(data);data=NULL;if(!next[i])goto fail;total+=(size_t)size;
    }
    EnterCriticalSection(&a->mutex);
    memcpy(old,a->xm_style_tracks,sizeof old);memcpy(a->xm_style_tracks,next,sizeof next);
    ssa_audio_set_xm_style_music(&a->mixer,next,gains);
    LeaveCriticalSection(&a->mutex);
    for(i=0;i<SSA_AUDIO_XM_STYLE_TRACKS;++i)ssa_xm_free(old[i]);return 1;
fail:
    if(file)fclose(file);free(data);
    for(i=0;i<SSA_AUDIO_XM_STYLE_TRACKS;++i)ssa_xm_free(next[i]);return 0;
}
int ssa_win32_audio_original_music(SsaWin32Audio *a,const SsaMusicReplacements *bank){
    SsaXm *next[SSA_MUSIC_COUNT]={0},*old[SSA_MUSIC_COUNT];unsigned i;
    if(!a || a->closing || !a->synchronized)return 1;
    /* Decode outside the live worker lock, then publish all tracks atomically. */
    for(i=0;i<SSA_MUSIC_COUNT;++i)if(bank && bank->sizes[i]){
        if(bank->gains[i]>4*65536u)goto fail;
        next[i]=ssa_xm_load(bank->tracks[i],bank->sizes[i],a->mixer.sample_rate,bank->repeat[i]);
        if(!next[i])goto fail;
    }
    EnterCriticalSection(&a->mutex);
    memcpy(old,a->original_tracks,sizeof old);memcpy(a->original_tracks,next,sizeof next);
    ssa_audio_set_original_music(&a->mixer,next,bank?bank->gains:NULL);
    LeaveCriticalSection(&a->mutex);
    for(i=0;i<SSA_MUSIC_COUNT;++i)ssa_xm_free(old[i]);return 1;
fail:for(i=0;i<SSA_MUSIC_COUNT;++i)ssa_xm_free(next[i]);return 0;
}
int ssa_win32_audio_prepare_event_music(SsaWin32Audio *a,const SsaCampaignPreview *c){
    SsaXm *next[64]={0},*old[64];unsigned gains[64]={0},i;uint64_t needed=0;
    if(!a || a->closing || !a->synchronized)return 1;
    if(!c || c->count>SSA_CAMPAIGN_PREVIEW_MAPS || c->index>=c->count || c->event_music_count>64)return 0;
    for(i=0;i<64;++i){unsigned slot=c->music_events[c->index][i];if(slot && slot!=65535){
        if(slot>c->event_music_count)return 0;needed|=UINT64_C(1)<<(slot-1);}}
    for(i=0;i<64;++i)if(needed&(UINT64_C(1)<<i)){
        if(c->event_gains[i]>262144)goto fail;
        next[i]=ssa_xm_load(c->event_tracks[i],c->event_sizes[i],a->mixer.sample_rate,c->event_repeat[i]);
        if(!next[i])goto fail;gains[i]=c->event_gains[i];}
    EnterCriticalSection(&a->mutex);
    /* Called after selecting this map's initial track, never while a cue owns the mixer. */
    if(a->mixer.xm!=a->xm){LeaveCriticalSection(&a->mutex);goto fail;}
    memcpy(old,a->event_tracks,sizeof old);memcpy(a->event_tracks,next,sizeof next);memcpy(a->event_gains,gains,sizeof gains);
    LeaveCriticalSection(&a->mutex);
    for(i=0;i<64;++i)ssa_xm_free(old[i]);return 1;
fail:for(i=0;i<64;++i)ssa_xm_free(next[i]);return 0;
}
int ssa_win32_audio_event_music(SsaWin32Audio *a,unsigned slot){
    if(!a || a->closing || !a->synchronized)return 1;
    EnterCriticalSection(&a->mutex);
    if(!a->mixer.custom_music || (slot!=65535 && (slot>=64 || !a->event_tracks[slot]))){LeaveCriticalSection(&a->mutex);return 0;}
    if(slot!=65535)ssa_xm_restart(a->event_tracks[slot]);
    ssa_audio_set_xm(&a->mixer,slot==65535?NULL:a->event_tracks[slot],slot==65535?1:a->event_gains[slot]/65536.0,1);
    LeaveCriticalSection(&a->mutex);return 1;
}
static int sound_bank_swap(SsaWin32Audio *a,const SsaSoundBank *source,unsigned custom){
    SsaSoundBank next={0},old,empty={0};if(!a || a->closing || !a->synchronized)return 1;
    if(ssa_sound_bank_merge(&next,source?source:&empty)!=1)return 0;
    EnterCriticalSection(&a->mutex);
    ssa_audio_set_sound_bank(&a->mixer,NULL); /* Retire all sample borrows before publication. */
    if(custom){old=a->campaign_sounds;a->campaign_sounds=next;}else{old=a->original_sounds;a->original_sounds=next;}
    ssa_audio_set_sound_bank(&a->mixer,&a->original_sounds);
    LeaveCriticalSection(&a->mutex);ssa_sound_bank_free(&old);return 1;
}
int ssa_win32_audio_original_sounds(SsaWin32Audio *a,const SsaSoundBank *b){return sound_bank_swap(a,b,0);}
int ssa_win32_audio_campaign_sounds(SsaWin32Audio *a,const SsaSoundBank *b){return sound_bank_swap(a,b,1);}
int ssa_win32_audio_custom_sound(SsaWin32Audio *a,unsigned sound,uint64_t source,const SsaAudioPoint *position,unsigned radius){int result;
    if(!a || a->closing || !a->synchronized)return 1;if(sound>=64)return 0;
    EnterCriticalSection(&a->mutex);result=ssa_audio_pcm(&a->mixer,&a->campaign_sounds.sounds[sound],source,position,radius);
    LeaveCriticalSection(&a->mutex);return result>=0;
}
void ssa_win32_audio_stop_custom_sound(SsaWin32Audio *a,uint64_t source){
    if(!a || a->closing || !a->synchronized)return;EnterCriticalSection(&a->mutex);
    (void)ssa_audio_source(&a->mixer,SSA_AUDIO_SOURCE_STOP,SSA_AUDIO_SONGS,source,NULL);LeaveCriticalSection(&a->mutex);
}
static DWORD WINAPI worker(void *context)
{
    SsaWin32Audio *a=context;HANDLE events[2]={a->stop_event,a->buffer_event};DWORD result;
    for(;;){
        result=WaitForMultipleObjects(2,events,FALSE,INFINITE);
        if(result==WAIT_OBJECT_0)break;
        if(result!=WAIT_OBJECT_0+1){
            EnterCriticalSection(&a->mutex);a->last_error=MMSYSERR_ERROR;LeaveCriticalSection(&a->mutex);break;
        }
        if(!ssa_win32_audio_pump(a))break;
    }
    return 0;
}
int ssa_win32_audio_open(SsaWin32Audio *a,const uint8_t *rom,size_t size,unsigned level,unsigned mute,unsigned no_music)
{
    WAVEFORMATEX format={0};MMRESULT result;unsigned i;
    if(!a || a->device || a->synchronized || a->thread || a->stop_event || a->buffer_event ||
       a->midi || a->mixer.loaded || ssa_audio_init(&a->mixer,rom,size,48000)<0)return 0;
    a->owner_thread=GetCurrentThreadId();a->closing=a->close_reset=a->close_error=a->last_error=0;
    a->submitted=a->recycled=0;a->peak=0;
    memset(a->headers,0,sizeof a->headers);
    memset(a->prepared,0,sizeof a->prepared);memset(a->queued,0,sizeof a->queued);
    a->mixer.muted=mute;a->mixer.music_enabled=!no_music;
    (void)level; /* Menu begins silent; its original callback requests music. */
    format.wFormatTag=WAVE_FORMAT_PCM;format.nChannels=2;format.nSamplesPerSec=48000;
    format.wBitsPerSample=16;format.nBlockAlign=4;format.nAvgBytesPerSec=192000;
    a->buffer_event=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(!a->buffer_event){a->last_error=MMSYSERR_NOMEM;ssa_win32_audio_close(a);return 0;}
    result=waveOutOpen(&a->device,WAVE_MAPPER,&format,(DWORD_PTR)a->buffer_event,0,CALLBACK_EVENT);
    if(result!=MMSYSERR_NOERROR){a->last_error=result;a->device=NULL;ssa_win32_audio_close(a);return 0;}
    InitializeCriticalSection(&a->mutex);a->synchronized=1;
    a->midi=ssa_win32_midi_open(&a->mixer);
    a->stop_event=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(!a->stop_event){a->last_error=MMSYSERR_NOMEM;ssa_win32_audio_close(a);return 0;}
    for(i=0;i<SSA_AUDIO_BUFFERS;++i){
        a->headers[i].lpData=(LPSTR)a->pcm[i];a->headers[i].dwBufferLength=sizeof(a->pcm[i]);
        result=waveOutPrepareHeader(a->device,&a->headers[i],sizeof(WAVEHDR));
        if(result!=MMSYSERR_NOERROR){a->last_error=result;ssa_win32_audio_close(a);return 0;}
        a->prepared[i]=1;
    }
    if(!ssa_win32_audio_pump(a)){ssa_win32_audio_close(a);return 0;}
    a->thread=CreateThread(NULL,0,worker,a,0,NULL);
    if(!a->thread){a->last_error=MMSYSERR_NOMEM;ssa_win32_audio_close(a);return 0;}
    return 1;
}
static int restart_music(SsaWin32Audio *a,unsigned level,unsigned command)
{
    unsigned i;MMRESULT result;int ok=0;
    if(!ssa_win32_audio_active(a))return 0;
    ssa_win32_audio_end_custom_music(a);
    EnterCriticalSection(&a->mutex);result=waveOutReset(a->device);
    if(result!=MMSYSERR_NOERROR){a->last_error=result;goto done;}
    for(i=0;i<SSA_AUDIO_BUFFERS;++i)a->queued[i]=0;
    ssa_audio_reset(&a->mixer);
    if(ssa_audio_music(&a->mixer,command,level)<0)goto done;
    ok=pump(a);
done:LeaveCriticalSection(&a->mutex);return ok;
}
int ssa_win32_audio_restart(SsaWin32Audio *a,unsigned level)
{return restart_music(a,level,3);}
int ssa_win32_audio_begin_level(SsaWin32Audio *a,unsigned level)
{return restart_music(a,level,2);}
int ssa_win32_audio_begin_story(SsaWin32Audio *a,unsigned level)
{return restart_music(a,level,11);}
int ssa_win32_audio_screen(SsaWin32Audio *a,unsigned level,unsigned command)
{return restart_music(a,level,command);}
void ssa_win32_audio_map_skip(SsaWin32Audio *a)
{
    if(!a || a->closing || !a->synchronized)return;
    EnterCriticalSection(&a->mutex);
    (void)ssa_audio_play(&a->mixer,2); /* Original music command13: menu confirm. */
    if(a->mixer.music_enabled)(void)ssa_audio_fade(&a->mixer,5);
    LeaveCriticalSection(&a->mutex);
}
void ssa_win32_audio_menu_command(SsaWin32Audio *a,unsigned c,unsigned level,unsigned music_enabled)
{
    if(!a || a->closing || !a->synchronized)return;
    EnterCriticalSection(&a->mutex);a->mixer.music_enabled=music_enabled;
    if(c==12 || c==13 || c==16 || c==17)(void)ssa_audio_play(&a->mixer,c-11);
    /* Main-page entry repeats command8 after Press Start (and Back). Keep
     * the existing title/menu sequence and voices; re-enable still starts it. */
    else if(!(c==8 && music_enabled && a->mixer.music_command==8 &&
              a->mixer.players[0].active && a->mixer.players[0].song==0x6f &&
              !(a->mixer.music.flags&6)))
        (void)ssa_audio_music(&a->mixer,c,level);
    LeaveCriticalSection(&a->mutex);
}
void ssa_win32_audio_fade(SsaWin32Audio *a,unsigned interval)
{
    if(!a || a->closing || !a->synchronized)return;
    EnterCriticalSection(&a->mutex);(void)ssa_audio_fade(&a->mixer,interval);LeaveCriticalSection(&a->mutex);
}
unsigned ssa_win32_audio_position(SsaWin32Audio *a)
{
    MMTIME position={0};position.wType=TIME_SAMPLES;
    if(!ssa_win32_audio_active(a) || waveOutGetPosition(a->device,&position,sizeof(position))!=MMSYSERR_NOERROR || position.wType!=TIME_SAMPLES)return 0;
    return position.u.sample;
}
void ssa_win32_audio_play(void *context,unsigned song)
{
    SsaWin32Audio *a=context;
    if(!a || a->closing || !a->synchronized)return;
    EnterCriticalSection(&a->mutex);
    if(ssa_audio_play(&a->mixer,song)<0)fprintf(stderr,"Audio data rejected sound %u (command %u).\n",song,a->mixer.last_error_command);
    LeaveCriticalSection(&a->mutex);
}
void ssa_win32_audio_stop(void *context,unsigned song)
{
    SsaWin32Audio *a=context;
    if(!a || a->closing || !a->synchronized)return;
    EnterCriticalSection(&a->mutex);(void)ssa_audio_stop(&a->mixer,song);LeaveCriticalSection(&a->mutex);
}
void ssa_win32_audio_play_at(void *context,unsigned song,const SsaAudioPoint *position)
{
    SsaWin32Audio *a=context;
    if(!a || a->closing || !a->synchronized)return;
    EnterCriticalSection(&a->mutex);
    if(ssa_audio_play_at(&a->mixer,song,position)<0)fprintf(stderr,"Audio data rejected world sound %u.\n",song);
    LeaveCriticalSection(&a->mutex);
}
void ssa_win32_audio_listen(void *context,const SsaAudioListener *listener)
{
    SsaWin32Audio *a=context;
    if(!a || a->closing || !a->synchronized)return;
    EnterCriticalSection(&a->mutex);(void)ssa_audio_listen(&a->mixer,listener);LeaveCriticalSection(&a->mutex);
}
void ssa_win32_audio_move(void *context,unsigned song,const SsaAudioPoint *position)
{
    SsaWin32Audio *a=context;
    if(!a || a->closing || !a->synchronized)return;
    EnterCriticalSection(&a->mutex);(void)ssa_audio_move(&a->mixer,song,position);LeaveCriticalSection(&a->mutex);
}
void ssa_win32_audio_music(void *context,unsigned command,unsigned level)
{
    SsaWin32Audio *a=context;
    if(!a || a->closing || !a->synchronized)return;
    EnterCriticalSection(&a->mutex);
    if(ssa_audio_music(&a->mixer,command,level)<0)fprintf(stderr,"Audio rejected music command %u at level %u.\n",command,level);
    LeaveCriticalSection(&a->mutex);
}
void ssa_win32_audio_source(void *context,SsaAudioSourceCommand command,unsigned song,uint64_t source,const SsaAudioPoint *position)
{
    SsaWin32Audio *a=context;
    if(!a || a->closing || !a->synchronized)return;
    EnterCriticalSection(&a->mutex);
    if(ssa_audio_source(&a->mixer,command,song,source,position)<0)fprintf(stderr,"Audio rejected source sound %u (action %u).\n",song,(unsigned)command);
    LeaveCriticalSection(&a->mutex);
}
void ssa_win32_audio_toggle_mute(SsaWin32Audio *a)
{
    if(!a || a->closing)return;
    if(a->synchronized)EnterCriticalSection(&a->mutex);
    a->mixer.muted=!a->mixer.muted;
    if(a->music_style==SSA_MUSIC_MIDI)ssa_win32_midi_volume(a->midi);
    if(a->synchronized)LeaveCriticalSection(&a->mutex);
}
