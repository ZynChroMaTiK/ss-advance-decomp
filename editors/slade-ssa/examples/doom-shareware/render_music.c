/* Offline MUS-event renderer. Not linked into the game or mod loader.
 * Uses the repository's pinned MIT TinySoundFont and a user-supplied GM bank. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#define TSF_IMPLEMENTATION
#include "../../../../third_party/TinySoundFont/tsf.h"
static unsigned u16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static unsigned u32(const uint8_t *p){return u16(p)|u16(p+2)<<16;}
static int render(tsf *font,FILE *out,uint64_t *at,uint64_t end,unsigned rate,const unsigned mod[16]){
    float buffer[128*2];
    while(*at<end){unsigned i,n=(unsigned)(end-*at>128?128:end-*at);
        for(i=0;i<16;++i)if(mod[i])tsf_channel_set_tuning(font,(int)i,(float)(0.5*mod[i]/127.0*sin(6.283185307179586*5.0*(double)*at/rate)));
        tsf_render_float(font,buffer,(int)n,0);
        if(fwrite(buffer,sizeof(float)*2,n,out)!=n)return 0;*at+=n;
    }return 1;
}
int main(int argc,char **argv){FILE *in=NULL,*out=NULL;tsf *font=NULL;uint8_t header[20],event[12];
    unsigned rate,count,ticks,i,mod[16]={0};uint64_t at=0,end;int result=1;
    if(argc!=4){fprintf(stderr,"Usage: render_music bank.sf2 events.bin output.f32\n");return 2;}
    in=fopen(argv[2],"rb");if(!in || fread(header,1,20,in)!=20 || memcmp(header,"SSAMUS01",8))goto done;
    rate=u32(header+8);ticks=u32(header+12);count=u32(header+16);
    if(rate<8000 || rate>48000 || !ticks || ticks>140*900 || count>1000000)goto done;
    font=tsf_load_filename(argv[1]);if(!font)goto done;
    tsf_set_output(font,TSF_STEREO_INTERLEAVED,(int)rate,0.0f);
    for(i=0;i<16;++i)if(!tsf_channel_set_presetnumber(font,(int)i,0,i==15))goto done;
    out=fopen(argv[3],"wb");if(!out)goto done;
    for(i=0;i<count;++i){unsigned tick,kind,ch,a,b;
        if(fread(event,1,12,in)!=12)goto done;
        tick=u32(event);kind=u16(event+4);ch=u16(event+6);a=u16(event+8);b=u16(event+10);
        end=((uint64_t)tick*rate+70)/140;
        if(tick>ticks || end<at || ch>=16 || kind>4 || !render(font,out,&at,end,rate,mod))goto done;
        if(kind==0){if(a>127)goto done;tsf_channel_note_off(font,(int)ch,(int)a);}
        else if(kind==1){if(a>127 || b>127 || !tsf_channel_note_on(font,(int)ch,(int)a,b/127.0f))goto done;}
        else if(kind==2){if(a>16383 || !tsf_channel_set_pitchwheel(font,(int)ch,(int)a))goto done;}
        else if(kind==3){if(a>127 || b>127 || !tsf_channel_midi_control(font,(int)ch,(int)a,(int)b))goto done;
            if(a==1){mod[ch]=b;if(!b)tsf_channel_set_tuning(font,(int)ch,0);}}
        else if(b>127 || !tsf_channel_set_presetnumber(font,(int)ch,(int)b,ch==15))goto done;
    }
    if(fgetc(in)!=EOF || !render(font,out,&at,((uint64_t)ticks*rate+70)/140,rate,mod))goto done;
    result=0;printf("Rendered %u events, %.6f seconds, %u Hz stereo\n",count,ticks/140.0,rate);
done:if(in)fclose(in);if(out && fclose(out))result=1;if(font)tsf_close(font);
    if(result)fprintf(stderr,"Offline music conversion failed\n");return result;
}
