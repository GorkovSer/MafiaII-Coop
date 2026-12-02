#include "quest_transition.h"
#include <string.h>

int CoopQuestTransitionInit(CoopQuestTransition *s,uint32_t max_gap_ms) {
    if(!s) return 0;
    memset(s,0,sizeof(*s));
    if(!max_gap_ms || max_gap_ms>60000) return 0;
    s->max_gap_ms=max_gap_ms;return 1;
}
static void forget(CoopQuestTransition *s) {
    uint32_t gap=s->max_gap_ms;
    memset(s,0,sizeof(*s));s->max_gap_ms=gap;
}
static int same_history(const CoopQuestObservation *a,const CoopQuestObservation *b) {
    if(a->key!=b->key || a->kind!=b->kind || a->child_count!=b->child_count) return 0;
    for(uint32_t i=0;i<a->child_count;++i) {
        const CoopObjectiveObservation *x=&a->children[i],*y=&b->children[i];
        if(x->slot!=y->slot || x->text_id!=y->text_id ||
           x->name_words[0]!=y->name_words[0] || x->name_words[1]!=y->name_words[1]) return 0;
    }
    return 1;
}
CoopQuestTransitionResult CoopQuestTransitionObserve(CoopQuestTransition *s,
    CoopQuestObservationStatus status,const CoopQuestObservation *snapshot,
    const char *name,size_t length,uint64_t now,uint64_t continuity,
    int live_tick,CoopQuestTransitionEvidence *out) {
    if(out) memset(out,0,sizeof(*out));
    if(!s) return COOP_QUEST_TRANSITION_RESET;
    CoopObjectiveObservation selected={0};
    if(!out || !s->max_gap_ms || s->max_gap_ms>60000 || !continuity || live_tick!=1 ||
       status!=COOP_QUEST_OBSERVATION_OBSERVED || !snapshot || snapshot->state!=0 ||
       snapshot->kind>255 || !CoopQuestFindObjectiveByAsciiName(snapshot,name,length,&selected) ||
       selected.state>2) {
        forget(s);return COOP_QUEST_TRANSITION_RESET;
    }
    CoopQuestTransitionResult result=COOP_QUEST_TRANSITION_BASELINE;
    int continuous=s->have_previous && s->continuity==continuity &&
        now>s->observed_ms && now-s->observed_ms<=s->max_gap_ms &&
        selected.slot==s->selected.slot && same_history(&s->previous,snapshot);
    if(continuous) {
        if(selected.state==s->selected.state) result=COOP_QUEST_TRANSITION_UNCHANGED;
        else if(s->selected.state==0) {
            result=selected.state==1 ? COOP_QUEST_TRANSITION_FINISHED : COOP_QUEST_TRANSITION_FAILED;
            out->before=s->selected;out->after=selected;
            out->before_ms=s->observed_ms;out->after_ms=now;
        }
        /* A terminal->active/other-terminal change is a new baseline, never
           an inferred restart, new host objective or another completion. */
    }
    s->have_previous=1;s->continuity=continuity;s->observed_ms=now;
    s->previous=*snapshot;s->selected=selected;
    return result;
}
