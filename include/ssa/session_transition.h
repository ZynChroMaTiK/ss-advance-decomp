#ifndef SSA_SESSION_TRANSITION_H
#define SSA_SESSION_TRANSITION_H
#include <stdint.h>
#include <stddef.h>
enum { SSA_SESSION_COUNTDOWN_SECONDS=10, SSA_SESSION_FADE_MS=500, SSA_SESSION_FADE_SCALE=255 };
static inline unsigned ssa_session_countdown(uint64_t deadline,uint64_t now)
{
    if(!deadline || now>=deadline)return 0;
    uint64_t left=deadline-now;return (unsigned)(left/1000+(left%1000!=0));
}
static inline unsigned ssa_transition_elapsed(uint64_t start,uint64_t now,unsigned duration)
{
    return now<=start?0:now-start>=duration?duration:(unsigned)(now-start);
}
static inline unsigned ssa_transition_gain(unsigned progress,unsigned duration,int incoming)
{
    if(progress>duration)progress=duration;
    return incoming?progress:duration-progress;
}
/* The same integer gain as the GPU composition path. No clock or world mutation. */
static inline void ssa_transition_pixels(uint32_t *pixels,size_t count,unsigned gain,unsigned scale)
{
    if(!scale || gain>=scale)return;
    for(size_t i=0;i<count;++i){uint32_t c=pixels[i];
        pixels[i]=((((c>>16)&255)*gain/scale)<<16)|((((c>>8)&255)*gain/scale)<<8)|((c&255)*gain/scale);
    }
}
#endif
