#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _CRT_SECURE_NO_WARNINGS
#include "audio_win32.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void *read_file(const char *path,size_t *size){
    FILE *file=fopen(path,"rb");long length;void *data;
    CHECK(file && !fseek(file,0,SEEK_END));length=ftell(file);CHECK(length>0);rewind(file);
    *size=(size_t)length;data=malloc(*size);CHECK(data && fread(data,1,*size,file)==*size);fclose(file);return data;
}
int main(int argc,char **argv){
    SsaWin32Audio *a=calloc(1,sizeof(*a));SsaSettings settings=SSA_SETTINGS_DEFAULT;
    SsaMusicReplacements bank={0};size_t rom_size,xm_size;void *rom,*xm;wchar_t directory[1024],bad[1024];
    SsaXm *saved;unsigned i,j;int16_t pcm[4800*2];char module[2048];
    CHECK(argc>=4 && a);rom=read_file(argv[1],&rom_size);
    CHECK(MultiByteToWideChar(CP_UTF8,0,argv[2],-1,directory,1024));
    CHECK(ssa_win32_audio_open(a,rom,rom_size,0,1,0));
    CHECK(ssa_win32_audio_load_xm_style(a,directory));
    settings.music_style=SSA_MUSIC_XM;CHECK(ssa_win32_audio_settings(a,&settings));
    EnterCriticalSection(&a->mutex);
    a->mixer.muted=0;
    for(i=0;i<SSA_AUDIO_XM_STYLE_TRACKS;++i){
        int audible=0;CHECK(ssa_audio_play(&a->mixer,110+i)==1);
        CHECK(a->mixer.original_xm==a->xm_style_tracks[i]);
        CHECK(ssa_audio_render(&a->mixer,pcm,4800)==1);
        for(j=0;j<4800*2;++j)if(pcm[j])audible=1;
        CHECK(audible);
    }
    CHECK(ssa_audio_play(&a->mixer,111)==1);a->mixer.players[0].paused=1;
    a->mixer.muted=1;LeaveCriticalSection(&a->mutex);
    settings.music_style=SSA_MUSIC_ORIGINAL;CHECK(ssa_win32_audio_settings(a,&settings));
    EnterCriticalSection(&a->mutex);
    CHECK(!a->mixer.original_xm && a->mixer.players[0].paused);
    LeaveCriticalSection(&a->mutex);
    settings.music_style=SSA_MUSIC_XM;CHECK(ssa_win32_audio_settings(a,&settings));
    EnterCriticalSection(&a->mutex);
    CHECK(a->mixer.original_xm==a->xm_style_tracks[1] && a->mixer.players[0].paused);
    saved=a->xm_style_tracks[1];LeaveCriticalSection(&a->mutex);
    CHECK(!ssa_win32_audio_load_xm_style(a,L"missing-xm-style-bank"));
    for(i=3;i<(unsigned)argc;++i){
        CHECK(MultiByteToWideChar(CP_UTF8,0,argv[i],-1,bad,1024));
        CHECK(!ssa_win32_audio_load_xm_style(a,bad));CHECK(saved==a->xm_style_tracks[1]);
    }
    snprintf(module,sizeof module,"%s/111.xm",argv[2]);xm=read_file(module,&xm_size);
    /* A mode change must not touch either transport. Compare actual decoder
     * samples to an uninterrupted player, including a silent interval in SF. */
    CHECK(ssa_win32_audio_load_soundfont(a,L"soundfonts/SC-55.sf2"));
    EnterCriticalSection(&a->mutex);
    {
        SsaXm *reference=ssa_xm_load(xm,xm_size,48000,1);SsaAudioPlayer player;
        const unsigned styles[]={SSA_MUSIC_ORIGINAL,SSA_MUSIC_SOUNDFONT,SSA_MUSIC_XM,SSA_MUSIC_ORIGINAL,SSA_MUSIC_XM};
        uint64_t starts,elapsed;double expected[2],actual[2];
        CHECK(reference && ssa_audio_play(&a->mixer,111)==1);
        for(i=0;i<sizeof styles/sizeof styles[0];++i){
            CHECK(ssa_audio_render(&a->mixer,pcm,4800)==1);
            player=a->mixer.players[0];starts=a->mixer.starts;elapsed=a->mixer.xm_style_frames;
            settings.music_style=styles[i];CHECK(ssa_win32_audio_settings(a,&settings));
            CHECK(!memcmp(&player,&a->mixer.players[0],sizeof player));
            CHECK(a->mixer.starts==starts && a->mixer.xm_style_frames==elapsed);
        }
        CHECK(a->mixer.xm_style_frames==24000);
        for(i=0;i<24000;++i)ssa_xm_sample(reference,expected);
        for(i=0;i<64;++i){
            ssa_xm_sample(reference,expected);ssa_xm_sample(a->mixer.xm_style_current,actual);
            CHECK(actual[0]==expected[0] && actual[1]==expected[1]);
        }
        ssa_xm_free(reference);
    }
    CHECK(ssa_audio_play(&a->mixer,111)==1);a->mixer.players[0].paused=1;
    LeaveCriticalSection(&a->mutex);
    bank.tracks[1]=xm;bank.sizes[1]=(unsigned)xm_size;bank.gains[1]=32768;bank.repeat[1]=1;
    CHECK(ssa_win32_audio_original_music(a,&bank));
    EnterCriticalSection(&a->mutex);
    CHECK(a->mixer.original_xm==a->original_tracks[1] && a->mixer.original_xm_gain==32768);
    LeaveCriticalSection(&a->mutex);
    settings.music_style=SSA_MUSIC_ORIGINAL;CHECK(ssa_win32_audio_settings(a,&settings));
    EnterCriticalSection(&a->mutex);CHECK(a->mixer.original_xm==a->original_tracks[1]);LeaveCriticalSection(&a->mutex);
    settings.music_style=SSA_MUSIC_XM;CHECK(ssa_win32_audio_settings(a,&settings));
    CHECK(ssa_win32_audio_original_music(a,NULL));
    EnterCriticalSection(&a->mutex);CHECK(a->mixer.original_xm==a->xm_style_tracks[1]);LeaveCriticalSection(&a->mutex);
    CHECK(ssa_win32_audio_custom_music(a,xm,xm_size,65536,1,1));
    saved=a->xm;settings.music_style=SSA_MUSIC_ORIGINAL;CHECK(ssa_win32_audio_settings(a,&settings));
    settings.music_style=SSA_MUSIC_XM;CHECK(ssa_win32_audio_settings(a,&settings));
    EnterCriticalSection(&a->mutex);CHECK(a->mixer.xm==saved && a->mixer.custom_music);LeaveCriticalSection(&a->mutex);
    ssa_win32_audio_end_custom_music(a);
    EnterCriticalSection(&a->mutex);
    CHECK(ssa_audio_play(&a->mixer,111)==1);a->mixer.music_enabled=0;
    LeaveCriticalSection(&a->mutex);
    CHECK(ssa_win32_audio_load_xm_style(a,directory));
    EnterCriticalSection(&a->mutex);
    CHECK(!a->mixer.original_xm);a->mixer.music_enabled=1;
    ssa_audio_reset(&a->mixer);CHECK(a->mixer.xm_style_enabled);
    CHECK(ssa_audio_play(&a->mixer,111)==1 && a->mixer.original_xm==a->xm_style_tracks[1]);
    CHECK(ssa_audio_play(&a->mixer,0x12)==1);
    CHECK(ssa_audio_render(&a->mixer,pcm,4800)==1 && !a->mixer.errors);
    LeaveCriticalSection(&a->mutex);
    CHECK(ssa_win32_audio_close(a));free(xm);free(rom);free(a);
    puts("PASS: 26 audible tracks, uninterrupted Original/SoundFont/XM transport and exact decoder continuation, paused switches, mod/custom priority, invalid bank, disabled reload, reset and SFX");return 0;
}
