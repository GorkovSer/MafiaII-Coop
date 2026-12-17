#include "joe_attempt.h"
#include <string.h>

int CoopJoeInit(CoopJoeAttempt *a,CoopMissionState *host,CoopMissionPump *pump,
    const CoopRestoreChain *source,uint64_t session_id) {
    if(!a || !host || !pump || !source || !session_id || host->bound ||
       host->role!=COOP_MISSION_HOST || pump->active || pump->owner ||
       source->phase!=COOP_CHAIN_CLOSED) return 0;
    memset(a,0,sizeof(*a));
    a->host=host;a->pump=pump;a->source=source;a->session_id=session_id;
    a->last_generation=source->generation;
    return 1;
}
int CoopJoeWithdraw(CoopJoeAttempt *a) {
    if(!a || !a->host || !a->source || !a->pump ||
       !CoopMissionPumpWithdraw(a->pump,a->host)) return 0;
    a->open=0;a->revision=0;a->last_active_ms=0;a->player=0;a->objective_id=0;
    memset(&a->bound,0,sizeof(a->bound));
    return 1;
}
uint32_t CoopJoeRequest(CoopJoeAttempt *a) {
    if(!a || !a->source) return 0;
    const CoopRestoreChain *r=a->source;
    /* A repeated callback is not a fresh request. A closed/failed request,
       including exhausted local or canonical generations, still retires. */
    if(r->generation==a->last_generation && r->phase==COOP_CHAIN_REQUESTED) return 0;
    if(!CoopJoeWithdraw(a) || r->generation<=a->last_generation) return 0;
    a->last_generation=r->generation;
    if(r->phase!=COOP_CHAIN_REQUESTED || a->last_attempt==UINT32_MAX) return 0;
    a->open=1;
    return ++a->last_attempt;
}
static int same_attempt(const CoopMissionScope *old,const CoopMissionScope *current) {
    if(CoopMissionScopeEqual(old,current)) return 1;
    return current->session_id==old->session_id && current->host_epoch==old->host_epoch &&
        current->connection_id>old->connection_id &&
        !memcmp(current->checkpoint_key,old->checkpoint_key,32);
}
CoopMissionResult CoopJoeObserve(CoopJoeAttempt *a,const CoopJoeGrant *g,
    uint64_t now,const CoopMissionObjective *next) {
    if(!a || !a->source || !a->pump || !a->host || a->pump->active ||
       a->host->role!=COOP_MISSION_HOST || a->pump->owner!=a->host)
        return COOP_MISSION_INVALID;
    const CoopRestoreChain *r=a->source;
    if(r->phase==COOP_CHAIN_CLOSED || r->generation!=a->last_generation) {
        CoopJoeWithdraw(a);return COOP_MISSION_STALE;
    }
    if(!g || !g->objective_id || !CoopMissionScopeValid(&g->scope)) {
        if(a->objective_id || a->host->bound) CoopJoeWithdraw(a);
        return COOP_MISSION_INVALID;
    }
    if(!a->open) return COOP_MISSION_INVALID;
    if(r->phase!=COOP_CHAIN_ACTIVE && r->phase!=COOP_CHAIN_FINISHED &&
       r->phase!=COOP_CHAIN_FAILED) {
        a->last_active_ms=0;
        return COOP_MISSION_INVALID;
    }
    if(!CoopMissionReady(a->host)) return COOP_MISSION_INVALID;
    if(g->generation!=a->last_generation || g->scope.host_epoch!=a->last_attempt ||
       g->scope.session_id!=a->session_id ||
       !CoopMissionScopeEqual(&g->scope,&a->host->state.scope) ||
       (a->objective_id && (a->objective_id!=g->objective_id ||
        !same_attempt(&a->bound,&g->scope)))) return COOP_MISSION_STALE;
    const CoopQuestTransition *tr=&r->transition;
    if(!CoopChainJoeFresh(r,now) || now!=tr->observed_ms) {
        CoopJoeWithdraw(a);return COOP_MISSION_INVALID;
    }
    if(a->objective_id && (a->player!=r->player || a->revision!=a->host->state.revision))
        return COOP_MISSION_STALE;
    /* Rebind must see a NEW active frame first; a delayed old completion
       cannot be re-labelled for a replacement connection. */
    if(a->objective_id && !CoopMissionScopeEqual(&a->bound,&g->scope) &&
       (r->phase!=COOP_CHAIN_ACTIVE || tr->observed_ms<=a->last_active_ms))
        return COOP_MISSION_STALE;
    CoopMissionResult result=COOP_MISSION_UNCHANGED;
    if(r->phase==COOP_CHAIN_ACTIVE) {
        if(next || (a->last_active_ms && tr->observed_ms<a->last_active_ms))
            return COOP_MISSION_INVALID;
        if(!a->objective_id) {
            /* Never adopt or overwrite a different producer's objective. */
            for(uint32_t i=0;i<a->host->state.count;++i)
                if(a->host->state.objectives[i].id==g->objective_id) return COOP_MISSION_CONFLICT;
            CoopMissionObjective active={g->objective_id,COOP_OBJECTIVE_ACTIVE,0,1};
            result=CoopMissionPumpSetBatch(a->pump,a->host,&g->scope,&active,1);
            if(result!=COOP_MISSION_APPLIED) return result;
            a->objective_id=g->objective_id;a->player=r->player;
            a->revision=a->host->state.revision;
        }
        a->last_active_ms=tr->observed_ms;
        a->bound=g->scope;
        return result;
    }
    /* A terminal already present at admission or a missed source sample
       cannot complete the host objective. Require the exact preceding frame. */
    if(!a->objective_id || !a->last_active_ms || r->terminal_from_ms!=a->last_active_ms ||
       tr->observed_ms<=a->last_active_ms || tr->observed_ms-a->last_active_ms>1000)
        return COOP_MISSION_STALE;
    result=CoopMissionPumpResolve(a->pump,a->host,&g->scope,a->revision,a->objective_id,
        r->phase==COOP_CHAIN_FINISHED ? COOP_OBJECTIVE_DONE : COOP_OBJECTIVE_FAILED,next);
    if(result==COOP_MISSION_APPLIED) a->open=0; /* Ledger persists for rejoin. */
    return result;
}

uint32_t CoopJoeGuestStatus(const CoopMissionState *guest,const CoopJoeGrant *grant,
    const CoopRestoreChain *local,uint64_t now) {
    if(!guest || guest->role!=COOP_MISSION_GUEST || !CoopMissionReady(guest) ||
       !grant || !grant->objective_id || !CoopChainJoeFresh(local,now) ||
       grant->generation!=local->generation || !CoopMissionSnapshotValid(&guest->state) ||
       !CoopMissionScopeEqual(&grant->scope,&guest->state.scope)) return 0;
    for(uint32_t i=0;i<guest->state.count;++i) {
        const CoopMissionObjective *o=&guest->state.objectives[i];
        if(o->id!=grant->objective_id) continue;
        if(o->goal!=1 || (o->status!=COOP_OBJECTIVE_DONE && o->progress) ||
           (local->phase==COOP_CHAIN_FAILED && o->status!=COOP_OBJECTIVE_FAILED) ||
           (local->phase==COOP_CHAIN_FINISHED && o->status!=COOP_OBJECTIVE_DONE))
            return 0;
        return o->status;
    }
    return 0;
}
