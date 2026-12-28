#ifndef SSA_LOAD_CONTROL_H
#define SSA_LOAD_CONTROL_H
/* Optional cooperative admission budget. Cancellation never publishes partial
 * ownership. Callback/context are borrowed only for this synchronous load. */
typedef struct SsaLoadControl {int (*proceed)(void *);void *context;} SsaLoadControl;
static inline int ssa_load_continue(const SsaLoadControl *c){return !c || !c->proceed || c->proceed(c->context);}
#endif
