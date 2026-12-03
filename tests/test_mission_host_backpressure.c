/* Pure control-queue progress while the host's outbound queue is blocked. */
#include "../src/coop/mission_pump.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct { uint32_t calls,expected_ticket; int allow; CoopMissionPacket packet; } Sink;
static int accept(void *context,uint32_t ticket,const unsigned char *bytes,size_t length) {
    Sink *s=context; assert(ticket==(s->expected_ticket ? s->expected_ticket : 17)); ++s->calls;
    if(!s->allow) return 0;
    assert(CoopMissionDecode(bytes,length,&s->packet)); return 1;
}
static CoopMissionInboxResult push_ticket(CoopMissionInbox *q,const CoopMissionScope *scope,uint32_t type,
    uint64_t revision,uint64_t nonce,uint32_t ticket) {
    CoopMissionPacket p={0};p.type=type;p.payload.control.scope=*scope;
    p.payload.control.revision=revision;p.payload.control.baseline_id=nonce;
    unsigned char bytes[COOP_MISSION_WIRE_MAX];size_t n=CoopMissionEncode(&p,bytes,sizeof(bytes));
    assert(n);return CoopMissionInboxPush(q,COOP_MISSION_GUEST,ticket,bytes,n);
}
static CoopMissionInboxResult push(CoopMissionInbox *q,const CoopMissionScope *scope,uint32_t type,
    uint64_t revision,uint64_t nonce) {
    return push_ticket(q,scope,type,revision,nonce,17);
}
static void enqueue(CoopMissionInbox *q,const CoopMissionScope *scope,uint32_t type,
    uint64_t revision,uint64_t nonce) {
    assert(push(q,scope,type,revision,nonce)==COOP_INBOX_QUEUED);
}
static int burst(void) {
    CoopMissionScope w={0};w.session_id=1;w.connection_id=2;w.world_generation=3;
    w.host_epoch=4;w.checkpoint_key[0]=5;
    CoopMissionState host;CoopMissionInit(&host,COOP_MISSION_HOST);assert(CoopMissionBind(&host,&w));
    CoopMissionPump pump;CoopMissionPumpInit(&pump);
    CoopMissionInbox q;CoopMissionInboxInit(&q,COOP_MISSION_HOST);
    CoopMissionObjective goals[2]={{1,COOP_OBJECTIVE_ACTIVE,0,10},{2,COOP_OBJECTIVE_ACTIVE,0,10}};
    assert(CoopMissionPumpSetBatch(&pump,&host,&w,goals,2)==COOP_MISSION_APPLIED);
    for(uint32_t i=1;i<=COOP_MISSION_INBOX_CAPACITY;++i) enqueue(&q,&w,COOP_MISSION_RESYNC,0,i);
    Sink sink={0};sink.allow=1;
    CoopMissionPumpReport r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,COOP_MISSION_INBOX_CAPACITY);
    if(r.consumed!=COOP_MISSION_INBOX_CAPACITY || r.responses_queued!=1 || sink.calls!=1 ||
        sink.packet.payload.snapshot.baseline_id!=COOP_MISSION_INBOX_CAPACITY || pump.pending.present) {
        fputs("FAIL host burst produced superseded snapshots instead of one current response\n",stderr);
        return 6;
    }
    assert(host.state.revision==2 && !host.acknowledged_revision);
    CoopMissionState guest;CoopMissionInit(&guest,COOP_MISSION_GUEST);assert(CoopMissionBind(&guest,&w));
    guest.baseline_serial=COOP_MISSION_INBOX_CAPACITY-1;assert(CoopMissionRequireSnapshot(&guest));
    assert(CoopMissionReceiveSnapshot(&guest,&sink.packet.payload.snapshot)==COOP_MISSION_APPLIED);
    assert(CoopMissionReady(&guest));
    for(uint32_t i=0;i<=COOP_MISSION_INBOX_CAPACITY;++i) {
        assert(CoopMissionRequireSnapshot(&guest));
        CoopMissionInboxResult queued=push(&q,&w,COOP_MISSION_RESYNC,guest.state.revision,
                                          guest.expected_baseline);
        assert(queued==(i<COOP_MISSION_INBOX_CAPACITY ? COOP_INBOX_QUEUED : COOP_INBOX_FULL));
    }
    uint64_t current=guest.expected_baseline;
    sink.allow=0;
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,COOP_MISSION_INBOX_CAPACITY);
    assert(r.status==COOP_PUMP_BACKPRESSURE && r.overflows==1 && !r.consumed);
    assert(host.state.revision==2 && pump.request_floor==COOP_MISSION_INBOX_CAPACITY);
    sink.allow=1;
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,1);
    assert(r.responses_queued==1 && !sink.packet.payload.snapshot.baseline_id);
    CoopMissionResponse retry,ack;
    assert(CoopMissionHandle(&guest,COOP_MISSION_HOST,&sink.packet,&retry)==COOP_MISSION_STALE);
    assert(!CoopMissionReady(&guest) && retry.present && retry.packet.type==COOP_MISSION_RESYNC &&
        retry.packet.payload.control.baseline_id==current);
    enqueue(&q,&w,COOP_MISSION_RESYNC,retry.packet.payload.control.revision,current);
    sink.calls=0;
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,1);
    assert(r.consumed==1 && r.responses_queued==1 && sink.calls==1 &&
        sink.packet.payload.snapshot.baseline_id==current && !host.acknowledged_revision);
    assert(CoopMissionHandle(&guest,COOP_MISSION_HOST,&sink.packet,&ack)==COOP_MISSION_UNCHANGED);
    assert(CoopMissionReady(&guest) && guest.state.revision==2 && guest.state.count==2 &&
        guest.accepted_baseline==current);
    assert(CoopMissionHandle(&host,COOP_MISSION_GUEST,&ack.packet,&retry)==COOP_MISSION_APPLIED);
    assert(host.acknowledged_revision==2);
    return 0;
}
int main(void) {
    int burst_result=burst();if(burst_result) return burst_result;
    CoopMissionScope w={0};w.session_id=1;w.connection_id=2;w.world_generation=3;
    w.host_epoch=4;w.checkpoint_key[0]=5;
    CoopMissionState host;CoopMissionInit(&host,COOP_MISSION_HOST);assert(CoopMissionBind(&host,&w));
    CoopMissionPump pump;CoopMissionPumpInit(&pump);
    CoopMissionInbox q;CoopMissionInboxInit(&q,COOP_MISSION_HOST);Sink sink={0};
    CoopMissionPumpReport r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,2);
    assert(r.status==COOP_PUMP_BACKPRESSURE);
    enqueue(&q,&w,COOP_MISSION_RESYNC,0,10);enqueue(&q,&w,COOP_MISSION_RESYNC,0,11);
    sink.calls=0;
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,2);
    if(r.consumed!=2 || pump.pending.packet.payload.snapshot.baseline_id!=11) {
        fputs("FAIL host resync requests starve behind blocked outbound snapshot\n",stderr);
        return 3;
    }
    assert(r.status==COOP_PUMP_BACKPRESSURE && !r.responses_queued && sink.calls==1);
    assert(host.state.revision==0 && !host.acknowledged_revision);
    CoopMissionObjective goals[2]={{1,COOP_OBJECTIVE_ACTIVE,0,10},{2,COOP_OBJECTIVE_ACTIVE,0,10}};
    assert(CoopMissionPumpSetBatch(&pump,&host,&w,goals,2)==COOP_MISSION_APPLIED);
    assert(pump.pending.packet.payload.snapshot.baseline_id==11);
    CoopMissionScope stale=w;++stale.host_epoch;
    enqueue(&q,&stale,COOP_MISSION_RESYNC,0,99);
    enqueue(&q,&w,COOP_MISSION_ACK,1,0);
    enqueue(&q,&w,COOP_MISSION_RESYNC,1,12);
    sink.calls=0;
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,2);
    assert(r.status==COOP_PUMP_BACKPRESSURE && r.stale==1 && r.consumed==1 && sink.calls==1);
    assert(host.acknowledged_revision==1 && pump.pending.packet.payload.snapshot.baseline_id==11);
    sink.calls=0;
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,1);
    assert(r.status==COOP_PUMP_BACKPRESSURE && r.consumed==1 && sink.calls==1);
    assert(pump.pending.packet.payload.snapshot.baseline_id==12 && host.state.revision==2);
    sink.allow=1;
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,1);
    assert(r.responses_queued==1 && sink.packet.type==COOP_MISSION_SNAPSHOT &&
        sink.packet.payload.snapshot.baseline_id==12 && sink.packet.payload.snapshot.count==2);
    assert(host.acknowledged_revision==1); /* Sending is not ACK. */
    goals[0].progress=1;
    assert(CoopMissionPumpSetBatch(&pump,&host,&w,goals,1)==COOP_MISSION_APPLIED);
    sink.allow=0;
    for(uint32_t i=0;i<COOP_MISSION_INBOX_CAPACITY;++i)
        enqueue(&q,&w,COOP_MISSION_RESYNC,1,20+i);
    assert(push(&q,&w,COOP_MISSION_RESYNC,1,28)==COOP_INBOX_FULL);
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,2);
    assert(r.status==COOP_PUMP_BACKPRESSURE && r.overflows==1 && !r.consumed);
    assert(!pump.pending.packet.payload.snapshot.baseline_id && host.state.revision==3);
    enqueue(&q,&w,COOP_MISSION_RESYNC,1,29);
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,1);
    assert(r.consumed==1 && pump.pending.packet.payload.snapshot.baseline_id==29);
    sink.allow=1;
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,1);
    assert(r.responses_queued==1 && sink.packet.payload.snapshot.baseline_id==29 &&
        sink.packet.payload.snapshot.revision==3 && host.acknowledged_revision==1);
    goals[0].progress=2;
    assert(CoopMissionPumpSetBatch(&pump,&host,&w,goals,1)==COOP_MISSION_APPLIED);
    sink.allow=0;
    enqueue(&q,&w,COOP_MISSION_RESYNC,1,31);
    enqueue(&q,&w,COOP_MISSION_RESYNC,1,30); /* Late logical retry in a newer envelope. */
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,2);
    if(r.consumed!=2 || pump.pending.packet.payload.snapshot.baseline_id!=31) {
        fputs("FAIL superseded resync replaced a newer pending correlated baseline\n",stderr);
        return 4;
    }
    assert(pump.pending.packet.payload.snapshot.revision==4 && host.acknowledged_revision==1);
    sink.allow=1;
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,1);
    assert(r.responses_queued==1 && sink.packet.payload.snapshot.baseline_id==31 &&
        sink.packet.payload.snapshot.revision==4 && host.acknowledged_revision==1);
    sink.allow=0;
    enqueue(&q,&w,COOP_MISSION_RESYNC,1,UINT64_MAX);
    enqueue(&q,&w,COOP_MISSION_RESYNC,1,UINT64_MAX-1);
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,2);
    assert(r.consumed==2 && pump.pending.packet.payload.snapshot.baseline_id==UINT64_MAX);
    goals[0].progress=3;
    assert(CoopMissionPumpSetBatch(&pump,&host,&w,goals,1)==COOP_MISSION_APPLIED);
    enqueue(&q,&w,COOP_MISSION_RESYNC,1,UINT64_MAX); /* Equal nonce refresh remains legal. */
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,1);
    assert(r.consumed==1 && pump.pending.packet.payload.snapshot.baseline_id==UINT64_MAX &&
        pump.pending.packet.payload.snapshot.revision==5);
    sink.allow=1;
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,1);
    assert(r.responses_queued==1 && sink.packet.payload.snapshot.baseline_id==UINT64_MAX);
    CoopMissionState guest;CoopMissionInit(&guest,COOP_MISSION_GUEST);assert(CoopMissionBind(&guest,&w));
    guest.baseline_serial=UINT64_MAX-1;assert(CoopMissionRequireSnapshot(&guest));
    assert(CoopMissionReceiveSnapshot(&guest,&sink.packet.payload.snapshot)==COOP_MISSION_APPLIED);
    assert(CoopMissionReady(&guest));
    /* The same obsolete retry must not generate another reply after send. */
    enqueue(&q,&w,COOP_MISSION_RESYNC,1,31);
    sink.calls=0;
    r=CoopMissionPumpTick(&pump,&q,&host,17,&w,accept,&sink,2);
    if(r.responses_queued || sink.calls || pump.pending.present) {
        fputs("FAIL delivered newer baseline did not fence a superseded logical retry\n",stderr);
        return 5;
    }
    assert(CoopMissionReady(&guest) && guest.state.revision==5 && host.acknowledged_revision==1);
    assert(pump.request_floor==UINT64_MAX && pump.have_request_scope);
    r=CoopMissionPumpTick(&pump,&q,&host,0,&w,accept,&sink,1);
    assert(r.status==COOP_PUMP_WAIT_TRANSPORT && pump.request_floor==UINT64_MAX);
    CoopMissionScope fresh=w;++fresh.connection_id;assert(CoopMissionHostRebind(&host,&fresh));
    sink.expected_ticket=18;sink.allow=0;
    r=CoopMissionPumpTick(&pump,&q,&host,18,&fresh,accept,&sink,1);
    assert(r.status==COOP_PUMP_BACKPRESSURE && !pump.request_floor &&
        CoopMissionScopeEqual(&pump.request_scope,&fresh));
    assert(push_ticket(&q,&fresh,COOP_MISSION_RESYNC,0,1,18)==COOP_INBOX_QUEUED);
    r=CoopMissionPumpTick(&pump,&q,&host,18,&fresh,accept,&sink,1);
    assert(r.consumed==1 && pump.request_floor==1 && pump.pending.packet.payload.snapshot.baseline_id==1);
    sink.allow=1;
    r=CoopMissionPumpTick(&pump,&q,&host,18,&fresh,accept,&sink,1);
    assert(r.responses_queued==1 && sink.packet.payload.snapshot.baseline_id==1);
    CoopMissionInit(&guest,COOP_MISSION_GUEST);assert(CoopMissionBind(&guest,&fresh));
    assert(CoopMissionReceiveSnapshot(&guest,&sink.packet.payload.snapshot)==COOP_MISSION_APPLIED);
    assert(CoopMissionReady(&guest) && guest.state.revision==5 && !host.acknowledged_revision);
    assert(push_ticket(&q,&fresh,COOP_MISSION_RESYNC,6,UINT64_MAX,18)==COOP_INBOX_QUEUED);
    sink.calls=0;
    r=CoopMissionPumpTick(&pump,&q,&host,18,&fresh,accept,&sink,1);
    assert(r.consumed==1 && r.rejected==1 && !sink.calls && pump.request_floor==1);
    assert(CoopMissionPumpWithdraw(&pump,&host) && !pump.have_request_scope && !pump.request_floor);
    puts("PASS host resync/ACK backpressure, scoped nonce floor, uint64 boundary, invalid request and reconnect reset");
    return 0;
}
