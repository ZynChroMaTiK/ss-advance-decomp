#include "../src/coop_internal.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
int main(void){SsaNativeGame *g=calloc(1,sizeof *g);SsaCoopPlayerSounds b={0};assert(g);g->player_count=16;g->coop_player_sounds=&b;
 for(unsigned i=0;i<16;++i){g->players[i].entity.body.x=(int32_t)i*65536;g->players[i].entity.body.y=INT32_MIN;g->players[i].entity.body.z=INT32_MAX;}
 for(unsigned i=0;i<256;++i){ssa_coop_player_sound(g,i%16,17,i%2);assert(b.count==i+1 && !b.error);}
 for(unsigned i=0;i<256;++i){assert(b.cues[i].player==i%16 && b.cues[i].point.x==(int32_t)(i%16)*65536 && b.cues[i].point.y==INT32_MIN && b.cues[i].point.z==INT32_MAX);}
 SsaCoopPlayerSounds saved=b;ssa_coop_player_sound(g,0,17,0);assert(b.count==256 && b.error);b.error=0;assert(!memcmp(&b,&saved,sizeof b));
 memset(&b,0,sizeof b);ssa_coop_player_sound(g,16,17,0);assert(b.error && !b.count);
 memset(&b,0,sizeof b);ssa_coop_player_sound(g,0,136,0);assert(b.error && !b.count);
 memset(&b,0,sizeof b);ssa_coop_player_sound(g,0,17,2);assert(b.error && !b.count);
 memset(&b,0,sizeof b);b.count=UINT32_MAX;ssa_coop_player_sound(g,0,17,0);assert(b.error && b.count==UINT32_MAX);
 g->coop_player_sounds=NULL;ssa_coop_player_sound(g,0,17,0);ssa_coop_player_sound(NULL,0,17,0);free(g);
 puts("PASS copied player sound capture:256 slots, overflow, invalid player/song/operation/count, disabled/null");return 0;}
