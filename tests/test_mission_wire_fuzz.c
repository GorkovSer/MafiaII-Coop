/* Deterministic parser properties with unreadable input guard page. Synthetic
   packets only: no sockets, Mafia, authority producer or game application. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../src/coop/mission_wire.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint32_t random_state=0x72a63f19u;
static uint32_t random_word(void) {
    random_state^=random_state<<13;random_state^=random_state>>17;random_state^=random_state<<5;
    return random_state;
}
static CoopMissionScope scope(void) {
    CoopMissionScope s={0};s.session_id=1;s.connection_id=2;s.world_generation=3;s.host_epoch=4;
    s.checkpoint_key[0]=5;return s;
}
static size_t seeds(unsigned char packets[4][COOP_MISSION_WIRE_MAX],size_t lengths[4]) {
    CoopMissionPacket p={0};p.type=COOP_MISSION_SNAPSHOT;
    p.payload.snapshot.scope=scope();p.payload.snapshot.revision=COOP_MISSION_OBJECTIVES;
    p.payload.snapshot.count=COOP_MISSION_OBJECTIVES;p.payload.snapshot.baseline_id=7;
    for(uint32_t i=0;i<COOP_MISSION_OBJECTIVES;++i)
        p.payload.snapshot.objectives[i]=(CoopMissionObjective){i+1,COOP_OBJECTIVE_ACTIVE,0,100};
    lengths[0]=CoopMissionEncode(&p,packets[0],COOP_MISSION_WIRE_MAX);
    memset(&p,0,sizeof(p));p.type=COOP_MISSION_DELTA;p.payload.delta.scope=scope();
    p.payload.delta.base_revision=32;p.payload.delta.revision=33;
    p.payload.delta.objective=(CoopMissionObjective){1,COOP_OBJECTIVE_DONE,100,100};
    lengths[1]=CoopMissionEncode(&p,packets[1],COOP_MISSION_WIRE_MAX);
    memset(&p,0,sizeof(p));p.type=COOP_MISSION_ACK;p.payload.control.scope=scope();
    p.payload.control.revision=32;
    lengths[2]=CoopMissionEncode(&p,packets[2],COOP_MISSION_WIRE_MAX);
    p.type=COOP_MISSION_RESYNC;p.payload.control.baseline_id=9;
    lengths[3]=CoopMissionEncode(&p,packets[3],COOP_MISSION_WIRE_MAX);
    for(unsigned int i=0;i<4;++i) assert(lengths[i]);
    return lengths[0];
}
static int check(const unsigned char *input,size_t length) {
    struct {uint64_t before;CoopMissionPacket packet;uint64_t after;} output;
    const uint64_t canary=UINT64_C(0xb582d1fa406c7e93);
    output.before=output.after=canary;memset(&output.packet,0xaa,sizeof(output.packet));
    int accepted=CoopMissionDecode(input,length,&output.packet);
    assert(output.before==canary && output.after==canary);
    if(!accepted) {
        CoopMissionPacket zero={0};assert(!memcmp(&output.packet,&zero,sizeof(zero)));
        return 0;
    }
    struct {uint64_t before;unsigned char bytes[COOP_MISSION_WIRE_MAX];uint64_t after;} encoded;
    encoded.before=encoded.after=canary;memset(encoded.bytes,0x5a,sizeof(encoded.bytes));
    size_t encoded_length=CoopMissionEncode(&output.packet,encoded.bytes,sizeof(encoded.bytes));
    assert(encoded_length==length && !memcmp(encoded.bytes,input,length));
    assert(encoded.before==canary && encoded.after==canary);
    for(size_t i=length;i<sizeof(encoded.bytes);++i) assert(encoded.bytes[i]==0x5a);
    /* A too-small capacity may write a prefix, never anything past capacity. */
    size_t capacity=random_word()%length;
    memset(encoded.bytes,0x5a,sizeof(encoded.bytes));
    assert(!CoopMissionEncode(&output.packet,encoded.bytes,capacity));
    assert(encoded.before==canary && encoded.after==canary);
    for(size_t i=capacity;i<sizeof(encoded.bytes);++i) assert(encoded.bytes[i]==0x5a);
    return 1;
}
int main(void) {
    SYSTEM_INFO system;GetSystemInfo(&system);size_t page=system.dwPageSize;
    assert(page>COOP_MISSION_WIRE_MAX+8);
    unsigned char *memory=VirtualAlloc(NULL,page*2,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    assert(memory);DWORD old;
    assert(VirtualProtect(memory+page,page,PAGE_NOACCESS,&old));
    unsigned char packets[4][COOP_MISSION_WIRE_MAX],trial[COOP_MISSION_WIRE_MAX+8];size_t lengths[4];
    assert(seeds(packets,lengths)==COOP_MISSION_WIRE_MAX);
    uint32_t accepted=0,rejected=0;
    for(unsigned int iteration=0;iteration<100000;++iteration) {
        size_t length;
        if(iteration<20000) {
            length=random_word()%sizeof(trial);
            for(size_t i=0;i<length;++i) trial[i]=(unsigned char)random_word();
        } else {
            unsigned int seed=random_word()%4;length=lengths[seed];memcpy(trial,packets[seed],length);
            switch(random_word()%6) {
            case 0:trial[random_word()%length]=(unsigned char)random_word();break;
            case 1:trial[random_word()%length]^=(unsigned char)(1u<<(random_word()%8));break;
            case 2:length=random_word()%length;break;
            case 3: {
                size_t tail=1+random_word()%7;
                for(size_t i=0;i<tail;++i) trial[length+i]=(unsigned char)random_word();
                length+=tail;break;
            }
            case 4:break; /* Positive seeds keep a reject-all implementation from passing. */
            default:for(unsigned int i=0;i<4;++i) trial[random_word()%length]=(unsigned char)random_word();break;
            }
        }
        unsigned char *at=memory+page-length;memcpy(at,trial,length);
        /* Exactly length bytes are readable before the next inaccessible page.
           For length0, the pointer itself is inaccessible and must not be read. */
        if(check(at,length)) ++accepted;else ++rejected;
    }
    assert(accepted>1000 && rejected>1000);
    assert(VirtualFree(memory,0,MEM_RELEASE));
    printf("PASS mission codec properties: cases=100000 accepted=%lu rejected=%lu guard_page=1 canonical_roundtrip=1 output_bounds=1; synthetic only\n",
        (unsigned long)accepted,(unsigned long)rejected);
    return 0;
}
