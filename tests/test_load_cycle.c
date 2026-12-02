#include "../src/game/load_cycle.h"
#include <stdio.h>
#define CHECK(x) do {if (!(x)) {fprintf(stderr,"load cycle FAIL line%d\n",__LINE__); return 1;}} while (0)
int main(void) {
    CoopLoadCycle cycle = {0};
    CHECK(!CoopLoadCycleObserve(NULL,32));
    CHECK(!CoopLoadCycleObserve(&cycle,33));
    CHECK(cycle.starts == 0 && cycle.phase == COOP_LOAD_UNOBSERVED);
    unsigned int initial[] = {32,9,10,13,33};
    for (unsigned int i=0; i<sizeof(initial)/sizeof(initial[0]); ++i)
        CoopLoadCycleObserve(&cycle,initial[i]);
    CHECK(cycle.starts == 1 && cycle.phase == COOP_LOAD_FINISH_OBSERVED);
    CHECK(!CoopLoadCycleObserve(&cycle,33));
    unsigned int ignored[] = {3,4,5,7,19,27,34,35,0,UINT32_MAX};
    for (unsigned int i=0; i<sizeof(ignored)/sizeof(ignored[0]); ++i)
        CHECK(!CoopLoadCycleObserve(&cycle,ignored[i]));
    CHECK(CoopLoadCycleObserve(&cycle,32));
    CHECK(cycle.starts == 2 && cycle.phase == COOP_LOAD_START_OBSERVED);
    CHECK(CoopLoadCycleObserve(&cycle,33));
    CHECK(cycle.starts == 2 && cycle.phase == COOP_LOAD_FINISH_OBSERVED);
    CHECK(CoopLoadCycleObserve(&cycle,10));
    CHECK(cycle.starts == 2 && cycle.phase == COOP_LOAD_WITHDRAWN);
    CHECK(!CoopLoadCycleObserve(&cycle,33));
    /* Another start while loading gets a new diagnostic value; never reuse. */
    CHECK(CoopLoadCycleObserve(&cycle,32));
    CHECK(CoopLoadCycleObserve(&cycle,32));
    CHECK(cycle.starts == 4 && cycle.phase == COOP_LOAD_START_OBSERVED);
    CHECK(CoopLoadCycleObserve(&cycle,33));
    CHECK(CoopLoadCycleObserve(&cycle,9));
    CHECK(cycle.starts == 4 && cycle.phase == COOP_LOAD_WITHDRAWN);
    CHECK(!CoopLoadCycleObserve(&cycle,33));
    unsigned int closes[] = {11,12,14,39};
    for (unsigned int i=0; i<sizeof(closes)/sizeof(closes[0]); ++i) {
        CoopLoadCycleObserve(&cycle,32);
        CHECK(CoopLoadCycleObserve(&cycle,closes[i]));
        CHECK(cycle.phase == COOP_LOAD_WITHDRAWN);
        CHECK(!CoopLoadCycleObserve(&cycle,33));
        CHECK(cycle.phase == COOP_LOAD_WITHDRAWN);
    }
    cycle.starts = UINT32_MAX-1;
    CHECK(CoopLoadCycleObserve(&cycle,32));
    CHECK(cycle.starts == UINT32_MAX && cycle.phase == COOP_LOAD_START_OBSERVED);
    CHECK(CoopLoadCycleObserve(&cycle,33));
    CHECK(CoopLoadCycleObserve(&cycle,32));
    CHECK(cycle.starts == UINT32_MAX && cycle.phase == COOP_LOAD_EXHAUSTED);
    for (unsigned int event=0; event<40; ++event)
        CHECK(!CoopLoadCycleObserve(&cycle,event));
    CHECK(cycle.starts == UINT32_MAX && cycle.phase == COOP_LOAD_EXHAUSTED);
    puts("load cycle: initial/reload/withdraw/duplicates/unpaired/overflow PASS");
    return 0;
}
