#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/game/restore_chain.h"
typedef struct { unsigned calls,fail,mutate; } Reader;
static int read_fake(void *context,uint32_t address,void *out,size_t size) {
    Reader *r=context;
    ++r->calls;
    if(r->calls==r->fail) return 0;
    uint32_t pair[]={0xa000,0xa000},object[]={0x197343c,0,1},mode=2;
    if(address==0x1cc3968 && size==8) memcpy(out,pair,8);
    else if(address==0xa000 && size==12) memcpy(out,object,12);
    else if(address==0x1cc39c0 && size==4) memcpy(out,&mode,4);
    else return 0;
    if(r->calls==r->mutate) *(unsigned char *)out^=1;
    return 1;
}
static CoopQuestObservation joe(void) {
    CoopQuestObservation q={.key=2,.kind=12,.child_count=6};
    const unsigned ids[]={251010001,251010037,251010002,251010003,251010032,251010003};
    for(unsigned i=0;i<6;++i) {
        char name[16];snprintf(name,sizeof(name),"%010u",ids[i]);
        q.children[i].slot=i;q.children[i].state=i!=5;q.children[i].text_id=ids[i];
        assert(CoopQuestNameFromAscii(name,10,q.children[i].name_words));
    }
    return q;
}
static void load(CoopRestoreChain *s,uint32_t mode) {
    CoopChainRequest(s,1,mode,0xa000);CoopChainRead(s,1,0);CoopChainOuter(s,1);
    CoopChainEvent(s,32);
    if(mode==2) {CoopChainEvent(s,9);CoopChainEvent(s,10);CoopChainEvent(s,13);}
    CoopChainEvent(s,33);CoopChainReturn(s,1,1,100);
    assert(s->phase==COOP_CHAIN_RETURNED && !s->operation);
}
static void active(CoopRestoreChain *s) {
    CoopQuestObservation q=joe();
    load(s,2);CoopChainSample(s,101,7,2,1,&q);
    assert(s->phase==COOP_CHAIN_RETURNED);
    CoopChainSample(s,351,7,2,1,&q);assert(s->phase==COOP_CHAIN_ACTIVE);
}
int main(void) {
    Reader r={0};assert(CoopChainOperation(read_fake,&r,0xa000,1,2) && r.calls==6);
    for(unsigned i=1;i<=6;++i) {
        r=(Reader){.fail=i};assert(!CoopChainOperation(read_fake,&r,0xa000,1,2));
        r=(Reader){.mutate=i};assert(!CoopChainOperation(read_fake,&r,0xa000,1,2));
    }
    assert(!CoopChainOperation(read_fake,&r,0xa004,1,2));
    assert(!CoopChainOperation(read_fake,&r,0xa000,1,1));
    assert(!CoopChainOperation(read_fake,&r,0xa000,2,2));
    CoopRestoreChain s={0};
    CoopQuestObservation q=joe();
    active(&s);q.children[5].state=1;
    CoopChainSample(&s,601,7,2,1,&q);assert(s.phase==COOP_CHAIN_FINISHED);
    assert(s.terminal_from_ms==351 && CoopChainJoeFresh(&s,601) && CoopChainJoeFresh(&s,1601));
    assert(!CoopChainJoeFresh(&s,600) && !CoopChainJoeFresh(&s,1602));
    CoopRestoreChain ambiguous=s;
    ambiguous.transition.previous.children[3].state=0;
    assert(!CoopChainJoeFresh(&ambiguous,601));
    ambiguous=s;ambiguous.transition.selected.slot=3;
    assert(!CoopChainJoeFresh(&ambiguous,601));
    CoopChainSample(&s,851,7,2,1,&q);assert(s.phase==COOP_CHAIN_FINISHED && s.generation==1);
    CoopChainEvent(&s,34);assert(!s.phase && s.terminal_paused && !CoopChainJoeFresh(&s,852));
    CoopChainEvent(&s,35);assert(s.terminal_paused);
    ambiguous=s;CoopChainEvent(&ambiguous,14);assert(!ambiguous.terminal_paused);
    load(&s,1);assert(s.generation==2 && !s.terminal_paused);
    CoopChainSample(&s,101,7,2,1,&q);assert(!s.phase);
    active(&s);q.children[5].state=2;CoopChainSample(&s,601,7,2,1,&q);assert(s.phase==COOP_CHAIN_FAILED);
    active(&s);CoopChainEvent(&s,34);CoopChainEvent(&s,35);
    CoopChainSample(&s,601,7,2,1,&q);assert(!s.phase);
    active(&s);CoopChainSample(&s,601,8,2,1,&q);assert(!s.phase);
    active(&s);CoopChainSample(&s,1501,7,2,1,&q);assert(!s.phase);
    for(unsigned i=0;i<6;++i) {
        q=joe();active(&s);
        if(i==0) q.child_count=5;
        if(i==1) q.children[3].state=0;
        if(i==2) ++q.children[5].text_id;
        if(i==3) ++q.children[2].name_words[0];
        if(i==4) q.kind=1;
        if(i==5) q.key=3;
        CoopChainSample(&s,601,7,2,1,&q);assert(s.phase!=COOP_CHAIN_ACTIVE);
    }
    q=joe();
    active(&s);CoopChainSample(&s,601,7,2,2,&q);assert(s.phase!=COOP_CHAIN_ACTIVE);
    active(&s);CoopChainSample(&s,601,0,2,1,&q);assert(s.phase!=COOP_CHAIN_ACTIVE);
    active(&s);CoopChainSample(&s,601,7,2,1,NULL);assert(s.phase!=COOP_CHAIN_ACTIVE);
    unsigned events[]={9,10,11,12,13,14,20,21,32,33,39};
    for(unsigned i=0;i<sizeof(events)/sizeof(*events);++i) {
        active(&s);CoopChainEvent(&s,events[i]);assert(!s.phase);
    }
    CoopChainRequest(&s,1,2,0xa000);CoopChainRead(&s,1,-3);assert(!s.phase);
    CoopChainRequest(&s,1,2,0xa000);CoopChainRead(&s,2,0);assert(!s.phase);
    CoopChainRequest(&s,1,2,0xa000);CoopChainOuter(&s,1);assert(!s.phase);
    CoopChainRequest(&s,1,2,0xa000);CoopChainRead(&s,1,0);CoopChainOuter(&s,1);
    CoopChainEvent(&s,32);CoopChainEvent(&s,32);CoopChainEvent(&s,33);CoopChainReturn(&s,1,1,10);
    assert(!s.phase);
    CoopChainRequest(&s,1,2,0xa000);CoopChainRead(&s,1,0);CoopChainOuter(&s,1);
    CoopChainEvent(&s,32);CoopChainEvent(&s,33);CoopChainReturn(&s,1,0,10);assert(!s.phase);
    active(&s);CoopChainRequest(&s,1,1,0);assert(!s.phase);
    s.generation=UINT32_MAX;CoopChainRequest(&s,1,1,0xa000);assert(!s.phase);
    puts("PASS same-ID Continue/restart, operation rereads, bad/partial loads, withdrawal, scoped Joe history, pause and terminal transitions (local only)");
    return 0;
}
