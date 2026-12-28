#include "ssa/runtime_mod.h"
#include "ssa/audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Doom music line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned u16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static uint8_t *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);CHECK(p);
    CHECK(fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
int main(int argc,char **argv){SsaRuntimeMod mod={0};size_t rn,zn;uint8_t *rom,*zip;unsigned i;
    const unsigned order[9]={1,2,3,9,4,5,6,7,8};
    CHECK(argc==3);rom=read_file(argv[1],&rn);zip=read_file(argv[2],&zn);
    CHECK(ssa_runtime_mod_load(&mod,zip,zn,rom,rn)==1 && mod.xm_music && mod.campaign.count==9);
    for(i=0;i<9;++i){const uint8_t *data=mod.campaign.music[i];size_t n=mod.campaign.music_sizes[i],at=336;
        SsaXm *loop,*finish;SsaAudio *mixer=calloc(1,sizeof *mixer);unsigned p,rows=0,durations[256],frames,t,peak=0,clipped=0,late_loop=0,late_finish=0,silent=0,longest=0;
        double energy=0,stereo=0;char name[32];int16_t buffer[2048];
        sprintf(name,"Doom E1M%u",order[i]);CHECK(data && n && !memcmp(data+17,name,strlen(name)));
        sprintf(name,"doom-shareware:map/e1m%u",order[i]);CHECK(!strcmp(mod.campaign.map_ids[i],name));
        CHECK(mod.campaign.music_gain[i]==65536 && mod.campaign.music_repeat[i]==1);
        CHECK(ssa_xm_validate(data,n) && u16(data+68)==2 && u16(data+76)==1 && u16(data+78)==125);
        for(p=0;p<u16(data+70);++p){CHECK(at+9<=n);durations[p]=u16(data+at+5);at+=9+u16(data+at+7);}
        for(p=0;p<u16(data+64);++p)rows+=durations[data[80+p]];
        frames=rows*480;CHECK(frames>24000*60 && frames<24000*400);
        loop=ssa_xm_load(data,n,24000,1);finish=ssa_xm_load(data,n,24000,0);CHECK(loop && finish);
        for(t=0;t<frames+48000;++t){double a[2],b[2];unsigned ch,active=0;ssa_xm_sample(loop,a);ssa_xm_sample(finish,b);
            for(ch=0;ch<2;++ch){unsigned amplitude=(unsigned)fabs(a[ch]);if(amplitude>peak)peak=amplitude;
                if(amplitude>=32760)++clipped;if(amplitude>32)active=1;energy+=a[ch]*a[ch];
                if(t>frames+24000){late_loop|=amplitude;late_finish|=(unsigned)fabs(b[ch]);}}
            stereo+=fabs(a[0]-a[1]);silent=active?0:silent+1;if(silent>longest)longest=silent;
        }
        CHECK(peak>1000 && !clipped && late_loop && !late_finish && longest<24000*15 && stereo/(frames+48000)>10);
        ssa_xm_free(loop);ssa_xm_free(finish);
        /* Authored XM takes the independent music bus; effects still work at zero music volume. */
        CHECK(mixer && ssa_audio_init(mixer,rom,rn,24000)==1);loop=ssa_xm_load(data,n,24000,1);CHECK(loop);
        ssa_audio_set_xm(mixer,loop,1,1);CHECK(ssa_audio_render(mixer,buffer,1024)==1);
        CHECK(ssa_audio_set_volume(mixer,0,100)==1 && ssa_audio_play(mixer,2)==1 && ssa_audio_render(mixer,buffer,1024)==1);
        for(p=0,t=0;p<2048;++p)t|=(unsigned)abs(buffer[p]);CHECK(t);
        ssa_audio_reset(mixer);ssa_xm_free(loop);free(mixer);
        printf("PASS E1M%u: %.2fs, peak %u, rms %.2f, clipped %u, longest silence %.3fs; full decode, loop, finish, SFX bus\n",
            order[i],rows/50.0,peak,sqrt(energy/(2*(frames+48000))),clipped,longest/24000.0);fflush(stdout);
    }
    ssa_runtime_mod_free(&mod);free(zip);free(rom);return 0;
}
