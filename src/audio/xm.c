#include "ssa/xm.h"
#include "xmp.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
struct SsaXm {xmp_context context;int16_t samples[512*2];unsigned at,repeat,ended;};
static unsigned rd16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
SsaXm *ssa_xm_load(const void *data,size_t size,unsigned rate,unsigned repeat){
    const uint8_t *p=data;SsaXm *x;struct xmp_module_info info;
    if(!p || size<336 || size>8u*1024u*1024u || rate<8000 || rate>96000 || repeat>1 ||
       memcmp(p,"Extended Module: ",17) || p[37]!=26 || rd16(p+58)!=0x104 ||
       !rd16(p+64) || rd16(p+64)>256 || !rd16(p+68) || rd16(p+68)>32 || rd16(p+70)>256 || rd16(p+72)>128)return NULL;
    x=calloc(1,sizeof(*x));if(!x)return NULL;
    x->context=xmp_create_context();if(!x->context){free(x);return NULL;}
    if(xmp_load_module_from_memory(x->context,data,(long)size)<0)goto fail;
    xmp_get_module_info(x->context,&info);
    if(!info.mod || info.mod->chn>32 || info.mod->ins>128 || info.mod->smp>2048 ||
       xmp_start_player(x->context,(int)rate,0)<0)goto fail;
    xmp_set_player(x->context,XMP_PLAYER_INTERP,XMP_INTERP_LINEAR);
    x->repeat=repeat;x->at=512;return x;
fail:ssa_xm_free(x);return NULL;
}
void ssa_xm_free(SsaXm *x){if(x){if(x->context){xmp_end_player(x->context);xmp_release_module(x->context);xmp_free_context(x->context);}free(x);}}
int ssa_xm_validate(const void *p,size_t n){SsaXm *x=ssa_xm_load(p,n,48000,1);if(!x)return 0;ssa_xm_free(x);return 1;}
void ssa_xm_restart(SsaXm *x){if(x){xmp_restart_module(x->context);xmp_play_buffer(x->context,NULL,0,0);x->at=512;x->ended=0;}}
int ssa_xm_ended(const SsaXm *x){return !x || (x->ended && x->at==512);}
void ssa_xm_sample(SsaXm *x,double stereo[2]){
    stereo[0]=stereo[1]=0;if(!x || (x->ended && x->at==512))return;
    if(x->at==512){memset(x->samples,0,sizeof(x->samples));
        if(xmp_play_buffer(x->context,x->samples,sizeof(x->samples),x->repeat?0:1)<0)x->ended=1;
        x->at=0;
    }
    stereo[0]=x->samples[2*x->at];stereo[1]=x->samples[2*x->at+1];++x->at;
}
