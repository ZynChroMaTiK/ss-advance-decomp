#ifndef SSA_XM_H
#define SSA_XM_H
#include <stddef.h>
typedef struct SsaXm SsaXm;
/* Owned, bounded XM-only decoder. All calls on one thread (audio mutex on Windows). */
SsaXm *ssa_xm_load(const void *,size_t,unsigned rate,unsigned repeat);
int ssa_xm_validate(const void *,size_t);
void ssa_xm_free(SsaXm *);
void ssa_xm_sample(SsaXm *,double stereo[2]);
void ssa_xm_restart(SsaXm *);
int ssa_xm_ended(const SsaXm *);
#endif
