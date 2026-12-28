#include "ssa/runtime_mod.h"
#include "ssa/audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"original XM line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;void *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);
    CHECK(p && fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
static unsigned peak(const int16_t *p,unsigned n){unsigned v=0;while(n--){unsigned a=(unsigned)abs(*p++);if(a>v)v=a;}return v;}
int main(int argc,char **argv){size_t rn,n;uint8_t *rom,*data;unsigned i;SsaRuntimeMod mod={0};
    SsaMusicReplacements bank={0},merged={0};SsaAudio *a=calloc(1,sizeof *a);
    SsaXm *tracks[SSA_MUSIC_COUNT]={0},*reference;unsigned gains[SSA_MUSIC_COUNT]={0};
    int16_t samples[1600],expected[1600];double stereo[2];
    CHECK(argc>=5 && a);rom=read_file(argv[1],&rn);data=read_file(argv[2],&n);
    CHECK(ssa_runtime_mod_load(&mod,data,n,rom,rn)==1 && mod.original_xm && !mod.has_graphics);
    free(data);CHECK(ssa_music_replacements_merge(&bank,&mod.music_replacements)==1);ssa_runtime_mod_free(&mod);
    CHECK(bank.sizes[1] && bank.sizes[22] && !bank.sizes[0]);
    CHECK(ssa_music_replacements_merge(&merged,&bank)==1 && merged.tracks[1]!=bank.tracks[1]);
    merged.gains[1]=32768;CHECK(ssa_music_replacements_merge(&bank,&merged)==1 && bank.gains[1]==32768);
    ssa_music_replacements_free(&merged);bank.gains[1]=65536;
    for(i=0;i<SSA_MUSIC_COUNT;++i)if(bank.sizes[i]){tracks[i]=ssa_xm_load(bank.tracks[i],bank.sizes[i],48000,bank.repeat[i]);CHECK(tracks[i]);gains[i]=bank.gains[i];}
    reference=ssa_xm_load(bank.tracks[1],bank.sizes[1],48000,1);CHECK(reference);
    CHECK(ssa_audio_init(a,rom,rn,48000)==1);ssa_audio_set_original_music(a,tracks,gains);
    CHECK(ssa_audio_music(a,8,0)==1 && a->original_xm==tracks[1]);
    CHECK(ssa_audio_render(a,samples,800)==1 && peak(samples,1600)>100);
    for(i=0;i<800;++i){ssa_xm_sample(reference,stereo);expected[2*i]=(int16_t)stereo[0];expected[2*i+1]=(int16_t)stereo[1];}
    CHECK(!memcmp(samples,expected,sizeof samples));
    CHECK(ssa_audio_music(a,4,0)==1 && ssa_audio_render(a,samples,800)==1 && !peak(samples,1600));
    CHECK(ssa_audio_music(a,5,0)==1 && ssa_audio_render(a,samples,800)==1);
    for(i=0;i<800;++i){ssa_xm_sample(reference,stereo);expected[2*i]=(int16_t)stereo[0];expected[2*i+1]=(int16_t)stereo[1];}
    CHECK(!memcmp(samples,expected,sizeof samples));
    CHECK(ssa_audio_set_volume(a,0,100)==1 && ssa_audio_render(a,samples,800)==1 && !peak(samples,1600));
    CHECK(ssa_audio_play(a,2)==1 && ssa_audio_render(a,samples,800)==1 && peak(samples,1600));
    CHECK(ssa_audio_set_volume(a,100,100)==1);ssa_audio_reset(a);
    CHECK(ssa_audio_music(a,8,0)==1 && a->original_xm==tracks[1]);
    CHECK(ssa_audio_fade(a,1)==1);for(i=0;i<150;++i)CHECK(ssa_audio_render(a,samples,800)==1);CHECK(!peak(samples,1600));
    ssa_audio_reset(a);CHECK(ssa_audio_music(a,1,0)==1 && a->original_xm==tracks[22]);
    for(i=0;i<600 && a->music_command!=2;++i)CHECK(ssa_audio_render(a,samples,800)==1);
    CHECK(ssa_audio_render(a,samples,800)==1); /* Pending recovered request starts next audio frame. */
    CHECK(a->music_command==2 && !a->original_xm && a->players[0].count); /* Finished intro returns to ROM level music. */
    ssa_audio_reset(a);CHECK(ssa_audio_music(a,8,0)==1);ssa_audio_set_original_music(a,NULL,NULL);
    CHECK(!a->original_xm && a->players[0].active && a->players[0].count); /* Disabled fallback. */
    ssa_audio_set_original_music(a,tracks,gains);CHECK(a->original_xm==tracks[1]);
    ssa_audio_set_xm(a,reference,1,1);CHECK(!a->original_xm && ssa_audio_play(a,111)==0);
    ssa_audio_set_original_music(a,NULL,NULL);CHECK(a->custom_music && a->xm==reference);
    ssa_audio_reset(a);for(i=0;i<SSA_MUSIC_COUNT;++i)ssa_xm_free(tracks[i]);ssa_xm_free(reference);
    data=read_file(argv[3],&n);CHECK(ssa_runtime_mod_load(&mod,data,n,rom,rn)==1 && mod.original_xm && mod.combined_graphics && mod.has_graphics && mod.kind==SSA_MOD_CAMPAIGN);free(data);ssa_runtime_mod_free(&mod);
    data=read_file(argv[4],&n);CHECK(ssa_runtime_mod_load(&mod,data,n,rom,rn)==1 && mod.original_xm);free(data);
    for(i=0;i<24;++i)CHECK(mod.music_replacements.sizes[i]);ssa_runtime_mod_free(&mod);
    for(i=5;i<(unsigned)argc;++i){data=read_file(argv[i],&n);CHECK(ssa_runtime_mod_load(&mod,data,n,rom,rn)==-1 && !mod.kind && !mod.music_replacements.storage);free(data);}
    ssa_music_replacements_free(&bank);free(a);free(rom);
    puts("PASS: original XM admission, ownership, layering, exact PCM, pause, volume, SFX, fade, intro transition, fallback and custom priority");return 0;
}
