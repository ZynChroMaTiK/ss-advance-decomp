#include "ssa/runtime_mod.h"
#include "ssa/audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"sounds line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;void *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);
    CHECK(p && fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
static unsigned peak(const int16_t *p,unsigned n){unsigned v=0;while(n--){unsigned a=(unsigned)abs(*p++);if(a>v)v=a;}return v;}
static unsigned players(const SsaAudio *a){unsigned n=0;for(unsigned i=1;i<SSA_AUDIO_PLAYERS;++i)n+=a->players[i].active && a->players[i].pcm;return n;}
typedef struct Budget {unsigned calls,stop;} Budget;
static int proceed(void *context){Budget *b=context;return ++b->calls!=b->stop;}
int main(int argc,char **argv){SsaRuntimeMod mod={0};SsaAudio *a=calloc(1,sizeof *a);SsaSoundBank original={0};
    size_t rn,n;uint8_t *rom,*data;int16_t out[1600];unsigned i;SsaAudioListener listener={{0,0,0},65536,0};SsaAudioPoint point={512*65536,0,0};
    CHECK(argc>=4 && a);rom=read_file(argv[1],&rn);
    if(argc==4 && !strcmp(argv[2],"--admit")){Budget budget={0,0};SsaLoadControl control={proceed,&budget};unsigned checkpoints;
        data=read_file(argv[3],&n);CHECK(ssa_runtime_mod_load_controlled(&mod,data,n,rom,rn,&control)==1 && mod.campaign_sounds);
        checkpoints=budget.calls;ssa_runtime_mod_free(&mod);
        for(i=1;i<=checkpoints;++i){budget=(Budget){0,i};CHECK(ssa_runtime_mod_load_controlled(&mod,data,n,rom,rn,&control)==-1);
            CHECK(budget.calls==i && !mod.kind && !mod.campaign.storage && !mod.campaign.sounds.storage && !mod.sound_replacements.storage);}
        free(data);free(rom);free(a);return 0;}
    CHECK(argc>=6);data=read_file(argv[2],&n);
    CHECK(ssa_runtime_mod_load(&mod,data,n,rom,rn)==1 && mod.original_sounds && mod.sound_replacements.count==1);free(data);
    CHECK(ssa_sound_bank_merge(&original,&mod.sound_replacements)==1);ssa_runtime_mod_free(&mod);
    CHECK(ssa_audio_init(a,rom,rn,48000)==1);ssa_audio_set_sound_bank(a,&original);CHECK(ssa_audio_play(a,7)==1);
    CHECK(ssa_audio_render(a,out,128)==1);for(i=0;i<128;++i)CHECK(out[2*i]==(i%32<16?8000:-8000) && out[2*i+1]==out[2*i]);
    CHECK(ssa_audio_music(a,4,0)==1 && ssa_audio_render(a,out,128)==1 && !peak(out,256));
    CHECK(ssa_audio_play(a,7)==1 && ssa_audio_render(a,out,128)==1 && peak(out,256)); /* Pause-menu requests keep their original policy. */
    CHECK(ssa_audio_music(a,5,0)==1);
    CHECK(ssa_audio_set_volume(a,0,0)==1 && ssa_audio_render(a,out,128)==1 && !peak(out,256));CHECK(ssa_audio_set_volume(a,100,100)==1);
    ssa_audio_reset(a);CHECK(ssa_audio_source(a,SSA_AUDIO_SOURCE_LOOP,7,123,NULL)==1);
    for(i=0;i<60;++i)CHECK(ssa_audio_render(a,out,800)==1);CHECK(players(a)==1 && peak(out,1600));
    CHECK(ssa_audio_source(a,SSA_AUDIO_SOURCE_RETIRE,7,123,NULL)>0 && !players(a));
    for(i=0;i<20;++i)CHECK(ssa_audio_play(a,7)==1);CHECK(players(a)==4); /* Authored per-sample cap. */
    ssa_audio_set_sound_bank(a,NULL);CHECK(!players(a) && ssa_audio_play(a,7)==1); /* Original fallback. */
    ssa_audio_reset(a);data=read_file(argv[3],&n);CHECK(ssa_runtime_mod_load(&mod,data,n,rom,rn)==1 && mod.campaign_sounds && mod.ambient_emitters);free(data);
    CHECK(mod.campaign.sounds.count==3 && mod.campaign.emitter_counts[0]==1 && mod.campaign.sound_events[0][0]==1);
    CHECK(ssa_audio_pcm(a,&mod.campaign.sounds.sounds[1],124,NULL,0)==1 && ssa_audio_render(a,out,128)==1);
    for(i=0;i<128;++i)CHECK(out[2*i]==-out[2*i+1] && abs(out[2*i])==8000);
    ssa_audio_reset(a);CHECK(ssa_audio_listen(a,&listener)==1 && ssa_audio_pcm(a,&mod.campaign.sounds.sounds[2],125,&point,512)==1);
    CHECK(ssa_audio_render(a,out,800)==1 && !peak(out,1600));point.x=0;
    CHECK(ssa_audio_pcm(a,&mod.campaign.sounds.sounds[2],125,&point,512)==1 && players(a)==1 && ssa_audio_render(a,out,800)==1 && peak(out,1600));
    for(i=126;i<129;++i)CHECK(ssa_audio_pcm(a,&mod.campaign.sounds.sounds[2],i,&point,512)==1);
    {double position=a->players[1].pcm_position;CHECK(players(a)==4 && ssa_audio_pcm(a,&mod.campaign.sounds.sounds[2],129,&point,512)==0);
        CHECK(a->players[1].pcm_position==position && players(a)==4);}
    CHECK(ssa_audio_music(a,9,0)>=0 && !players(a));
    ssa_audio_reset(a);ssa_runtime_mod_free(&mod);
    data=read_file(argv[4],&n);CHECK(ssa_runtime_mod_load(&mod,data,n,rom,rn)==1 && mod.campaign_sounds);free(data);ssa_runtime_mod_free(&mod);
    data=read_file(argv[5],&n);CHECK(ssa_runtime_mod_load(&mod,data,n,rom,rn)==1 && mod.campaign.sounds.count==64 && mod.campaign.emitter_counts[0]==16 && mod.sound_replacements.count==110);free(data);ssa_runtime_mod_free(&mod);
    for(i=6;i<(unsigned)argc;++i){data=read_file(argv[i],&n);CHECK(ssa_runtime_mod_load(&mod,data,n,rom,rn)==-1 && !mod.kind);free(data);}
    ssa_sound_bank_free(&original);free(a);free(rom);
    puts("PASS: sound admission, owned banks, exact mono/stereo PCM, original fallback, loops/retirement, pause/volume, voice limits, radius and terminal cleanup");return 0;
}
