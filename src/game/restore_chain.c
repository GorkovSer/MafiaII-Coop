#include "restore_chain.h"
#include <string.h>

int CoopChainOperation(CoopQuestReadMemory read,void *context,
                       uint32_t op,uint32_t id,uint32_t mode) {
    uint32_t pair[2],object[3],again[3],closing[2],current_mode,closing_mode;
    if(!read || !op || (op&3u) || op>UINT32_MAX-11u || !id || id>INT32_MAX ||
       (mode!=1 && mode!=2)) return 0;
    return read(context,0x1cc3968,pair,8) && pair[0]==op && pair[1]==op &&
        read(context,0x1cc39c0,&current_mode,4) && current_mode==mode &&
        read(context,op,object,12) && object[0]==0x197343c && object[2]==id &&
        read(context,op,again,12) && !memcmp(object,again,12) &&
        read(context,0x1cc39c0,&closing_mode,4) && closing_mode==mode &&
        read(context,0x1cc3968,closing,8) && !memcmp(pair,closing,8);
}
void CoopChainClose(CoopRestoreChain *s) {
    uint32_t generation=s->generation;
    memset(s,0,sizeof(*s));s->generation=generation;
}
void CoopChainRequest(CoopRestoreChain *s,uint32_t id,uint32_t mode,uint32_t operation) {
    CoopChainClose(s);
    if(s->generation==UINT32_MAX) return;
    ++s->generation;
    if(!operation || !id || id>INT32_MAX || (mode!=1 && mode!=2)) return;
    s->id=id;s->mode=mode;s->operation=operation;s->phase=COOP_CHAIN_REQUESTED;
}
void CoopChainRead(CoopRestoreChain *s,uint32_t id,int result) {
    if(s->phase!=COOP_CHAIN_REQUESTED || s->id!=id || result) CoopChainClose(s);
    else s->phase=COOP_CHAIN_READ;
}
void CoopChainOuter(CoopRestoreChain *s,uint32_t id) {
    if(s->phase!=COOP_CHAIN_READ || s->id!=id) CoopChainClose(s);
    else s->phase=COOP_CHAIN_RESTORING;
}
static void reset_sample(CoopRestoreChain *s) {
    s->phase=COOP_CHAIN_RETURNED;s->terminal_from_ms=0;
    s->player=0;
    CoopQuestTransitionInit(&s->transition,1000);
}
void CoopChainEvent(CoopRestoreChain *s,unsigned event) {
    switch(event) {
    case 32:
        if(s->phase!=COOP_CHAIN_RESTORING) CoopChainClose(s);
        else s->phase=COOP_CHAIN_INIT;
        break;
    case 9:case 10:case 13:
        /* Initial Continue opens the scene inside INIT. A same-scene restart
           can omit all three, but an unbracketed open invalidates old data. */
        if(s->phase!=COOP_CHAIN_INIT) CoopChainClose(s);
        break;
    case 33:
        if(s->phase!=COOP_CHAIN_INIT) CoopChainClose(s);
        else s->phase=COOP_CHAIN_POSTLOAD;
        break;
    case 4:case 34:case 35:
        if(s->phase==COOP_CHAIN_RETURNED || s->phase==COOP_CHAIN_ACTIVE) reset_sample(s);
        else if(s->phase==COOP_CHAIN_FINISHED || s->phase==COOP_CHAIN_FAILED) {
            CoopChainClose(s);s->terminal_paused=1;
        }
        break;
    case 11:case 12:case 14:case 20:case 21:case 39:
        CoopChainClose(s);break;
    }
}
void CoopChainReturn(CoopRestoreChain *s,uint32_t id,unsigned result,uint64_t now) {
    if(s->phase!=COOP_CHAIN_POSTLOAD || s->id!=id || result!=1) {
        CoopChainClose(s);return;
    }
    s->operation=0;s->returned=now;reset_sample(s);
}

/* Only the approved Joe control scene. The early five-child record contains
   a completed same-name goal at slot 3. Do not guess from the reverse lookup,
   text, or last match: require all six identities and all previous outcomes. */
static int joe_history(const CoopQuestObservation *q) {
    static const uint32_t ids[]={251010001,251010037,251010002,251010003,251010032,251010003};
    static const char names[][11]={"0251010001","0251010037","0251010002",
                                   "0251010003","0251010032","0251010003"};
    if(!q || q->key!=2 || q->kind!=12 || q->state || q->child_count!=6) return 0;
    for(uint32_t i=0;i<6;++i) {
        const CoopObjectiveObservation *child=&q->children[i];
        uint32_t words[2];
        if(child->slot!=i || child->text_id!=ids[i] ||
           !CoopQuestNameFromAscii(names[i],10,words) ||
           memcmp(words,child->name_words,sizeof(words)) ||
           (i<5 ? child->state!=1 : child->state>2)) return 0;
    }
    return 1;
}
void CoopChainSample(CoopRestoreChain *s,uint64_t now,uint32_t player,
    uint32_t chapter,uint32_t part,const CoopQuestObservation *q) {
    if(s->phase!=COOP_CHAIN_RETURNED && s->phase!=COOP_CHAIN_ACTIVE) return;
    if(now<s->returned || (s->transition.have_previous && now<s->transition.observed_ms)) {
        CoopChainClose(s);return;
    }
    if(now==s->returned || !player || chapter!=2 || part!=1 || !joe_history(q)) {
        reset_sample(s);return;
    }
    if(s->player!=player) reset_sample(s);
    s->player=player;
    CoopQuestTransitionEvidence change;
    CoopQuestTransitionResult result=CoopQuestTransitionObserve(&s->transition,
        COOP_QUEST_OBSERVATION_OBSERVED,q,"0251010003",10,now,s->generation,1,&change);
    if(s->phase==COOP_CHAIN_ACTIVE && (result==COOP_QUEST_TRANSITION_FINISHED ||
       result==COOP_QUEST_TRANSITION_FAILED)) {
        s->terminal_from_ms=change.before_ms;
        s->phase=result==COOP_QUEST_TRANSITION_FINISHED ? COOP_CHAIN_FINISHED : COOP_CHAIN_FAILED;
    } else if(q->children[5].state) {
        /* No stable active baseline before a terminal value. Do not interpret
           an in-place regression after this as a new attempt. */
        CoopChainClose(s);
    } else s->phase=result==COOP_QUEST_TRANSITION_UNCHANGED ?
        COOP_CHAIN_ACTIVE : COOP_CHAIN_RETURNED;
}

int CoopChainJoeFresh(const CoopRestoreChain *s,uint64_t now) {
    if(!s || !s->generation || !s->player || !s->id || s->operation ||
       (s->mode!=1 && s->mode!=2)) return 0;
    uint32_t expected;
    switch(s->phase) {
    case COOP_CHAIN_ACTIVE: expected=0;break;
    case COOP_CHAIN_FINISHED: expected=1;break;
    case COOP_CHAIN_FAILED: expected=2;break;
    default:return 0;
    }
    const CoopQuestTransition *t=&s->transition;
    if(!t->have_previous || t->continuity!=s->generation || t->max_gap_ms!=1000 ||
       t->observed_ms<=s->returned || now<t->observed_ms || now-t->observed_ms>1000 ||
       !joe_history(&t->previous) || t->selected.state!=expected ||
       memcmp(&t->selected,&t->previous.children[5],sizeof(t->selected))) return 0;
    if(!expected) return !s->terminal_from_ms;
    return s->terminal_from_ms>s->returned && s->terminal_from_ms<t->observed_ms &&
        t->observed_ms-s->terminal_from_ms<=1000;
}
