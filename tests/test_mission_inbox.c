/* Sequential boundary fixtures. Does not establish two-thread correctness. */
#include "../src/coop/mission_inbox.h"
#include "../src/coop/mission_replica.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static CoopMissionScope scope(void) {
    CoopMissionScope s={0};
    s.session_id=1; s.connection_id=2; s.world_generation=3; s.host_epoch=4;
    s.checkpoint_key[0]=5; return s;
}
static size_t snapshot_bytes(unsigned char *bytes,uint64_t revision) {
    CoopMissionPacket packet={0}; packet.type=COOP_MISSION_SNAPSHOT;
    packet.payload.snapshot.scope=scope(); packet.payload.snapshot.revision=revision;
    if(revision) {
        packet.payload.snapshot.count=1;
        packet.payload.snapshot.objectives[0]=(CoopMissionObjective){1,COOP_OBJECTIVE_ACTIVE,(uint32_t)revision,100};
    }
    return CoopMissionEncode(&packet,bytes,COOP_MISSION_WIRE_MAX);
}
int main(void) {
    CoopMissionInbox q; CoopMissionEnvelope out,zero={0}; CoopMissionScope current=scope();
    unsigned char bytes[COOP_MISSION_WIRE_MAX];
    CoopMissionInboxInit(&q,COOP_MISSION_GUEST);
    assert(CoopMissionInboxPop(&q,17,&current,&out)==COOP_INBOX_EMPTY);
    size_t size=snapshot_bytes(bytes,1); assert(size);
    assert(CoopMissionInboxPush(&q,COOP_MISSION_GUEST,17,bytes,size)==COOP_INBOX_INVALID);
    assert(CoopMissionInboxPush(&q,COOP_MISSION_HOST,0,bytes,size)==COOP_INBOX_INVALID);
    assert(CoopMissionInboxPush(&q,COOP_MISSION_HOST,17,bytes,size-1)==COOP_INBOX_INVALID);
    /* Mutation of the original wire buffer after Push cannot affect the queue. */
    assert(CoopMissionInboxPush(&q,COOP_MISSION_HOST,17,bytes,size)==COOP_INBOX_QUEUED);
    memset(bytes,0,sizeof(bytes));
    assert(CoopMissionInboxPop(&q,17,&current,&out)==COOP_INBOX_PACKET);
    assert(out.packet.payload.snapshot.revision==1 && out.sender_role==COOP_MISSION_HOST);
    /* Exercise modulo and unsigned counter wrap with a quiescent fixture. */
    atomic_store(&q.head,UINT32_MAX-3); atomic_store(&q.tail,UINT32_MAX-3);
    for(uint64_t i=1;i<=COOP_MISSION_INBOX_CAPACITY;++i) {
        size=snapshot_bytes(bytes,i);
        assert(CoopMissionInboxPush(&q,COOP_MISSION_HOST,17,bytes,size)==COOP_INBOX_QUEUED);
    }
    for(uint64_t i=1;i<=COOP_MISSION_INBOX_CAPACITY;++i) {
        assert(CoopMissionInboxPop(&q,17,&current,&out)==COOP_INBOX_PACKET);
        assert(out.packet.payload.snapshot.revision==i);
    }
    size=snapshot_bytes(bytes,1);
    assert(CoopMissionInboxPush(&q,COOP_MISSION_HOST,17,bytes,size)==COOP_INBOX_QUEUED);
    assert(CoopMissionInboxPop(&q,18,&current,&out)==COOP_INBOX_STALE);
    assert(!memcmp(&out,&zero,sizeof(out)));
    assert(CoopMissionInboxPush(&q,COOP_MISSION_HOST,18,bytes,size)==COOP_INBOX_QUEUED);
    ++current.connection_id;
    assert(CoopMissionInboxPop(&q,18,&current,&out)==COOP_INBOX_STALE);
    current=scope();
    for(unsigned int i=0;i<COOP_MISSION_INBOX_CAPACITY;++i)
        assert(CoopMissionInboxPush(&q,COOP_MISSION_HOST,18,bytes,size)==COOP_INBOX_QUEUED);
    assert(CoopMissionInboxPush(&q,COOP_MISSION_HOST,18,bytes,size)==COOP_INBOX_FULL);
    assert(CoopMissionInboxPop(&q,18,&current,&out)==COOP_INBOX_OVERFLOW);
    assert(!memcmp(&out,&zero,sizeof(out)));
    assert(CoopMissionInboxPop(&q,18,&current,&out)==COOP_INBOX_EMPTY);
    CoopMissionState guest; CoopMissionPacket baseline; CoopMissionResponse response;
    CoopMissionInit(&guest,COOP_MISSION_GUEST); assert(CoopMissionBind(&guest,&current));
    assert(CoopMissionDecode(bytes,size,&baseline));
    baseline.payload.snapshot.baseline_id=guest.expected_baseline;
    assert(CoopMissionReceiveSnapshot(&guest,&baseline.payload.snapshot)==COOP_MISSION_APPLIED);
    assert(CoopMissionReady(&guest));
    assert(CoopMissionRequireSnapshot(&guest) && !CoopMissionReady(&guest));
    assert(CoopMissionRequestSnapshot(&guest,&response) && response.packet.type==COOP_MISSION_RESYNC);
    assert(CoopMissionReceiveSnapshot(&guest,&baseline.payload.snapshot)==COOP_MISSION_STALE);
    baseline.payload.snapshot.baseline_id=guest.expected_baseline;
    assert(CoopMissionReceiveSnapshot(&guest,&baseline.payload.snapshot)==COOP_MISSION_UNCHANGED);
    assert(CoopMissionReady(&guest));
    puts("PASS mission inbox copy, roles, FIFO/wrap, stale scope/ticket, overflow and baseline gate");
    return 0;
}
