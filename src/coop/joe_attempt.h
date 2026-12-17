#ifndef COOP_JOE_ATTEMPT_H
#define COOP_JOE_ATTEMPT_H
#include "mission_pump.h"
#include "../game/restore_chain.h"

/* Single host game-thread adapter. NOT a physical-world verifier. No production
   provider yet. Only the independent physical-checkpoint/instance authority may
   issue this mapping, never a peer, a name, local generation or visual scope.
   One session + host_epoch + objective_id identifies one host goal instance.
   generation joins the grant to our local request; it is never transmitted. */
typedef struct {
    CoopMissionScope scope;
    uint32_t generation,objective_id;
} CoopJoeGrant;

typedef struct {
    CoopMissionState *host;
    CoopMissionPump *pump;
    const CoopRestoreChain *source;
    uint64_t session_id,revision,last_active_ms;
    uint32_t last_attempt,last_generation,open,player,objective_id;
    CoopMissionScope bound;
} CoopJoeAttempt;

/* Objects have fixed, separate addresses. Init once per quiescent host session.
   Call Request immediately after each new request (before backend reads).
   Zero = refused; otherwise return the new host epoch, NOT authorisation.
   On invalidation/authority loss, retire network tickets and call Withdraw
   before advancing transport. Peer loss alone uses PumpRetire, NOT Withdraw. */
int CoopJoeInit(CoopJoeAttempt *a,CoopMissionState *host,CoopMissionPump *pump,
    const CoopRestoreChain *source,uint64_t session_id);
uint32_t CoopJoeRequest(CoopJoeAttempt *a);
int CoopJoeWithdraw(CoopJoeAttempt *a);
/* Synchronous only: call after EACH observation while current, never replay
   cached observations into a newer grant. now_ms is the current sample tick.
   A missing grant retires a previously bound attempt; peer loss does not
   revoke the HOST's physical-world grant.
   Caller binds the host ledger only after external physical approval; a
   rejoin uses HostRebind and a fresh ticket before further publication.
   next is optional independently verified next goal, never inferred here.
   APPLIED = journal mutation only, not guest receipt, engine effect or reward. */
CoopMissionResult CoopJoeObserve(CoopJoeAttempt *a,const CoopJoeGrant *grant,
    uint64_t now_ms,const CoopMissionObjective *next);

/* Read-only display value, never a native quest or reward. A valid host
   record can be shown while the local engine still has the active goal.
   guest_grant maps the canonical host objective to THIS guest load, so its
   generation may differ from the host's. Zero => do not display. */
uint32_t CoopJoeGuestStatus(const CoopMissionState *guest,const CoopJoeGrant *guest_grant,
    const CoopRestoreChain *local,uint64_t now_ms);
#endif
