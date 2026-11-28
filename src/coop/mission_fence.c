#include "mission_fence.h"

void CoopMissionFenceInit(CoopMissionRetirementFence *f) {
    if(f) atomic_init(&f->retired_ticket,0);
}
int CoopMissionFencePublish(CoopMissionRetirementFence *f,uint32_t ticket) {
    if(!f || !ticket) return 0;
    /* Single publisher: no CAS loop, no consume/reset by the other thread. */
    uint32_t previous=atomic_load_explicit(&f->retired_ticket,memory_order_relaxed);
    if(ticket<=previous) return 0;
    atomic_store_explicit(&f->retired_ticket,ticket,memory_order_release); return 1;
}
uint32_t CoopMissionFenceRead(const CoopMissionRetirementFence *f) {
    return f ? atomic_load_explicit(&f->retired_ticket,memory_order_acquire) : 0;
}
void CoopMissionTicketsInit(CoopMissionAuthorizationTickets *tickets) {
    if(tickets){tickets->last=0; tickets->exhausted=0;}
}
uint32_t CoopMissionTicketsNext(CoopMissionAuthorizationTickets *tickets,const CoopMissionRetirementFence *f) {
    if(!tickets || !f || tickets->exhausted) return 0;
    uint32_t floor=CoopMissionFenceRead(f);
    if(floor>tickets->last) tickets->last=floor;
    if(tickets->last==UINT32_MAX){tickets->exhausted=1; return 0;}
    return ++tickets->last;
}
CoopMissionSendDecision CoopMissionSendPolicyTickFenced(CoopMissionRetirementFence *f,
    CoopMissionSendPolicy *policy,CoopMissionSender *sender,CoopMissionOutbox *out,
    uint32_t ticket,const CoopMissionScope *scope,uint64_t now,
    CoopMissionReliableSend send,void *context) {
    CoopMissionSendDecision result={0};
    if(!f) return result;
    result=CoopMissionSendPolicyTick(policy,sender,out,ticket,scope,now,send,context);
    if(policy && (result.status==COOP_SEND_POLICY_STALLED || result.status==COOP_SEND_POLICY_CLOCK ||
        result.status==COOP_SEND_POLICY_HALTED)) CoopMissionFencePublish(f,policy->retired_ticket);
    return result;
}
CoopMissionFencedPumpReport CoopMissionPumpTickFenced(const CoopMissionRetirementFence *f,
    CoopMissionPump *p,CoopMissionInbox *q,CoopMissionState *s,uint32_t ticket,
    const CoopMissionScope *scope,CoopMissionSink sink,void *context,uint32_t budget) {
    CoopMissionFencedPumpReport result={0};
    if(!f || !p || !q || !s || !budget || q->receiver_role!=s->role ||
        (s->role!=COOP_MISSION_HOST && s->role!=COOP_MISSION_GUEST) ||
        (p->owner && p->owner!=s)) return result;
    if(p->active){result.work.status=COOP_PUMP_REENTRANT; return result;}
    result.fence_floor=CoopMissionFenceRead(f);
    if(CoopMissionPumpRetire(p,s,result.fence_floor)) result.retired_ticket=result.fence_floor;
    result.work=CoopMissionPumpTick(p,q,s,ticket,scope,sink,context,budget);
    result.fence_floor=CoopMissionFenceRead(f);
    if(CoopMissionPumpRetire(p,s,result.fence_floor)) {
        result.retired_ticket=result.fence_floor;
        if(result.work.status!=COOP_PUMP_INVALID && result.work.status!=COOP_PUMP_REENTRANT)
            result.work.status=COOP_PUMP_WAIT_TRANSPORT;
    }
    return result;
}
