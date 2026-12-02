#ifndef COOP_LOAD_CYCLE_H
#define COOP_LOAD_CYCLE_H
#include <stdint.h>

typedef enum {
    COOP_LOAD_UNOBSERVED = 0,
    COOP_LOAD_START_OBSERVED,
    COOP_LOAD_FINISH_OBSERVED,
    COOP_LOAD_WITHDRAWN,
    COOP_LOAD_EXHAUSTED
} CoopLoadPhase;
typedef struct {
    uint32_t starts;
    CoopLoadPhase phase;
} CoopLoadCycle;

/* Local game-owner diagnostic only. Zero initialization starts a new owner
   lifetime; never reset a live owner to reuse counter values. A start event
   advances even for the same mission. Duplicate starts cannot be distinguished
   from a real reload. Finish callbacks have no correlation token, so this does
   NOT establish causal pairing, loaded script readiness, checkpoint identity,
   canonical host generation, world authority or permission to apply anything.
   Exhaustion is sticky. No engine calls, clock, allocation or shared ownership. */
int CoopLoadCycleObserve(CoopLoadCycle *cycle, unsigned int event_id);
#endif
