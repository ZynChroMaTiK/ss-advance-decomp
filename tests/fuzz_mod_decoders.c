/* Standalone development process only. Production decoder objects are built
 * with ASan/UBSan and trace-pc; this transport/callback is not coverage-traced. */
#include "ssa/room_preview.h"
#include "ssa/xm.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t coverage[8192];
static int recording;
void __sanitizer_cov_trace_pc(void) {
    if(recording){uintptr_t pc=(uintptr_t)__builtin_return_address(0);
        unsigned bit=(unsigned)((pc>>4)^(pc>>16))&65535u;
        coverage[bit>>3]|=(uint8_t)(1u<<(bit&7));}
}
static uint32_t read32(const uint8_t *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int main(void){
    uint8_t header[8];setvbuf(stdout,NULL,_IONBF,0);
    while(fread(header,1,8,stdin)==8){
        uint32_t kind=read32(header),size=read32(header+4),accepted=0;
        if(kind>1 || size>8u*1024u*1024u)return 2;
        uint8_t *data=malloc(size?size:1);if(!data)return 3;
        if(fread(data,1,size,stdin)!=size){free(data);return 4;}
        memset(coverage,0,sizeof coverage);recording=1;
        if(!kind){SsaRoomPreview room={0};int result=ssa_room_preview_load(&room,data,size);
            accepted=result==1;
            /* Rejected inputs must not leave partially published ownership. */
            if(result!=1 && (room.loaded || room.map.data || room.textures.loaded))abort();
            ssa_room_preview_free(&room);
        }else{SsaXm *xm=ssa_xm_load(data,size,48000,0);accepted=xm!=NULL;
            if(xm){double sample[2];for(unsigned i=0;i<2048;++i)ssa_xm_sample(xm,sample);ssa_xm_free(xm);}}
        recording=0;free(data);
        uint8_t result[4]={(uint8_t)accepted,0,0,0};
        if(fwrite(result,1,4,stdout)!=4 || fwrite(coverage,1,sizeof coverage,stdout)!=sizeof coverage)return 5;
    }
    return ferror(stdin)?6:0;
}
