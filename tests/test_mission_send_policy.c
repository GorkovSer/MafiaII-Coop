#include "../src/coop/mission_send_policy.h"
#include <assert.h>
#include <stdio.h>
typedef struct {
    CoopMissionSendPolicy *policy; CoopMissionSender *sender; CoopMissionOutbox *outbox;
    const CoopMissionScope *scope;
    uint32_t ticket,calls,reenter;
    int result;
} Fixture;
static int attempt(void *context,uint32_t ticket,const unsigned char *bytes,size_t length) {
    Fixture *f=context; CoopMissionPacket packet;
    ++f->calls; assert(ticket==f->ticket && CoopMissionDecode(bytes,length,&packet));
    if(f->reenter) {
        CoopMissionSendDecision nested=CoopMissionSendPolicyTick(f->policy,f->sender,f->outbox,
            ticket,f->scope,0,attempt,f);
        assert(nested.status==COOP_SEND_POLICY_REENTRANT);
    }
    return f->result;
}
static int enqueue(CoopMissionOutbox *out,uint32_t ticket,const CoopMissionScope *scope) {
    CoopMissionPacket p={0}; p.type=COOP_MISSION_SNAPSHOT;
    p.payload.snapshot.scope=*scope; p.payload.snapshot.revision=1; p.payload.snapshot.count=1;
    p.payload.snapshot.objectives[0]=(CoopMissionObjective){1,COOP_OBJECTIVE_ACTIVE,0,10};
    unsigned char bytes[COOP_MISSION_WIRE_MAX]; size_t length=CoopMissionEncode(&p,bytes,sizeof(bytes));
    assert(length); return CoopMissionOutboxSink(out,ticket,bytes,length);
}
static void init(CoopMissionSendPolicy *p,CoopMissionSender *s,CoopMissionOutbox *out) {
    /* Tiny scenario values, not recommended gameplay parameters. */
    CoopMissionSendConfig config={10,50};
    assert(CoopMissionSendPolicyInit(p,&config));
    CoopMissionSenderInit(s); CoopMissionOutboxInit(out,COOP_MISSION_HOST);
}
int main(void) {
    CoopMissionScope scope={0}; scope.session_id=1; scope.connection_id=2;
    scope.world_generation=3; scope.host_epoch=4; scope.checkpoint_key[0]=5;
    CoopMissionSendPolicy p; CoopMissionSender s; CoopMissionOutbox out;
    init(&p,&s,&out); Fixture f={&p,&s,&out,&scope,17,0,1,-1};
    assert(enqueue(&out,17,&scope));
    CoopMissionSendDecision r=CoopMissionSendPolicyTick(&p,&s,&out,17,&scope,1000,attempt,&f);
    assert(r.status==COOP_SEND_POLICY_RAN && r.sender_status==COOP_SEND_BLOCKED);
    assert(r.retry_at==1010 && f.calls==1 && s.have_pending); /* -1 is NOT success. */
    r=CoopMissionSendPolicyTick(&p,&s,&out,17,&scope,1009,attempt,&f);
    assert(r.status==COOP_SEND_POLICY_DEFERRED && f.calls==1);
    r=CoopMissionSendPolicyTick(&p,&s,&out,17,&scope,1010,attempt,&f);
    assert(r.sender_status==COOP_SEND_BLOCKED && f.calls==2);
    r=CoopMissionSendPolicyTick(&p,&s,&out,17,&scope,1049,attempt,&f);
    assert(r.sender_status==COOP_SEND_BLOCKED && f.calls==3);
    r=CoopMissionSendPolicyTick(&p,&s,&out,17,&scope,1050,attempt,&f);
    assert(r.status==COOP_SEND_POLICY_STALLED && f.calls==3 && !s.have_pending);
    r=CoopMissionSendPolicyTick(&p,&s,&out,17,&scope,1060,attempt,&f);
    assert(r.status==COOP_SEND_POLICY_HALTED && f.calls==3);
    f.ticket=18; f.result=1; assert(enqueue(&out,18,&scope));
    r=CoopMissionSendPolicyTick(&p,&s,&out,18,&scope,1070,attempt,&f);
    assert(r.sender_status==COOP_SEND_QUEUED && f.calls==4);
    r=CoopMissionSendPolicyTick(&p,&s,&out,18,&scope,1069,attempt,&f);
    assert(r.status==COOP_SEND_POLICY_CLOCK && p.last_now==1070 && f.calls==4);
    f.ticket=19; assert(enqueue(&out,19,&scope));
    r=CoopMissionSendPolicyTick(&p,&s,&out,19,&scope,1070,attempt,&f);
    assert(r.sender_status==COOP_SEND_QUEUED && f.calls==5);
    CoopMissionSendPolicy invalid; CoopMissionSendConfig bad={0,50};
    assert(!CoopMissionSendPolicyInit(&invalid,&bad));
    r=CoopMissionSendPolicyTick(&invalid,&s,&out,19,&scope,1080,attempt,&f);
    assert(r.status==COOP_SEND_POLICY_INVALID && f.calls==5);
    CoopMissionSendPolicy p2; CoopMissionSender s2; CoopMissionOutbox out2;
    init(&p2,&s2,&out2); Fixture f2={&p2,&s2,&out2,&scope,17,0,0,0};
    assert(enqueue(&out2,17,&scope));
    r=CoopMissionSendPolicyTick(&p2,&s2,&out2,17,&scope,2000,attempt,&f2);
    assert(r.sender_status==COOP_SEND_BLOCKED);
    for(unsigned int i=0;i<COOP_MISSION_INBOX_CAPACITY;++i) assert(enqueue(&out2,17,&scope));
    assert(!enqueue(&out2,17,&scope));
    r=CoopMissionSendPolicyTick(&p2,&s2,&out2,17,&scope,2001,attempt,&f2);
    assert(r.status==COOP_SEND_POLICY_RAN && r.sender_status==COOP_SEND_OVERFLOW && f2.calls==1);
    f2.result=1; assert(enqueue(&out2,17,&scope));
    r=CoopMissionSendPolicyTick(&p2,&s2,&out2,17,&scope,2002,attempt,&f2);
    assert(r.sender_status==COOP_SEND_QUEUED && f2.calls==2);
    CoopMissionSendPolicy p3; CoopMissionSender s3; CoopMissionOutbox out3;
    init(&p3,&s3,&out3); Fixture f3={&p3,&s3,&out3,&scope,17,0,0,0};
    assert(enqueue(&out3,17,&scope));
    r=CoopMissionSendPolicyTick(&p3,&s3,&out3,17,&scope,UINT64_MAX-5,attempt,&f3);
    assert(r.status==COOP_SEND_POLICY_CLOCK && !s3.have_pending && p3.halted);
    puts("PASS optional send pacing, exact acceptance, retry bounds, clock floor, fresh-ticket recovery and overflow priority");
    return 0;
}
