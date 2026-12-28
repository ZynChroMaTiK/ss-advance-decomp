#ifndef SSA_COOP_COMMANDS_H
#define SSA_COOP_COMMANDS_H
#include "ssa/coop_preview.h"

/* Private transport-independent single-round sequencer. No socket, world,
 * admission, timeout, checksum or lifecycle authority. Serialize all calls. */
enum { SSA_COOP_COMMAND_HEADER=20, SSA_COOP_COMMAND_ROW=8,SSA_COOP_COMMAND_EXTENDED_ROW=12,
       SSA_COOP_COMMAND_MESSAGE=20+12*SSA_MAX_PLAYERS };
/* Returns the strict row size for either supported version, or0. */
unsigned ssa_coop_commands_row_size(const void *,size_t);
enum { SSA_COOP_COMMAND_WAITING, SSA_COOP_COMMAND_READY, SSA_COOP_COMMAND_TAKEN,
       SSA_COOP_COMMAND_EXHAUSTED, SSA_COOP_COMMAND_FAILED };
enum { SSA_COOP_COMMAND_OK, SSA_COOP_COMMAND_PROTOCOL, SSA_COOP_COMMAND_LOCAL };
typedef struct SsaCoopCommands SsaCoopCommands;
typedef struct SsaCoopCommandInfo {
    uint32_t generation,tick;
    unsigned players,local,state,failure;
} SsaCoopCommandInfo;
/* Fixed full authored roster1..16, host slot0; generation nonzero, tick<MAX.
 * Epoch changes require a new object after separate lifecycle agreement. */
SsaCoopCommands *ssa_coop_commands_open(unsigned players,unsigned local,uint32_t generation,uint32_t tick);
void ssa_coop_commands_close(SsaCoopCommands *);
SsaCoopCommandInfo ssa_coop_commands_info(const SsaCoopCommands *);
/* Copy once per round. 1 accepted,0 already submitted (caller retains new edges),
 * -1 invalid/terminal. Invalid local calls leave state unchanged. No normalization. */
int ssa_coop_commands_submit(SsaCoopCommands *,const SsaCoopMoveCommand *);
/* Peek a stable pending reliable message for canonical destination slot.
 * 1 copied,0 none,-1 invalid/capacity; output and size unchanged unless1.
 * Call sent ONLY after this exact message was queued successfully. Backpressure
 * must retain it; no datagrams, synthesized input or skipping absent players. */
int ssa_coop_commands_outgoing(const SsaCoopCommands *,unsigned peer,void *,size_t capacity,size_t *size);
int ssa_coop_commands_sent(SsaCoopCommands *,unsigned peer);
/* source is the canonical slot from admission's transport mapping, NOT an
 * untrusted packet claim. Ordered reliable messages only. Invalid, duplicate,
 * wrong-epoch or unexpected messages latch the first protocol failure. Entire
 * bundle validates before publication, including echo of the guest's own input. */
int ssa_coop_commands_receive(SsaCoopCommands *,unsigned source,const void *,size_t);
/* 1 canonical full batch copied once,0 waiting/already taken,-1 invalid/terminal.
 * Host waits until every guest bundle is queued; guest waits for its bundle.
 * Output unchanged unless1. Neither take nor commit executes native gameplay. */
int ssa_coop_commands_take(SsaCoopCommands *,SsaCoopMoveCommand *,unsigned count);
/* Call only after the matching native tick commits. Paused/rejected execution
 * retains the taken batch for caller retry. Unexpected native failure -> fail.
 * Exact old token required; advance one tick only, never wrap UINT32_MAX.
 * A fatal gameplay tick may commit, but caller must then freeze this sequencer
 * until separately agreed lifecycle work; this component cannot infer death. */
int ssa_coop_commands_commit(SsaCoopCommands *,uint32_t generation,uint32_t tick);
void ssa_coop_commands_fail(SsaCoopCommands *);
#endif
