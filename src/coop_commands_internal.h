#ifndef SSA_COOP_COMMANDS_INTERNAL_H
#define SSA_COOP_COMMANDS_INTERNAL_H
#include "ssa/coop_commands.h"
/* Validate a standalone guest row without allocating or changing a live round. */
int ssa_coop_commands_input_valid(unsigned,uint32_t,uint32_t,unsigned,const void *,size_t);
#endif
