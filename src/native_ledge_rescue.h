#ifndef SSA_NATIVE_LEDGE_RESCUE_H
#define SSA_NATIVE_LEDGE_RESCUE_H
#include "ssa/native_game.h"
typedef struct SsaLedgePosition {int32_t x,y;int sector;unsigned alive;} SsaLedgePosition;
typedef struct SsaLedgeBefore {SsaLedgePosition players[SSA_MAX_PLAYERS];uint32_t tick;unsigned enabled;} SsaLedgeBefore;
void ssa_native_ledge_capture(const SsaNativeGame *,SsaLedgeBefore *);
int ssa_native_ledge_step(SsaNativeGame *,const SsaLedgeBefore *,const SsaSectorMoverOps *,const SsaScriptSpawnOps *);
#endif
