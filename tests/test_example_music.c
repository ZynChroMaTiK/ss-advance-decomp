/* Offline example-track decode and listening previews; never opens audio devices. */
#include "ssa/xm.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"example music line%d: %s\n",__LINE__,#x);return 1;}}while(0)
static void word(FILE *f,uint32_t v,unsigned n){while(n--){fputc(v&255,f);v>>=8;}}
int main(int argc,char **argv){FILE *in,*out;uint8_t *bytes;long n;SsaXm *xm;unsigned i,frames,peak=0,clipped=0,silent=0,longest=0;double energy=0,stereo=0;
    unsigned silence_limit=argc==5?(unsigned)atoi(argv[4]):2;
    CHECK((argc==4 || argc==5) && silence_limit>0 && silence_limit<=15);
    frames=(unsigned)atoi(argv[3])*24000;CHECK(frames && frames<=24000*900);
    in=fopen(argv[1],"rb");CHECK(in && !fseek(in,0,SEEK_END));n=ftell(in);CHECK(n>0);rewind(in);
    bytes=malloc((size_t)n);CHECK(bytes && fread(bytes,1,(size_t)n,in)==(size_t)n);fclose(in);
    CHECK(ssa_xm_validate(bytes,(size_t)n));xm=ssa_xm_load(bytes,(size_t)n,24000,1);free(bytes);CHECK(xm);
    out=fopen(argv[2],"wb");CHECK(out);fwrite("RIFF",1,4,out);word(out,36+frames*4,4);fwrite("WAVEfmt ",1,8,out);
    word(out,16,4);word(out,1,2);word(out,2,2);word(out,24000,4);word(out,96000,4);word(out,4,2);word(out,16,2);
    fwrite("data",1,4,out);word(out,frames*4,4);
    for(i=0;i<frames;++i){double pair[2];unsigned ch,active=0;ssa_xm_sample(xm,pair);
        for(ch=0;ch<2;++ch){int sample=(int)pair[ch];unsigned amplitude=(unsigned)abs(sample);
            if(amplitude>peak)peak=amplitude;if(amplitude>=32760)++clipped;if(amplitude>16)active=1;
            energy+=pair[ch]*pair[ch];word(out,(uint16_t)(int16_t)sample,2);}
        stereo+=fabs(pair[0]-pair[1]);silent=active?0:silent+1;if(silent>longest)longest=silent;
    }
    CHECK(!fclose(out));ssa_xm_free(xm);
    printf("{\"frames\":%u,\"rate\":24000,\"peak\":%u,\"rms\":%.2f,\"clipped\":%u,\"stereo_difference\":%.2f,\"longest_silence_seconds\":%.4f}\n",frames,peak,sqrt(energy/(2*frames)),clipped,stereo/frames,longest/24000.0);
    /* Full compositions can have intentional rests/tails. Callers may name a
     * bounded allowance; always report the measured silence, never conceal it. */
    CHECK(peak>1000 && !clipped && stereo/frames>10 && longest<24000*silence_limit);return 0;
}
