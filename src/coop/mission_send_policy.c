#include "mission_send_policy.h"
#include <string.h>

int CoopMissionSendPolicyInit(CoopMissionSendPolicy *p,const CoopMissionSendConfig *config) {
    if(!p) return 0;
    memset(p,0,sizeof(*p));
    if(!config || !config->retry_ms || config->max_blocked_ms<=config->retry_ms) return 0;
    p->config=*config; p->configured=1; return 1;
}
static void clear_retry(CoopMissionSendPolicy *p) {
    p->blocked=0; p->blocked_at=p->retry_at=0;
}
static CoopMissionSendDecision fault(CoopMissionSendPolicy *p,CoopMissionSender *s,
    CoopMissionOutbox *out,uint32_t ticket,const CoopMissionScope *scope,CoopMissionSendPolicyStatus why) {
    CoopMissionSendDecision report={0}; report.status=why;
    if(ticket>p->retired_ticket) p->retired_ticket=ticket;
    if(s->ticket_floor>p->retired_ticket) p->retired_ticket=s->ticket_floor;
    p->halted=1; clear_retry(p);
    /* Ticket0 closes the sender without invoking the transport callback. */
    report.sender_status=CoopMissionSenderTick(s,out,0,scope,NULL,NULL);
    return report;
}
static CoopMissionSendDecision tick_owner(CoopMissionSendPolicy *p,CoopMissionSender *s,
    CoopMissionOutbox *out,uint32_t ticket,const CoopMissionScope *scope,uint64_t now,
    CoopMissionReliableSend send,void *context) {
    CoopMissionSendDecision report={0};
    if(p->have_time && now<p->last_now) return fault(p,s,out,ticket,scope,COOP_SEND_POLICY_CLOCK);
    p->last_now=now; p->have_time=1;
    if(!ticket || !CoopMissionScopeValid(scope)) {
        clear_retry(p); report.status=COOP_SEND_POLICY_RAN;
        report.sender_status=CoopMissionSenderTick(s,out,ticket,scope,send,context);
        return report;
    }
    if(p->halted) {
        if(ticket<=p->retired_ticket){report.status=COOP_SEND_POLICY_HALTED; return report;}
        p->halted=0; clear_retry(p);
    }
    if(p->blocked && (s->authorization_ticket!=ticket || !s->have_scope ||
        !CoopMissionScopeEqual(scope,&s->scope))) clear_retry(p);
    if(p->blocked) {
        if(now-p->blocked_at>=p->config.max_blocked_ms)
            return fault(p,s,out,ticket,scope,COOP_SEND_POLICY_STALLED);
        /* Loss recovery and gate changes must not wait for a retry deadline. */
        if(now<p->retry_at && !atomic_load_explicit(&out->queue.overflow,memory_order_acquire)) {
            report.status=COOP_SEND_POLICY_DEFERRED; report.retry_at=p->retry_at; return report;
        }
    }
    report.status=COOP_SEND_POLICY_RAN;
    report.sender_status=CoopMissionSenderTick(s,out,ticket,scope,send,context);
    if(report.sender_status==COOP_SEND_BLOCKED) {
        if(!p->blocked){p->blocked=1; p->blocked_at=now;}
        if(now>UINT64_MAX-p->config.retry_ms)
            return fault(p,s,out,ticket,scope,COOP_SEND_POLICY_CLOCK);
        p->retry_at=now+p->config.retry_ms; report.retry_at=p->retry_at;
    } else clear_retry(p);
    return report;
}
CoopMissionSendDecision CoopMissionSendPolicyTick(CoopMissionSendPolicy *p,
    CoopMissionSender *s,CoopMissionOutbox *out,uint32_t ticket,const CoopMissionScope *scope,
    uint64_t now,CoopMissionReliableSend send,void *context) {
    CoopMissionSendDecision report={0};
    if(!p) return report;
    if(p->active || (s && s->active)){report.status=COOP_SEND_POLICY_REENTRANT; return report;}
    if(!p->configured || !s || !out || !out->local_role ||
        (p->owner && p->owner!=s) || (p->route && p->route!=out) ||
        (s->owner && s->owner!=out)) return report;
    p->owner=s; p->route=out; p->active=1;
    report=tick_owner(p,s,out,ticket,scope,now,send,context);
    p->active=0; return report;
}
