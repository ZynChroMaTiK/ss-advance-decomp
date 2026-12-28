#include "ssa/presentation_schedule.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"schedule line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
int main(void)
{
    /* Tick/transition changes are visible immediately, even between PC draws.
     * An idle menu/GBA view never generates interpolation-only redraws. */
    for(unsigned mode=0;mode<2;++mode){
        CHECK(ssa_presentation_due(0,0,mode,1));
        CHECK(!ssa_presentation_due(0.001,0,mode,0));
        CHECK(ssa_presentation_due(10,0,mode,0)==(int)mode);
    }
    CHECK(ssa_presentation_due(1.0/240.0,0,1,0));
    CHECK(!ssa_presentation_due(1.0/240.0-0.000000001,0,1,0));
    /* A 3ms draw leaves ~1.167ms, not a fresh frame interval. A 6ms draw
     * is already late and must not sleep. An earlier simulation tick wins. */
    double wait=ssa_presentation_remaining(0.016,0.003,0,1);
    CHECK(fabs(wait-0.0011666666666666667)<1e-12);
    CHECK(ssa_presentation_wait_limit(ssa_presentation_remaining(0.016,0.006,0,1))==0);
    CHECK(ssa_presentation_remaining(0.0005,0.003,0,1)==0.0005);
    CHECK(ssa_presentation_remaining(-0.001,0.003,0,1)==-0.001);
    CHECK(ssa_presentation_remaining(0.016,0.003,0,0)==0.016);
    CHECK(ssa_presentation_wait_limit(1)==0.008);
    CHECK(ssa_presentation_wait_limit(0.001)==0.001);
    CHECK(ssa_presentation_wait_limit(-1)==0);
    /* Replay active/idle transitions, an overlong draw and a long stall at a
     * large uptime. Late presentation starts a new deadline, not catch-up
     * bursts; changing mode between draws preserves the pending deadline. */
    const struct {unsigned at,active,due,next;} timeline[]={
        {0,1,1,4},{1,1,0,4},{4,1,1,8},{24,1,1,28},{25,0,0,28},
        {28,0,1,44},{43,0,0,44},{44,1,1,48},{48,0,1,64},{500,1,1,504}
    };
    uint64_t origin=UINT64_C(1000000000000),next=0;
    for(unsigned i=0;i<sizeof timeline/sizeof timeline[0];++i){
        uint64_t now=origin+timeline[i].at;
        int due=ssa_coop_presentation_due(now,next);CHECK(due==(int)timeline[i].due);
        if(due)next=ssa_coop_presentation_next(now,timeline[i].active);
        CHECK(next==origin+timeline[i].next);
    }
    CHECK(ssa_coop_presentation_due(0,0));
    CHECK(ssa_coop_presentation_next(100,1)==104 && ssa_coop_presentation_next(104,0)==120);
    printf("{\"result\":\"pass\",\"checks\":%u}\n",checks);return 0;
}
