#ifndef SSA_ACHIEVEMENT_QUEUE_H
#define SSA_ACHIEVEMENT_QUEUE_H
#include "ssa/achievements.h"
/* Zero-initialized frontend state, never saved or sent over the network.
 * Each achievement can notify once during this App's lifetime. Keeping seen
 * bits after dequeue also suppresses duplicates of the currently visible toast.
 * The fixed capacity holds the entire catalogue, so no unlock can be dropped. */
typedef struct SsaAchievementQueue {
    uint64_t seen;
    unsigned ids[SSA_ACH_COUNT],head,count;
} SsaAchievementQueue;
static inline void ssa_achievement_queue_push(SsaAchievementQueue *q,uint64_t unlocked)
{
    unlocked&=~q->seen;
    if(!unlocked)return;
    /* Calls retain arrival order; simultaneous awards use catalogue order.
     * Iterating only live definitions also discards all retired/unknown bits. */
    for(unsigned row=0;row<SSA_ACH_COUNT && q->count<SSA_ACH_COUNT;++row){
        unsigned id=ssa_achievement_at(row)->id;
        uint64_t bit=UINT64_C(1)<<id;
        if(unlocked&bit){
            q->ids[(q->head+q->count)%SSA_ACH_COUNT]=id;
            ++q->count;q->seen|=bit;
        }
    }
}
static inline unsigned ssa_achievement_queue_peek(const SsaAchievementQueue *q)
{return q->count?q->ids[q->head]:SSA_ACH_ID_LIMIT;}
/* Commit only after the toast has been built successfully. */
static inline void ssa_achievement_queue_pop(SsaAchievementQueue *q)
{if(q->count){q->head=(q->head+1)%SSA_ACH_COUNT;--q->count;}}
#endif
