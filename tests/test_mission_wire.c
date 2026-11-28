#include "../src/coop/mission_wire.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static CoopMissionScope scope(void) {
    CoopMissionScope s={0};
    s.session_id=UINT64_C(0x1020304050607080);
    s.connection_id=UINT64_C(0xfedcba9876543210);
    s.world_generation=7; s.host_epoch=9; s.checkpoint_key[0]=3; return s;
}
static void roundtrip(CoopMissionPacket *p) {
    unsigned char bytes[COOP_MISSION_WIRE_MAX+1],again[COOP_MISSION_WIRE_MAX+1];
    CoopMissionPacket decoded,zero={0};
    size_t length=CoopMissionEncode(p,bytes,sizeof(bytes));
    assert(length && bytes[8]==0x10 && bytes[15]==0x80);
    assert(CoopMissionDecode(bytes,length,&decoded));
    assert(CoopMissionEncode(&decoded,again,sizeof(again))==length);
    assert(!memcmp(bytes,again,length));
    memset(again,0xa5,sizeof(again));
    assert(!CoopMissionEncode(p,again,length-1));
    for(size_t i=0;i<sizeof(again);++i) assert(again[i]==0xa5);
    for(size_t cut=0;cut<length;++cut) {
        memset(&decoded,0xa5,sizeof(decoded));
        assert(!CoopMissionDecode(bytes,cut,&decoded));
        assert(!memcmp(&decoded,&zero,sizeof(zero)));
    }
    bytes[length]=0;
    assert(!CoopMissionDecode(bytes,length+1,&decoded));
    bytes[6]=1; assert(!CoopMissionDecode(bytes,length,&decoded)); bytes[6]=0;
    bytes[4]=1; assert(!CoopMissionDecode(bytes,length,&decoded)); bytes[4]=2;
    bytes[5]=99; assert(!CoopMissionDecode(bytes,length,&decoded));
}
int main(void) {
    CoopMissionPacket p={0},decoded;
    unsigned char bytes[COOP_MISSION_WIRE_MAX];
    p.type=COOP_MISSION_SNAPSHOT; p.payload.snapshot.scope=scope();
    roundtrip(&p); /* Empty initial baseline is a real packet. */
    p.payload.snapshot.count=COOP_MISSION_OBJECTIVES;
    p.payload.snapshot.revision=COOP_MISSION_OBJECTIVES;
    p.payload.snapshot.baseline_id=UINT64_C(0x8000000100000002);
    for(unsigned int i=0;i<COOP_MISSION_OBJECTIVES;++i) {
        CoopMissionObjective *o=&p.payload.snapshot.objectives[i];
        o->id=i+1; o->goal=4; o->status=COOP_OBJECTIVE_ACTIVE;
    }
    roundtrip(&p);
    size_t length=CoopMissionEncode(&p,bytes,sizeof(bytes));
    assert(length==COOP_MISSION_WIRE_MAX);
    bytes[83]=COOP_MISSION_OBJECTIVES+1;
    assert(!CoopMissionDecode(bytes,length,&decoded));
    p.payload.snapshot.objectives[1].id=1;
    assert(!CoopMissionEncode(&p,bytes,sizeof(bytes)));
    memset(&p,0,sizeof(p)); p.type=COOP_MISSION_DELTA;
    p.payload.delta.scope=scope(); p.payload.delta.base_revision=UINT64_C(0x100000001);
    p.payload.delta.revision=p.payload.delta.base_revision+1;
    p.payload.delta.objective=(CoopMissionObjective){4,COOP_OBJECTIVE_DONE,1,1};
    roundtrip(&p);
    p.payload.delta.base_revision=UINT64_MAX; p.payload.delta.revision=0;
    assert(!CoopMissionEncode(&p,bytes,sizeof(bytes)));
    memset(&p,0,sizeof(p)); p.type=COOP_MISSION_ACK;
    p.payload.control.scope=scope(); p.payload.control.revision=UINT64_MAX;
    roundtrip(&p); p.type=COOP_MISSION_RESYNC;
    p.payload.control.baseline_id=UINT64_C(0x8000000100000002); roundtrip(&p);
    p.payload.control.baseline_id=0; assert(!CoopMissionEncode(&p,bytes,sizeof(bytes)));
    p.type=COOP_MISSION_ACK; p.payload.control.baseline_id=1;
    assert(!CoopMissionEncode(&p,bytes,sizeof(bytes)));
    p.payload.control.baseline_id=0;
    memset(p.payload.control.scope.checkpoint_key,0,32);
    assert(!CoopMissionEncode(&p,bytes,sizeof(bytes)));
    assert(!CoopMissionDecode(NULL,0,&decoded) && !decoded.type);
    puts("PASS mission codec endian/roundtrip, truncation, bounds, malformed data and zero-on-refusal");
    return 0;
}
