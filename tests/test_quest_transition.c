#include "../src/game/quest_transition.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static CoopQuestObservation sample(void) {
    CoopQuestObservation s={0};s.key=2;s.kind=12;s.child_count=2;
    s.children[0]=(CoopObjectiveObservation){0,251010003,1,{2772642291u,322605919u}};
    s.children[1]=(CoopObjectiveObservation){1,251010003,0,{2772642291u,322605919u}};
    return s;
}
static CoopQuestTransitionResult observe(CoopQuestTransition *t,CoopQuestObservation *s,
    uint64_t now,uint64_t continuity,int live,CoopQuestTransitionEvidence *out) {
    return CoopQuestTransitionObserve(t,COOP_QUEST_OBSERVATION_OBSERVED,s,"0251010003",10,now,continuity,live,out);
}
int main(void) {
    CoopQuestTransition t;CoopQuestTransitionEvidence out,zero={0};
    CoopQuestObservation s=sample();
    assert(!CoopQuestTransitionInit(NULL,1000));
    assert(!CoopQuestTransitionInit(&t,0) && !CoopQuestTransitionInit(&t,60001));
    assert(CoopQuestTransitionInit(&t,1000));
    assert(observe(&t,&s,0,1,1,&out)==COOP_QUEST_TRANSITION_BASELINE);
    assert(!memcmp(&out,&zero,sizeof(out)));
    assert(observe(&t,&s,500,1,1,&out)==COOP_QUEST_TRANSITION_UNCHANGED);
    s.children[1].state=1;
    assert(observe(&t,&s,1500,1,1,&out)==COOP_QUEST_TRANSITION_FINISHED);
    assert(out.before.slot==1 && !out.before.state && out.after.state==1 &&
        out.before_ms==500 && out.after_ms==1500);
    assert(observe(&t,&s,1501,1,1,&out)==COOP_QUEST_TRANSITION_UNCHANGED);
    assert(!memcmp(&out,&zero,sizeof(out)));
    /* A newly appended same-name child is a fresh baseline, not completion
       of the previous slot. Neither child identity nor names are authority. */
    s=sample();assert(CoopQuestTransitionInit(&t,1000));
    observe(&t,&s,1000,1,1,&out);
    s.children[1].state=1;s.child_count=3;
    s.children[2]=(CoopObjectiveObservation){2,251010003,0,{2772642291u,322605919u}};
    assert(observe(&t,&s,1500,1,1,&out)==COOP_QUEST_TRANSITION_BASELINE);
    assert(!memcmp(&out,&zero,sizeof(out)));
    s.children[2].state=1;
    assert(observe(&t,&s,2000,1,1,&out)==COOP_QUEST_TRANSITION_FINISHED && out.after.slot==2);
    /* Subtraction is bounded even at the last uint64 clock values. */
    s=sample();assert(CoopQuestTransitionInit(&t,1000));
    observe(&t,&s,UINT64_MAX-500,UINT64_MAX,1,&out);
    s.children[1].state=1;
    assert(observe(&t,&s,UINT64_MAX,UINT64_MAX,1,&out)==COOP_QUEST_TRANSITION_FINISHED);
    s.children[1].state=0;
    assert(observe(&t,&s,0,UINT64_MAX,1,&out)==COOP_QUEST_TRANSITION_BASELINE);
    /* Terminal states present at attach/restoration do not emit events. */
    for(uint32_t terminal=1;terminal<=2;++terminal) {
        s=sample();s.children[1].state=terminal;
        assert(CoopQuestTransitionInit(&t,1000));
        assert(observe(&t,&s,100,1,1,&out)==COOP_QUEST_TRANSITION_BASELINE);
        assert(!memcmp(&out,&zero,sizeof(out)));
    }
    /* Every continuity break between active and terminal refuses completion. */
    for(unsigned int which=0;which<12;++which) {
        s=sample();assert(CoopQuestTransitionInit(&t,1000));
        assert(observe(&t,&s,1000,1,1,&out)==COOP_QUEST_TRANSITION_BASELINE);
        uint64_t now=1500,series=1;int live=1;
        s.children[1].state=1;
        switch(which) {
            case 0: now=1000;break;
            case 1: now=999;break;
            case 2: now=2001;break;
            case 3: series=2;break;
            case 4: live=0;break;
            case 5: s.key++;break;
            case 6: s.kind++;break;
            case 7: s.child_count=1;break;
            case 8: s.children[0].text_id++;break;
            case 9: s.children[0].name_words[0]++;break;
            case 10: s.children[0].slot=3;break;
            case 11: s.state=2;break;
        }
        CoopQuestTransitionResult r=observe(&t,&s,now,series,live,&out);
        assert(r==COOP_QUEST_TRANSITION_RESET || r==COOP_QUEST_TRANSITION_BASELINE);
        assert(!memcmp(&out,&zero,sizeof(out)));
    }
    for(unsigned int failure=0;failure<5;++failure) {
        s=sample();assert(CoopQuestTransitionInit(&t,1000));
        assert(observe(&t,&s,1000,1,1,&out)==COOP_QUEST_TRANSITION_BASELINE);
        assert(CoopQuestTransitionObserve(&t,(CoopQuestObservationStatus)failure,&s,
            "0251010003",10,1500,1,1,&out)==COOP_QUEST_TRANSITION_RESET);
        s.children[1].state=1;
        assert(observe(&t,&s,2000,1,1,&out)==COOP_QUEST_TRANSITION_BASELINE);
    }
    s=sample();assert(CoopQuestTransitionInit(&t,1000));observe(&t,&s,0,1,1,&out);
    s.children[1].state=2;
    assert(observe(&t,&s,500,1,1,&out)==COOP_QUEST_TRANSITION_FAILED);
    s.children[1].state=0;
    assert(observe(&t,&s,1000,1,1,&out)==COOP_QUEST_TRANSITION_BASELINE);
    s.children[1].state=3;
    assert(observe(&t,&s,1500,1,1,&out)==COOP_QUEST_TRANSITION_RESET);
    s=sample();assert(observe(&t,&s,2000,0,1,&out)==COOP_QUEST_TRANSITION_RESET);
    assert(observe(&t,&s,2000,1,2,&out)==COOP_QUEST_TRANSITION_RESET);
    observe(&t,&s,2000,1,1,&out);
    assert(CoopQuestTransitionObserve(&t,COOP_QUEST_OBSERVATION_OBSERVED,&s,
        "missing",7,2500,1,1,&out)==COOP_QUEST_TRANSITION_RESET);
    assert(!memcmp(&out,&zero,sizeof(out)));
    assert(observe(&t,&s,3000,1,1,NULL)==COOP_QUEST_TRANSITION_RESET && !t.have_previous);
    assert(observe(NULL,&s,3000,1,1,&out)==COOP_QUEST_TRANSITION_RESET);
    puts("PASS quest transition evidence: terminal attach, duplicates, completion/failure once, continuity/refusal; synthetic only");
    return 0;
}
