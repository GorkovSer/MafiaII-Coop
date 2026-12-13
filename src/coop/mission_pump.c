#include "mission_pump.h"
#include <string.h>

void CoopMissionPumpInit(CoopMissionPump *p) {if(p) memset(p,0,sizeof(*p));}
static int owns(CoopMissionPump *p,CoopMissionState *s) {
    if(!p->owner) p->owner=s;
    return p->owner==s;
}
static void clear_transport(CoopMissionPump *p) {
    p->authorization_ticket=0; p->have_scope=0;
    memset(&p->scope,0,sizeof(p->scope)); memset(&p->pending,0,sizeof(p->pending));
}
static void sync_requests(CoopMissionPump *p,const CoopMissionState *s) {
    if(s->role!=COOP_MISSION_HOST) return;
    if(!p->have_request_scope || !CoopMissionScopeEqual(&p->request_scope,&s->state.scope)) {
        p->request_scope=s->state.scope; p->request_floor=0; p->have_request_scope=1;
    }
    if(p->pending.present && p->pending.packet.type==COOP_MISSION_SNAPSHOT &&
        CoopMissionScopeEqual(&p->pending.packet.payload.snapshot.scope,&s->state.scope) &&
        p->pending.packet.payload.snapshot.baseline_id>p->request_floor)
        p->request_floor=p->pending.packet.payload.snapshot.baseline_id;
}
static int snapshot(CoopMissionPump *p,const CoopMissionState *s) {
    uint64_t baseline_id=0;
    if(p->pending.present && p->pending.packet.type==COOP_MISSION_SNAPSHOT &&
        CoopMissionScopeEqual(&p->pending.packet.payload.snapshot.scope,&s->state.scope))
        baseline_id=p->pending.packet.payload.snapshot.baseline_id;
    memset(&p->pending,0,sizeof(p->pending));
    p->pending.packet.type=COOP_MISSION_SNAPSHOT;
    if(!CoopMissionExport(s,&p->pending.packet.payload.snapshot)) {
        memset(&p->pending,0,sizeof(p->pending)); return 0;
    }
    p->pending.packet.payload.snapshot.baseline_id=baseline_id;
    p->pending.present=1; return 1;
}
static int recover(CoopMissionPump *p,CoopMissionState *s) {
    if(s->role==COOP_MISSION_HOST) return snapshot(p,s);
    if(!CoopMissionRequireSnapshot(s)) return 0;
    return CoopMissionRequestSnapshot(s,&p->pending);
}
int CoopMissionPumpRequest(CoopMissionPump *p,CoopMissionState *s) {
    if(!p || !s || p->active || s->role!=COOP_MISSION_GUEST || !owns(p,s)) return 0;
    return recover(p,s);
}
int CoopMissionPumpWithdraw(CoopMissionPump *p,CoopMissionState *s) {
    if(!p || !s || p->active || !owns(p,s)) return 0;
    CoopMissionWithdraw(s); clear_transport(p);
    p->request_floor=0; p->have_request_scope=0;
    memset(&p->request_scope,0,sizeof(p->request_scope)); return 1;
}
int CoopMissionPumpRetire(CoopMissionPump *p,CoopMissionState *s,uint32_t ticket) {
    if(!p || !s || !ticket || p->active ||
        (s->role!=COOP_MISSION_HOST && s->role!=COOP_MISSION_GUEST) || !owns(p,s)) return 0;
    if(ticket<p->ticket_floor) return 0;
    if(ticket==p->ticket_floor && !p->authorization_ticket && !p->have_scope && !p->pending.present) return 0;
    clear_transport(p); p->ticket_floor=ticket;
    if(s->role==COOP_MISSION_GUEST && s->bound) CoopMissionRequireSnapshot(s);
    return 1;
}
CoopMissionResult CoopMissionPumpSet(CoopMissionPump *p,CoopMissionState *s,
    const CoopMissionScope *scope,const CoopMissionObjective *objective) {
    if(!p || !s || p->active || s->role!=COOP_MISSION_HOST || !CoopMissionScopeValid(scope) ||
        !CoopMissionScopeEqual(scope,&s->state.scope) || !owns(p,s)) return COOP_MISSION_INVALID;
    CoopMissionDelta delta;
    CoopMissionResult result=CoopMissionSet(s,objective,&delta);
    if(result!=COOP_MISSION_APPLIED) return result;
    if(p->pending.present) snapshot(p,s);
    else {
        p->pending.present=1; p->pending.packet.type=COOP_MISSION_DELTA;
        p->pending.packet.payload.delta=delta;
    }
    return result;
}
CoopMissionResult CoopMissionPumpSetBatch(CoopMissionPump *p,CoopMissionState *s,
    const CoopMissionScope *scope,const CoopMissionObjective *objectives,uint32_t count) {
    if(!p || !s || p->active || s->role!=COOP_MISSION_HOST ||
        !CoopMissionScopeValid(scope) || !CoopMissionScopeEqual(scope,&s->state.scope) ||
        (p->owner && p->owner!=s)) return COOP_MISSION_INVALID;
    CoopMissionState staged_state=*s;
    CoopMissionResult result=CoopMissionSetBatch(&staged_state,objectives,count);
    if(result!=COOP_MISSION_APPLIED) return result;
    CoopMissionPump staged_pump=*p;
    staged_pump.owner=s;
    if(!snapshot(&staged_pump,&staged_state)) return COOP_MISSION_INVALID;
    *s=staged_state; *p=staged_pump;
    return COOP_MISSION_APPLIED;
}
CoopMissionResult CoopMissionPumpResolve(CoopMissionPump *p,CoopMissionState *s,
    const CoopMissionScope *scope,uint64_t expected_revision,uint32_t id,
    uint32_t outcome,const CoopMissionObjective *next) {
    if(!p || !s || p->active || (p->owner && p->owner!=s) ||
       !s->bound || s->role!=COOP_MISSION_HOST || !CoopMissionScopeValid(scope) ||
       !CoopMissionScopeEqual(scope,&s->state.scope) || !id ||
       (outcome!=COOP_OBJECTIVE_DONE && outcome!=COOP_OBJECTIVE_FAILED) ||
       (next && (outcome!=COOP_OBJECTIVE_DONE || !CoopMissionObjectiveValid(next) ||
                 next->status!=COOP_OBJECTIVE_ACTIVE || next->progress || next->id==id)))
        return COOP_MISSION_INVALID;
    if(expected_revision!=s->state.revision) return COOP_MISSION_STALE;
    CoopMissionObjective changes[2]={0};
    for(uint32_t i=0;i<s->state.count;++i) {
        const CoopMissionObjective *item=&s->state.objectives[i];
        if(next && item->id==next->id) return COOP_MISSION_CONFLICT;
        if(item->id==id) changes[0]=*item;
    }
    if(!changes[0].id || changes[0].status!=COOP_OBJECTIVE_ACTIVE)
        return COOP_MISSION_CONFLICT;
    changes[0].status=outcome;
    if(outcome==COOP_OBJECTIVE_DONE) changes[0].progress=changes[0].goal;
    if(next) changes[1]=*next;
    return CoopMissionPumpSetBatch(p,s,scope,changes,next ? 2 : 1);
}
static int refresh(CoopMissionPump *p,const CoopMissionState *s) {
    if(!p->pending.present) return 1;
    if(s->role==COOP_MISSION_HOST) {
        const CoopMissionDelta *d=&p->pending.packet.payload.delta;
        if(p->pending.packet.type==COOP_MISSION_DELTA && d->revision==s->state.revision &&
            CoopMissionScopeEqual(&d->scope,&s->state.scope)) return 1;
        return snapshot(p,s);
    }
    if(s->needs_snapshot || !s->have_baseline) return CoopMissionRequestSnapshot(s,&p->pending);
    memset(&p->pending,0,sizeof(p->pending));
    p->pending.present=1; p->pending.packet.type=COOP_MISSION_ACK;
    p->pending.packet.payload.control.scope=s->state.scope;
    p->pending.packet.payload.control.revision=s->state.revision;
    return 1;
}
static int consume(CoopMissionPump *p,CoopMissionInbox *q,CoopMissionState *s,
    uint32_t ticket,const CoopMissionScope *scope,CoopMissionPumpReport *report) {
    CoopMissionEnvelope item;
    CoopMissionInboxResult result=CoopMissionInboxPop(q,ticket,scope,&item);
    if(result==COOP_INBOX_EMPTY) return 0;
    if(result==COOP_INBOX_OVERFLOW) {
        ++report->overflows;
        return recover(p,s) ? 1 : -1;
    }
    if(result==COOP_INBOX_STALE){++report->stale; return 1;}
    if(result!=COOP_INBOX_PACKET) return -1;
    ++report->consumed;
    CoopMissionResponse response;
    CoopMissionResult handled=CoopMissionHandle(s,item.sender_role,&item.packet,&response);
    if(handled==COOP_MISSION_INVALID) ++report->rejected;
    if(response.present) {
        /* Only a validated host response can advance the scoped request floor.
           A nonce is correlation metadata, never physical-world authority. */
        if(s->role==COOP_MISSION_HOST && response.packet.type==COOP_MISSION_SNAPSHOT) {
            sync_requests(p,s);
            uint64_t nonce=response.packet.payload.snapshot.baseline_id;
            if(nonce && nonce<p->request_floor) return 1;
            if(nonce>p->request_floor) p->request_floor=nonce;
        }
        p->pending=response;
    }
    return 1;
}
static CoopMissionPumpReport tick_owner(CoopMissionPump *p,CoopMissionInbox *q,
    CoopMissionState *s,uint32_t ticket,const CoopMissionScope *scope,
    CoopMissionSink sink,void *context,uint32_t budget) {
    CoopMissionPumpReport report={0}; report.status=COOP_PUMP_IDLE;
    if(!s->bound || !CoopMissionScopeValid(scope) || !CoopMissionScopeEqual(scope,&s->state.scope)) {
        clear_transport(p);
        if(s->role==COOP_MISSION_GUEST && s->bound && !s->needs_snapshot) CoopMissionRequireSnapshot(s);
        report.status=COOP_PUMP_WAIT_SCOPE; return report;
    }
    sync_requests(p,s);
    if(!ticket) {
        clear_transport(p);
        if(s->role==COOP_MISSION_GUEST && !s->needs_snapshot) CoopMissionRequireSnapshot(s);
        /* Leave queued items untouched: a future valid tick filters their old
           tickets/scopes. This is not physical checkpoint withdrawal. */
        report.status=COOP_PUMP_WAIT_TRANSPORT; return report;
    }
    if(ticket<p->ticket_floor || (ticket==p->ticket_floor &&
        (!p->have_scope || !CoopMissionScopeEqual(scope,&p->scope)))) {
        clear_transport(p);
        if(s->role==COOP_MISSION_GUEST && !s->needs_snapshot) CoopMissionRequireSnapshot(s);
        report.status=COOP_PUMP_WAIT_TRANSPORT; return report;
    }
    if(ticket>p->ticket_floor) {
        clear_transport(p); p->authorization_ticket=ticket; p->scope=*scope; p->have_scope=1;
        p->ticket_floor=ticket;
        if(!recover(p,s)){report.status=COOP_PUMP_INVALID; return report;}
    }
    uint32_t prefetched=0;
    if(s->role==COOP_MISSION_HOST) {
        /* Guest controls cannot change host objectives. Coalesce a bounded
           burst before encoding a reply, rather than queueing obsolete
           correlated snapshots between successive requests. */
        for(;prefetched<budget;++prefetched) {
            int received=consume(p,q,s,ticket,scope,&report);
            if(received<0){report.status=COOP_PUMP_INVALID; return report;}
            if(!received) break;
        }
    }
    for(uint32_t step=0;step<budget;++step) {
        /* Overflow outranks a retained ACK. Never acknowledge an old prefix
           after learning that inbound updates were dropped. */
        if(CoopMissionInboxTakeOverflow(q)) {
            ++report.overflows;
            if(!recover(p,s)){report.status=COOP_PUMP_INVALID; return report;}
        }
        if(p->pending.present) {
            unsigned char bytes[COOP_MISSION_WIRE_MAX];
            if(!refresh(p,s)){report.status=COOP_PUMP_INVALID; return report;}
            size_t length=CoopMissionEncode(&p->pending.packet,bytes,sizeof(bytes));
            if(!length){report.status=COOP_PUMP_INVALID; return report;}
            if(!sink || sink(context,ticket,bytes,length)!=1) {
                /* The outbound queue may have overflowed and discarded an
                   earlier delta. Retrying a full host baseline repairs it. */
                if(s->role==COOP_MISSION_HOST && !snapshot(p,s)) {
                    report.status=COOP_PUMP_INVALID; return report;
                }
                /* Host input is authenticated ACK/resync control, not progress.
                   A blocked send must not starve a newer baseline request.
                   Spend only this tick's remaining receive budget; no retry
                   of the sink. Guest apply/ACK ordering remains unchanged. */
                if(s->role==COOP_MISSION_HOST) {
                    for(uint32_t left=prefetched;left<budget;++left) {
                        int received=consume(p,q,s,ticket,scope,&report);
                        if(received<0){report.status=COOP_PUMP_INVALID; return report;}
                        if(!received) break;
                    }
                }
                /* A guest can lose inbound progress during the failed ACK
                   callback too. Retire the ACK and invalidate Ready now. */
                if(CoopMissionInboxTakeOverflow(q)) {
                    ++report.overflows;
                    if(!recover(p,s)){report.status=COOP_PUMP_INVALID; return report;}
                }
                report.status=COOP_PUMP_BACKPRESSURE; return report;
            }
            memset(&p->pending,0,sizeof(p->pending)); ++report.responses_queued;
        }
        if(s->role==COOP_MISSION_HOST) break; /* At most one host sink attempt. */
        int received=consume(p,q,s,ticket,scope,&report);
        if(received<0){report.status=COOP_PUMP_INVALID; return report;}
        if(!received) break;
    }
    /* A callback may have allowed the producer to run while the consumer was
       busy. Close Ready before returning if another overflow was published. */
    if(CoopMissionInboxTakeOverflow(q)) {
        ++report.overflows;
        if(!recover(p,s)){report.status=COOP_PUMP_INVALID; return report;}
    }
    if(report.consumed || report.stale || report.overflows || report.responses_queued)
        report.status=COOP_PUMP_PROGRESS;
    return report;
}
CoopMissionPumpReport CoopMissionPumpTick(CoopMissionPump *p,CoopMissionInbox *q,
    CoopMissionState *s,uint32_t ticket,const CoopMissionScope *scope,
    CoopMissionSink sink,void *context,uint32_t budget) {
    CoopMissionPumpReport report={0};
    if(!p || !q || !s || !budget || q->receiver_role!=s->role ||
        (s->role!=COOP_MISSION_HOST && s->role!=COOP_MISSION_GUEST)) return report;
    if(p->active){report.status=COOP_PUMP_REENTRANT; return report;}
    if(!owns(p,s)) return report;
    if(budget>COOP_MISSION_INBOX_CAPACITY) budget=COOP_MISSION_INBOX_CAPACITY;
    p->active=1; report=tick_owner(p,q,s,ticket,scope,sink,context,budget); p->active=0;
    return report;
}
