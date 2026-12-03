/* Pure control-queue progress while the host's outbound queue is blocked. */
#include "../src/coop/mission_pump.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct { uint32_t calls; int allow; CoopMissionPacket packet; } Sink;
static int accept(void *context,uint32_t ticket,const unsigned char *bytes,size_t length) {
    Sink *s=context; assert(ticket==17); ++s->calls;
    if(!s->allow) return 0;
    assert(CoopMissionDecode(bytes,length,&s->packet)); return 1;
}
static CoopMissionInboxResult push(CoopMissionInbox *q,const CoopMissionScope *scope,uint32_t type,
    uint64_t revision,uint64_t nonce) {
    CoopMissionPacket p={0};p.type=type;p.payload.control.scope=*scope;
    p.payload.control.revision=revision;p.payload.control.baseline_id=nonce;
    unsigned char bytes[COOP_MISSION_WIRE_MAX];size_t n=CoopMissionEncode(&p,bytes,sizeof(bytes));
    assert(n);return CoopMissionInboxPush(q,COOP_MISSION_GUEST,17,bytes,n);
}
static void enqueue(CoopMissionInbox *q,const CoopMissionScope *scope,uint32_t type,
    uint64_t revision,uint64_t nonce) {
    assert(push(q,scope,type,revision,nonce)==COOP_INBOX_QUEUED);
}
int main(void) {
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
    puts("PASS host resync/ACK progress under backpressure, stale scope, budget and current batch nonce");
    return 0;
}
