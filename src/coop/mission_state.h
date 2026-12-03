#ifndef COOP_MISSION_STATE_H
#define COOP_MISSION_STATE_H
#include <stdint.h>

#define COOP_MISSION_OBJECTIVES 32u
enum { COOP_MISSION_HOST=1, COOP_MISSION_GUEST=2 };
enum { COOP_OBJECTIVE_ACTIVE=1, COOP_OBJECTIVE_DONE=2, COOP_OBJECTIVE_FAILED=3 };
typedef enum {
    COOP_MISSION_INVALID=0, COOP_MISSION_APPLIED, COOP_MISSION_UNCHANGED,
    COOP_MISSION_STALE, COOP_MISSION_NEED_SNAPSHOT, COOP_MISSION_CONFLICT,
    COOP_MISSION_FULL, COOP_MISSION_EXHAUSTED
} CoopMissionResult;

/* Canonical host-issued identities, agreed by both peers. connection_id MUST
   change on every reconnect; the verified checkpoint key MUST identify the
   loaded physical checkpoint, never missionPart, a load request or visual MVP.
   There is currently no production producer/transport for this scope. */
typedef struct {
    uint64_t session_id, connection_id;
    uint32_t world_generation, host_epoch;
    unsigned char checkpoint_key[32];
} CoopMissionScope;
typedef struct { uint32_t id, status, progress, goal; } CoopMissionObjective;
typedef struct {
    CoopMissionScope scope;
    uint64_t revision, baseline_id; /* Echoed resync nonce; zero for proactive host snapshots. */
    uint32_t count;
    CoopMissionObjective objectives[COOP_MISSION_OBJECTIVES];
} CoopMissionSnapshot;
typedef struct {
    CoopMissionScope scope;
    uint64_t base_revision, revision;
    CoopMissionObjective objective;
} CoopMissionDelta;
typedef struct {
    uint32_t role, bound, have_baseline, have_delta, needs_snapshot, baseline_exhausted;
    uint64_t acknowledged_revision;
    uint64_t baseline_serial, expected_baseline, accepted_baseline;
    CoopMissionSnapshot state;
    CoopMissionDelta last_delta;
} CoopMissionState;

/* Pure, single-owner coordinator: no engine calls, scripts, saves or sockets.
   Caller must withdraw immediately on loss of physical-world authorization.
   Initial guest baseline is mandatory, including when the host has zero goals.
   Inputs may not alias mutable state/output storage. No raw structs on wire. */
void CoopMissionInit(CoopMissionState *state, uint32_t role);
int CoopMissionScopeValid(const CoopMissionScope *scope);
int CoopMissionScopeEqual(const CoopMissionScope *a, const CoopMissionScope *b);
int CoopMissionObjectiveValid(const CoopMissionObjective *objective);
int CoopMissionSnapshotValid(const CoopMissionSnapshot *snapshot);
int CoopMissionDeltaValid(const CoopMissionDelta *delta);
void CoopMissionWithdraw(CoopMissionState *state);
int CoopMissionBind(CoopMissionState *state, const CoopMissionScope *scope);
/* Explicit host-only peer replacement within the SAME verified physical
   checkpoint. Preserve objective revision/data, reset delivery ACK/delta.
   Host-issued connection IDs must strictly increase within the session.
   Different physical epoch/key/session requires normal Bind and a new ledger. */
int CoopMissionHostRebind(CoopMissionState *state,const CoopMissionScope *scope);
int CoopMissionReady(const CoopMissionState *state);
/* Game-thread owner uses this after inbound overflow/loss. Allocates a new
   nonzero baseline ID, keeps diagnostic state, closes Ready until that exact
   reply. Repeated retries use RequestSnapshot without allocating another ID.
   Serial survives Withdraw/Bind; exhaustion fails closed until a new lifetime. */
int CoopMissionRequireSnapshot(CoopMissionState *state);
CoopMissionResult CoopMissionSet(CoopMissionState *state,
    const CoopMissionObjective *objective, CoopMissionDelta *out);
/* Host-only atomic frame batch:0..32 unique objective IDs. Empty/all-identical
   input is UNCHANGED. Any invalid/conflicting/full/exhausted item rolls back
   the entire batch, including revision/delta/ACK bookkeeping. No callbacks or
   allocation. Applied batches clear last_delta: publish a FULL snapshot, never
   the last individual delta. This does not verify local game events/scope. */
CoopMissionResult CoopMissionSetBatch(CoopMissionState *state,
    const CoopMissionObjective *objectives,uint32_t count);
int CoopMissionExport(const CoopMissionState *state, CoopMissionSnapshot *out);
CoopMissionResult CoopMissionReceiveSnapshot(CoopMissionState *state,
    const CoopMissionSnapshot *snapshot);
CoopMissionResult CoopMissionReceiveDelta(CoopMissionState *state,
    const CoopMissionDelta *delta);
/* Cumulative delivery bookkeeping only; ACK never changes mission progress. */
int CoopMissionAcknowledge(CoopMissionState *state,
    const CoopMissionScope *scope, uint64_t revision);
#endif
