#include "mission_state.h"
#include <string.h>

int CoopMissionScopeValid(const CoopMissionScope *s) {
    unsigned char any=0;
    if(!s || !s->session_id || !s->connection_id || !s->world_generation || !s->host_epoch) return 0;
    for(unsigned int i=0;i<32;++i) any|=s->checkpoint_key[i];
    return any!=0;
}
int CoopMissionScopeEqual(const CoopMissionScope *a,const CoopMissionScope *b) {
    return a && b && a->session_id==b->session_id && a->connection_id==b->connection_id &&
        a->world_generation==b->world_generation && a->host_epoch==b->host_epoch &&
        !memcmp(a->checkpoint_key,b->checkpoint_key,32);
}
int CoopMissionObjectiveValid(const CoopMissionObjective *o) {
    return o && o->id && o->goal && o->progress<=o->goal &&
        (o->status==COOP_OBJECTIVE_ACTIVE || o->status==COOP_OBJECTIVE_FAILED ||
        (o->status==COOP_OBJECTIVE_DONE && o->progress==o->goal));
}
static int objective_equal(const CoopMissionObjective *a,const CoopMissionObjective *b) {
    return a->id==b->id && a->status==b->status && a->progress==b->progress && a->goal==b->goal;
}
static unsigned int find(const CoopMissionSnapshot *s,uint32_t id) {
    for(unsigned int i=0;i<s->count;++i) if(s->objectives[i].id==id) return i;
    return s->count;
}
static int transition_valid(const CoopMissionObjective *old,const CoopMissionObjective *next) {
    /* A restart/new attempt needs a new verified scope or objective ID. */
    return old->status==COOP_OBJECTIVE_ACTIVE && old->goal==next->goal && next->progress>=old->progress;
}
static int begin_baseline(CoopMissionState *s) {
    s->needs_snapshot=1; s->expected_baseline=0;
    if(s->baseline_exhausted || s->baseline_serial==UINT64_MAX) {
        s->baseline_exhausted=1; return 0;
    }
    s->expected_baseline=++s->baseline_serial; return 1;
}
static CoopMissionResult resync(CoopMissionState *s,CoopMissionResult reason) {
    if(!s->needs_snapshot) begin_baseline(s);
    return reason;
}
void CoopMissionInit(CoopMissionState *s,uint32_t role) {
    if(!s) return;
    memset(s,0,sizeof(*s));
    if(role==COOP_MISSION_HOST || role==COOP_MISSION_GUEST) s->role=role;
}
void CoopMissionWithdraw(CoopMissionState *s) {
    if(!s) return;
    uint64_t serial=s->baseline_serial; uint32_t exhausted=s->baseline_exhausted;
    CoopMissionInit(s,s->role); s->baseline_serial=serial; s->baseline_exhausted=exhausted;
}
int CoopMissionBind(CoopMissionState *s,const CoopMissionScope *scope) {
    if(!s) return 0;
    if(!CoopMissionScopeValid(scope) || !s->role) {CoopMissionWithdraw(s); return 0;}
    if(s->role==COOP_MISSION_GUEST && s->baseline_exhausted) {CoopMissionWithdraw(s); return 0;}
    if(s->bound && CoopMissionScopeEqual(&s->state.scope,scope)) return 1;
    CoopMissionWithdraw(s);
    s->state.scope=*scope; s->bound=1;
    s->have_baseline=s->role==COOP_MISSION_HOST;
    if(s->role==COOP_MISSION_GUEST && !begin_baseline(s)) {CoopMissionWithdraw(s); return 0;}
    return 1;
}
int CoopMissionReady(const CoopMissionState *s) {
    return s && s->bound && s->have_baseline && !s->needs_snapshot;
}
int CoopMissionHostRebind(CoopMissionState *s,const CoopMissionScope *scope) {
    if(!s || s->role!=COOP_MISSION_HOST || !s->bound || !CoopMissionScopeValid(scope)) return 0;
    if(CoopMissionScopeEqual(&s->state.scope,scope)) return 1;
    const CoopMissionScope *old=&s->state.scope;
    if(scope->session_id!=old->session_id || scope->host_epoch!=old->host_epoch ||
        memcmp(scope->checkpoint_key,old->checkpoint_key,32) || scope->connection_id<=old->connection_id) return 0;
    s->state.scope=*scope; s->acknowledged_revision=0;
    s->have_delta=0; memset(&s->last_delta,0,sizeof(s->last_delta));
    return 1;
}
int CoopMissionRequireSnapshot(CoopMissionState *s) {
    if(!s || !s->bound || s->role!=COOP_MISSION_GUEST) return 0;
    return begin_baseline(s);
}
CoopMissionResult CoopMissionSet(CoopMissionState *s,const CoopMissionObjective *o,CoopMissionDelta *out) {
    if(out) memset(out,0,sizeof(*out));
    if(!s || !out || s->role!=COOP_MISSION_HOST || !s->bound || !CoopMissionObjectiveValid(o))
        return COOP_MISSION_INVALID;
    unsigned int index=find(&s->state,o->id);
    if(index<s->state.count) {
        if(objective_equal(&s->state.objectives[index],o)) return COOP_MISSION_UNCHANGED;
        if(!transition_valid(&s->state.objectives[index],o)) return COOP_MISSION_CONFLICT;
    } else if(index>=COOP_MISSION_OBJECTIVES) return COOP_MISSION_FULL;
    if(s->state.revision==UINT64_MAX) return COOP_MISSION_EXHAUSTED;
    CoopMissionDelta delta={0};
    delta.scope=s->state.scope; delta.base_revision=s->state.revision;
    delta.revision=s->state.revision+1; delta.objective=*o;
    s->state.objectives[index]=*o;
    if(index==s->state.count) ++s->state.count;
    s->state.revision=delta.revision; s->last_delta=delta; s->have_delta=1;
    *out=delta; return COOP_MISSION_APPLIED;
}
CoopMissionResult CoopMissionSetBatch(CoopMissionState *s,const CoopMissionObjective *items,uint32_t count) {
    if(!s || s->role!=COOP_MISSION_HOST || !s->bound || count>COOP_MISSION_OBJECTIVES ||
        (count && !items)) return COOP_MISSION_INVALID;
    for(uint32_t i=0;i<count;++i) {
        if(!CoopMissionObjectiveValid(&items[i])) return COOP_MISSION_INVALID;
        for(uint32_t j=0;j<i;++j)
            if(items[i].id==items[j].id) return COOP_MISSION_INVALID;
    }
    CoopMissionState staged=*s;
    uint32_t changed=0;
    for(uint32_t i=0;i<count;++i) {
        CoopMissionDelta ignored;
        CoopMissionResult result=CoopMissionSet(&staged,&items[i],&ignored);
        if(result==COOP_MISSION_APPLIED) ++changed;
        else if(result!=COOP_MISSION_UNCHANGED) return result;
    }
    if(!changed) return COOP_MISSION_UNCHANGED;
    staged.have_delta=0; memset(&staged.last_delta,0,sizeof(staged.last_delta));
    *s=staged;
    return COOP_MISSION_APPLIED;
}
int CoopMissionExport(const CoopMissionState *s,CoopMissionSnapshot *out) {
    if(!out) return 0;
    memset(out,0,sizeof(*out));
    if(!s || !s->bound || s->role!=COOP_MISSION_HOST) return 0;
    *out=s->state; return 1;
}
int CoopMissionSnapshotValid(const CoopMissionSnapshot *snapshot) {
    if(!snapshot || !CoopMissionScopeValid(&snapshot->scope) || snapshot->count>COOP_MISSION_OBJECTIVES ||
        snapshot->count>snapshot->revision || (!snapshot->count && snapshot->revision)) return 0;
    for(unsigned int i=0;i<snapshot->count;++i) {
        if(!CoopMissionObjectiveValid(&snapshot->objectives[i])) return 0;
        for(unsigned int j=0;j<i;++j)
            if(snapshot->objectives[j].id==snapshot->objectives[i].id) return 0;
    }
    return 1;
}
static int snapshot_equal(const CoopMissionSnapshot *a,const CoopMissionSnapshot *b) {
    if(a->count!=b->count) return 0;
    for(unsigned int i=0;i<a->count;++i) {
        unsigned int index=find(b,a->objectives[i].id);
        if(index==b->count || !objective_equal(&a->objectives[i],&b->objectives[index])) return 0;
    }
    return 1;
}
CoopMissionResult CoopMissionReceiveSnapshot(CoopMissionState *s,const CoopMissionSnapshot *snapshot) {
    if(!s || !snapshot || s->role!=COOP_MISSION_GUEST || !s->bound ||
        !CoopMissionSnapshotValid(snapshot) || !CoopMissionScopeEqual(&s->state.scope,&snapshot->scope)) return COOP_MISSION_INVALID;
    if(s->baseline_exhausted) return COOP_MISSION_EXHAUSTED;
    if(s->needs_snapshot) {
        if(!s->expected_baseline || snapshot->baseline_id!=s->expected_baseline) return COOP_MISSION_STALE;
    } else if(snapshot->baseline_id && snapshot->baseline_id!=s->accepted_baseline) return COOP_MISSION_STALE;
    if(s->have_baseline) {
        if(snapshot->revision<s->state.revision) return COOP_MISSION_STALE;
        if(snapshot->revision==s->state.revision) {
            if(!snapshot_equal(&s->state,snapshot)) return resync(s,COOP_MISSION_CONFLICT);
            s->needs_snapshot=0; s->expected_baseline=0;
            if(snapshot->baseline_id) s->accepted_baseline=snapshot->baseline_id;
            return COOP_MISSION_UNCHANGED;
        }
        /* Resync may skip revisions, never silently remove or regress goals. */
        for(unsigned int i=0;i<s->state.count;++i) {
            const CoopMissionObjective *old=&s->state.objectives[i];
            unsigned int index=find(snapshot,old->id);
            if(index==snapshot->count || (!objective_equal(old,&snapshot->objectives[index]) &&
                !transition_valid(old,&snapshot->objectives[index]))) return resync(s,COOP_MISSION_CONFLICT);
        }
    }
    s->state=*snapshot;
    s->state.baseline_id=0; /* A handshake nonce is not objective-state identity. */
    /* Ignore unpopulated tail bytes; do not make wire padding part of identity. */
    memset(s->state.objectives+s->state.count,0,
        (COOP_MISSION_OBJECTIVES-s->state.count)*sizeof(s->state.objectives[0]));
    s->have_baseline=1; s->have_delta=0; s->needs_snapshot=0;
    s->expected_baseline=0;
    if(snapshot->baseline_id) s->accepted_baseline=snapshot->baseline_id;
    memset(&s->last_delta,0,sizeof(s->last_delta));
    return COOP_MISSION_APPLIED;
}
int CoopMissionDeltaValid(const CoopMissionDelta *d) {
    return d && CoopMissionScopeValid(&d->scope) && CoopMissionObjectiveValid(&d->objective) &&
        d->base_revision!=UINT64_MAX && d->revision==d->base_revision+1;
}
CoopMissionResult CoopMissionReceiveDelta(CoopMissionState *s,const CoopMissionDelta *d) {
    if(!s || !d || s->role!=COOP_MISSION_GUEST || !s->bound ||
        !CoopMissionDeltaValid(d) || !CoopMissionScopeEqual(&s->state.scope,&d->scope)) return COOP_MISSION_INVALID;
    if(!s->have_baseline) return COOP_MISSION_NEED_SNAPSHOT;
    if(d->revision<s->state.revision) return COOP_MISSION_STALE;
    if(s->needs_snapshot) return COOP_MISSION_NEED_SNAPSHOT;
    if(d->revision==s->state.revision) {
        if(!s->have_delta) return COOP_MISSION_STALE;
        return d->base_revision==s->last_delta.base_revision &&
            objective_equal(&d->objective,&s->last_delta.objective) ?
            COOP_MISSION_UNCHANGED : resync(s,COOP_MISSION_CONFLICT);
    }
    if(d->base_revision!=s->state.revision) return resync(s,COOP_MISSION_NEED_SNAPSHOT);
    unsigned int index=find(&s->state,d->objective.id);
    if(index<s->state.count) {
        if(!transition_valid(&s->state.objectives[index],&d->objective)) return resync(s,COOP_MISSION_CONFLICT);
    } else if(index>=COOP_MISSION_OBJECTIVES) return resync(s,COOP_MISSION_FULL);
    s->state.objectives[index]=d->objective;
    if(index==s->state.count) ++s->state.count;
    s->state.revision=d->revision; s->last_delta=*d; s->have_delta=1;
    return COOP_MISSION_APPLIED;
}
int CoopMissionAcknowledge(CoopMissionState *s,const CoopMissionScope *scope,uint64_t revision) {
    if(!s || !scope || !s->bound || s->role!=COOP_MISSION_HOST ||
        !CoopMissionScopeEqual(&s->state.scope,scope) || revision>s->state.revision ||
        revision<s->acknowledged_revision) return 0;
    s->acknowledged_revision=revision; return 1;
}
