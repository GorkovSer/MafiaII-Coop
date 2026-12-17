/* Owner-level synthetic exercise of the same load callbacks, exact six-slot
   history filter and local preview reducer used by the normal opt-in observer.
   No GOG runtime, UDP, second client, native quest write or shared grant. */
#include "../src/game/joe_local_preview.h"
#include "../src/game/load_cycle.h"
#include "../src/game/quest_name.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

typedef struct { CoopLoadCycle cycle; CoopJoeLocalPreview local; } Run;
static void event(Run *r,unsigned e) {
    CoopLoadCycleObserve(&r->cycle,e);
    CoopJoeLocalEvent(&r->local,e,r->cycle.starts);
}
static void load(Run *r) {
    event(r,32);event(r,9);event(r,10);event(r,13);event(r,33);
    assert(r->cycle.phase==COOP_LOAD_FINISH_OBSERVED && r->local.ready);
}
static CoopQuestObservation history(void) {
    static const unsigned ids[]={251010001,251010037,251010002,251010003,251010032,251010003};
    CoopQuestObservation q={.key=2,.kind=12,.child_count=6};
    for(unsigned i=0;i<6;i++) {
        char n[16];snprintf(n,sizeof(n),"%010u",ids[i]);
        q.children[i].slot=i;q.children[i].state=i<5;q.children[i].text_id=ids[i];
        assert(CoopQuestNameFromAscii(n,10,q.children[i].name_words));
    }
    return q;
}
static void sample(Run *r,uint64_t ms,uint32_t player,uint32_t ch,uint32_t part,
                   const CoopQuestObservation *q,CoopJoeLocalStatus expected) {
    int raw=CoopQuestJoeControlHistory(q) ? (int)q->children[5].state : -1;
    CoopJoeLocalSample(&r->local,ms,player,ch,part,raw);
    assert(r->local.status==expected);
}
#define H COOP_JOE_LOCAL_HIDDEN
#define A COOP_JOE_LOCAL_ACTIVE
#define D COOP_JOE_LOCAL_DONE
#define F COOP_JOE_LOCAL_FAILED
int main(void) {
    CoopQuestObservation q=history(),bad=q;
    Run r={0};event(&r,33);
    sample(&r,1000,41,2,1,&q,H);sample(&r,1500,41,2,1,&q,H);
    load(&r);
    sample(&r,2000,41,2,1,&q,H);event(&r,5);event(&r,7);
    sample(&r,2500,41,2,1,&q,A);q.children[5].state=1;
    sample(&r,3000,41,2,1,&q,D);sample(&r,3500,41,2,1,&q,D);
    CoopJoeLocalExpire(&r.local,4500);assert(r.local.status==D);
    CoopJoeLocalExpire(&r.local,4501);assert(r.local.status==H);
    sample(&r,4510,41,2,1,&q,H);q.children[5].state=0;
    sample(&r,5000,41,2,1,&q,H);sample(&r,5500,41,2,1,&q,H);
    /* Identical checkpoint/goal history after a real new load is independent. */
    load(&r);assert(r.local.load_starts==2);
    sample(&r,6000,41,2,1,&q,H);sample(&r,6500,41,2,1,&q,A);
    q.children[5].state=2;sample(&r,7000,41,2,1,&q,F);
    event(&r,34);assert(r.local.status==H);event(&r,35);
    sample(&r,7500,41,2,1,&q,H);
    load(&r);sample(&r,8000,41,2,1,&q,H); /* first terminal is never a completion */
    q.children[5].state=0;sample(&r,8500,41,2,1,&q,H);
    for(unsigned i=0;i<9;i++) {
        load(&r);
        sample(&r,9000,41,2,1,&q,H);sample(&r,9500,41,2,1,&q,A);
        bad=q;uint32_t player=41,ch=2,part=1;uint64_t when=10000;
        if(i==0) bad.child_count=5;  /* an older same-name child is done */
        if(i==1) bad.children[3].state=0;
        if(i==2) ++bad.children[0].name_words[0];
        if(i==3) player=0;
        if(i==4) part=2;
        if(i==5) ch=3;
        if(i==6) when=10501;
        if(i==7) when=9499;
        if(i==8) player=42;
        sample(&r,when,player,ch,part,&bad,H);
        bad=q;bad.children[5].state=1;sample(&r,11000,41,2,1,&bad,H);
    }
    unsigned stop[]={11,12,14,20,21,39,9,10,13,33};
    for(unsigned i=0;i<sizeof(stop)/sizeof(*stop);i++) {
        load(&r);sample(&r,12000,41,2,1,&q,H);sample(&r,12500,41,2,1,&q,A);
        event(&r,stop[i]);assert(r.local.status==H && !r.local.ready);
        sample(&r,13000,41,2,1,&q,H);sample(&r,13500,41,2,1,&q,H);
    }
    r.cycle.starts=UINT32_MAX;r.local.load_starts=UINT32_MAX;
    event(&r,32);event(&r,33);
    assert(!r.local.ready && r.cycle.phase==COOP_LOAD_EXHAUSTED);
    puts("PASS Joe local observer: live/load bracket, exact history, both terminals, stale/replay/withdrawal; no shared effect");
    return 0;
}
