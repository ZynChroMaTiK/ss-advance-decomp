#include "ssa/coop_agreement.h"
#include "ssa/coop_session.h"
#include "preview_digest.h"
#include <string.h>
static void put(uint8_t *p,uint32_t v,unsigned n){for(unsigned i=0;i<n;++i)p[i]=(uint8_t)(v>>(8*i));}
int ssa_coop_agreement_describe(SsaCoopSession *s,SsaCoopAgreementDescriptor *out){
    SsaCoopSessionInfo info;SsaCoopMusicInfo music;SsaCoopAgreementDescriptor d={{0}};
    if(!out || ssa_coop_session_info(s,&info)!=1 || ssa_coop_session_music_info(s,&music)!=1 ||
       info.status!=SSA_COOP_SESSION_ACTIVE || info.tick || music.suspended || !info.player_lifecycle ||
       info.players<1 || info.players>SSA_MAX_PLAYERS || info.map>=16 || info.friendly_fire>1 ||
       info.generation!=2u+info.friendly_fire)return -1;
    /* Open starts at1; lifecycle adds1, optional Friendly fire adds1. Any retry,
     * advance or intervening rule history is outside fresh entry admission. */
    SsaNativeGame *g=ssa_coop_session_game(s);if(!g || !g->rom || g->rom_size!=0x800000)return -1;
    memcpy(d.bytes,"SSACNET1",8);put(d.bytes+8,SSA_COOP_NET_PROTOCOL,4);put(d.bytes+12,info.players,2);
    put(d.bytes+14,info.map,2);d.bytes[16]=(uint8_t)info.friendly_fire;d.bytes[17]=1;
    put(d.bytes+20,info.generation,4);memcpy(d.bytes+24,info.identity,32);
    ssa_preview_sha256(g->rom,g->rom_size,d.bytes+56);*out=d;return 1;
}
