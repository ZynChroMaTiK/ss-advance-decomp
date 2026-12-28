#ifndef SSA_COOP_AGREEMENT_INTERNAL_H
#define SSA_COOP_AGREEMENT_INTERNAL_H
#include "ssa/coop_agreement.h"
#include "ssa/net.h"
#include "ssa/coop_lobby.h"
/* Internal command-stream variant. Accepts a canonical v1 snapshot, upgrades
 * its copied wire descriptor/domain, and retains the admitted slot mapping. */
#define SSA_COOP_STREAM_PROTOCOL UINT32_C(0x53434f02)
#define SSA_COOP_CHECKED_PROTOCOL UINT32_C(0x53434f04)
SsaCoopAgreement *ssa_coop_checked_stream_lobby(SsaCoopLobby *,const SsaCoopAgreementDescriptor *,uint64_t);
SsaCoopAgreement *ssa_coop_checked_stream(const char *,uint16_t,const SsaCoopAgreementDescriptor *,unsigned,uint64_t);
SsaCoopAgreement *ssa_coop_stream_host(uint16_t,const SsaCoopAgreementDescriptor *,uint64_t);
SsaCoopAgreement *ssa_coop_stream_join(const char *,uint16_t,const SsaCoopAgreementDescriptor *,unsigned,uint64_t);
/*1 command message with canonical source in event.peer,0 none,-1 failed.
 * Only reliable commands after that peer's commit barrier may be returned. */
int ssa_coop_stream_poll(SsaCoopAgreement *,uint64_t,SsaNetEvent *);
int ssa_coop_stream_send(SsaCoopAgreement *,unsigned slot,const void *,size_t);
int ssa_coop_stream_ping(const SsaCoopAgreement *,unsigned player,unsigned *milliseconds);
#endif
