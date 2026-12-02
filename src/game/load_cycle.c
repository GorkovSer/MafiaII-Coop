#include "load_cycle.h"

int CoopLoadCycleObserve(CoopLoadCycle *cycle, unsigned int event_id) {
    if (!cycle || cycle->phase == COOP_LOAD_EXHAUSTED) return 0;
    CoopLoadPhase previous = cycle->phase;
    if (event_id == 32) {
        if (cycle->starts == UINT32_MAX) cycle->phase = COOP_LOAD_EXHAUSTED;
        else {
            ++cycle->starts;
            cycle->phase = COOP_LOAD_START_OBSERVED;
        }
        return 1;
    }
    if (event_id == 33 && cycle->phase == COOP_LOAD_START_OBSERVED)
        cycle->phase = COOP_LOAD_FINISH_OBSERVED;
    else if (event_id == 11 || event_id == 12 || event_id == 14 || event_id == 39)
        cycle->phase = COOP_LOAD_WITHDRAWN;
    else if ((event_id == 9 || event_id == 10) &&
             cycle->phase != COOP_LOAD_START_OBSERVED)
        cycle->phase = COOP_LOAD_WITHDRAWN;
    /* Initial load32 -> before_open9 -> open10 -> init13 -> finish33 is
       observed in the pinned game. Those intermediate events do not retire
       the start. An open without a pending start withdraws old observations.
       Reload32 -> finish33 can occur without another mission_open. */
    return previous != cycle->phase;
}
