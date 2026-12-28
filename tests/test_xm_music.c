#include "ssa/audio.h"
#include "ssa/runtime_mod.h"
#include "ssa/settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"XM line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;void *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);
    CHECK(p && fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
static unsigned peak(const int16_t *p,unsigned n){unsigned v=0;while(n--){unsigned a=(unsigned)abs(*p++);if(a>v)v=a;}return v;}
int main(int argc,char **argv){size_t rn,xn,n;uint8_t *rom,*xm,*data;SsaXm *x,*y;SsaAudio *a=calloc(1,sizeof(*a));
    int16_t samples[4800*2],reference[4800*2];unsigned i;double pair[2];SsaRuntimeMod mod={0};SsaCampaignPreview c={0};
    SsaSettings s=SSA_SETTINGS_DEFAULT,t;uint8_t encoded[16];
    CHECK(argc>=6 && a);rom=read_file(argv[1],&rn);xm=read_file(argv[2],&xn);
    CHECK(ssa_xm_validate(xm,xn));for(i=0;i<336;++i)CHECK(!ssa_xm_validate(xm,i));
    xm[68]=33;CHECK(!ssa_xm_validate(xm,xn));xm[68]=2;
    x=ssa_xm_load(xm,xn,48000,1);y=ssa_xm_load(xm,xn,48000,1);CHECK(x && y);
    CHECK(ssa_audio_init(a,rom,rn,48000)==1);ssa_audio_set_xm(a,x,1,1);
    CHECK(ssa_audio_render(a,samples,4800)==1 && peak(samples,9600)>100);
    for(i=0;i<4800;++i){ssa_xm_sample(y,pair);reference[2*i]=(int16_t)pair[0];reference[2*i+1]=(int16_t)pair[1];}
    CHECK(!memcmp(samples,reference,sizeof(samples)));
    CHECK(ssa_audio_music(a,4,0)==1);CHECK(ssa_audio_render(a,samples,4800)==1 && !peak(samples,9600));
    CHECK(ssa_audio_music(a,5,0)==1);CHECK(ssa_audio_render(a,samples,4800)==1);
    for(i=0;i<4800;++i){ssa_xm_sample(y,pair);reference[2*i]=(int16_t)pair[0];reference[2*i+1]=(int16_t)pair[1];}
    CHECK(!memcmp(samples,reference,sizeof(samples))); /* Pause did not advance XM. */
    CHECK(ssa_audio_set_volume(a,0,100)==1 && ssa_audio_render(a,samples,4800)==1 && !peak(samples,9600));
    CHECK(ssa_audio_play(a,2)==1 && ssa_audio_render(a,samples,4800)==1 && peak(samples,9600)); /* Independent SFX bus. */
    CHECK(ssa_audio_play(a,0x6f)==0);a->muted=1;
    CHECK(ssa_audio_render(a,samples,4800)==1 && !peak(samples,9600));a->muted=0;
    ssa_audio_reset(a);ssa_xm_free(x);ssa_xm_free(y);
    x=ssa_xm_load(xm,xn,48000,0);y=ssa_xm_load(xm,xn,48000,1);CHECK(x && y);
    {unsigned repeat_peak=0,finished_peak=0;
        for(i=0;i<48000*9;++i){double loop[2];ssa_xm_sample(x,pair);ssa_xm_sample(y,loop);
            if(i>=48000*8){finished_peak|=(unsigned)abs((int)pair[0]);repeat_peak|=(unsigned)abs((int)loop[0]);}}
        CHECK(!finished_peak && repeat_peak);
    }
    ssa_xm_free(x);ssa_xm_free(y);
    x=ssa_xm_load(xm,xn,48000,1);CHECK(x);ssa_audio_set_xm(a,x,1,1);
    CHECK(ssa_audio_set_volume(a,100,100)==1 && ssa_audio_fade(a,1)==1);
    CHECK(ssa_audio_render(a,samples,4800)==1);
    for(i=0;i<20;++i)CHECK(ssa_audio_render(a,samples,4800)==1);
    CHECK(!peak(samples,9600));ssa_audio_reset(a);ssa_xm_free(x);
    ssa_audio_set_xm(a,NULL,1,1);CHECK(ssa_audio_music(a,2,0)==0);
    CHECK(ssa_audio_render(a,samples,4800)==1 && !peak(samples,9600));
    s.music_style=SSA_MUSIC_XM;CHECK(ssa_settings_encode(&s,encoded,16)==1 && encoded[3]==26);
    CHECK(ssa_settings_decode(&t,encoded,16)==1 && t.music_style==SSA_MUSIC_XM);
    data=read_file(argv[3],&n);CHECK(ssa_runtime_mod_load(&mod,data,n,rom,rn)==1 && mod.xm_music && mod.campaign.music_sizes[0]==xn);
    free(data);ssa_runtime_mod_free(&mod);
    data=read_file(argv[4],&n);CHECK(ssa_campaign_preview_load(&c,data,n)==1 && c.xm_music && c.music_sizes[0]==xn);free(data);ssa_campaign_preview_free(&c);
    data=read_file(argv[5],&n);CHECK(ssa_runtime_mod_load(&mod,data,n,rom,rn)==1 && mod.xm_music);free(data);ssa_runtime_mod_free(&mod);
    for(i=6;i<(unsigned)argc;++i){data=read_file(argv[i],&n);CHECK(ssa_runtime_mod_load(&mod,data,n,rom,rn)==-1 && !mod.kind && !mod.campaign.storage);free(data);}
    free(a);free(xm);free(rom);puts("PASS: XM decode, exact PCM, pause/resume, volume, mute, independent effects, persistence, campaign and linked package validation");return 0;
}
