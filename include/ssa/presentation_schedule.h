#ifndef SSA_PRESENTATION_SCHEDULE_H
#define SSA_PRESENTATION_SCHEDULE_H
#include <stdint.h>
/* Presentation policy only. Simulation and network clocks remain with their
 * owners. Solo/arena uses QPC seconds; co-op retains its millisecond deadline.
 * Deadlines start at draw/service entry so rendering time is never added to
 * the requested interval. These intentionally preserve the existing cadences. */
enum {SSA_PRESENT_PC_HZ=240,SSA_PRESENT_COOP_ACTIVE_MS=4,SSA_PRESENT_COOP_IDLE_MS=16};
#define SSA_PRESENT_NETWORK_POLL_SECONDS 0.001
static inline int ssa_presentation_due(double now,double drawn_at,int smooth,int changed)
{return changed || (smooth && now-drawn_at>=1.0/SSA_PRESENT_PC_HZ);}
static inline double ssa_presentation_remaining(double tick_remaining,double now,double drawn_at,int smooth)
{
    if(smooth){double remaining=drawn_at+1.0/SSA_PRESENT_PC_HZ-now;
        if(remaining<tick_remaining)return remaining;}
    return tick_remaining;
}
static inline double ssa_presentation_wait_limit(double seconds)
{return seconds<=0?0:seconds>0.008?0.008:seconds;}
static inline int ssa_coop_presentation_due(uint64_t now,uint64_t next)
{return now>=next;}
static inline uint64_t ssa_coop_presentation_next(uint64_t now,int active)
{return now+(active?SSA_PRESENT_COOP_ACTIVE_MS:SSA_PRESENT_COOP_IDLE_MS);}
#endif
