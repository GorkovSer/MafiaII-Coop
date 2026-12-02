#include "quest_observation.h"
#include <string.h>
#define QUEST_MAIN 0x1cbfed8u
#define QUEST_MAIN_TABLE 0x196c394u
#define QUEST_SAVE_TABLE 0x196aeccu
#define QUEST_TABLE 0x196be94u
#define OBJECTIVE_TABLE 0x196aed8u
typedef struct {uint32_t at;unsigned char bytes[24];} PathEntry;
static uint32_t word(const unsigned char *p) {
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static int take(CoopQuestReadMemory read,void *context,uint32_t at,void *out,size_t size) {
    return at && !(at&3u) && size && size<=UINT32_MAX &&
        (uint64_t)at+size<=UINT64_C(0x100000000) && read(context,at,out,size)==1;
}
static int stable_path(CoopQuestReadMemory read,void *context,const PathEntry *path,
    uint32_t used,uint32_t sentinel,const unsigned char head[24],const unsigned char root[36]) {
    unsigned char again[36];
    for (uint32_t i=0;i<used;++i)
        if (!take(read,context,path[i].at,again,24) || memcmp(again,path[i].bytes,24)) return 0;
    return take(read,context,sentinel,again,24) && !memcmp(again,head,24) &&
        take(read,context,QUEST_MAIN,again,36) && !memcmp(again,root,36);
}
CoopQuestObservationStatus CoopObserveQuest(CoopQuestReadMemory read,void *context,
    uint32_t key,CoopQuestObservation *out) {
    if (!out) return COOP_QUEST_OBSERVATION_UNAVAILABLE;
    memset(out,0,sizeof(*out));
    if (!read) return COOP_QUEST_OBSERVATION_UNAVAILABLE;
    unsigned char root[36],head[24],parent[24],vector[12],array[32*4];
    unsigned char children[32][32],again[36];
    uint32_t pointers[32];
    PathEntry path[COOP_QUEST_OBSERVATION_PATH];
    if (!take(read,context,QUEST_MAIN,root,sizeof(root))) return COOP_QUEST_OBSERVATION_UNAVAILABLE;
    if (word(root)!=QUEST_MAIN_TABLE || word(root+4)!=QUEST_SAVE_TABLE ||
        word(root+12)!=28 || word(root+16)!=QUEST_MAIN) return COOP_QUEST_OBSERVATION_LAYOUT;
    uint32_t sentinel=word(root+24),count=word(root+28),used=0;
    if (count>COOP_QUEST_OBSERVATION_PATH) return COOP_QUEST_OBSERVATION_BUDGET;
    if (!take(read,context,sentinel,head,sizeof(head))) return COOP_QUEST_OBSERVATION_UNAVAILABLE;
    if (head[21]!=1) return COOP_QUEST_OBSERVATION_LAYOUT;
    uint32_t at=word(head+4),previous=sentinel,value=0;
    if (count && at==sentinel) return COOP_QUEST_OBSERVATION_LAYOUT;
    uint64_t lower=0,upper=UINT64_C(0x100000000);
    while (at!=sentinel) {
        if (used>=count) return COOP_QUEST_OBSERVATION_LAYOUT;
        for (uint32_t i=0;i<used;++i) if (path[i].at==at) return COOP_QUEST_OBSERVATION_LAYOUT;
        PathEntry *entry=&path[used++];entry->at=at;
        if (!take(read,context,at,entry->bytes,24)) return COOP_QUEST_OBSERVATION_UNAVAILABLE;
        const unsigned char *node=entry->bytes;
        uint32_t found=word(node+12);
        if (node[21] || word(node+4)!=previous || found<lower || found>=upper)
            return COOP_QUEST_OBSERVATION_LAYOUT;
        if (found==key) {value=word(node+16);break;}
        previous=at;
        if (key>found) {at=word(node);lower=(uint64_t)found+1;}
        else {at=word(node+8);upper=found;}
    }
    if (!value) {
        if (at!=sentinel) return COOP_QUEST_OBSERVATION_LAYOUT;
        return stable_path(read,context,path,used,sentinel,head,root) ?
            COOP_QUEST_OBSERVATION_NOT_FOUND : COOP_QUEST_OBSERVATION_CHANGED;
    }
    if (!take(read,context,value,parent,24)) return COOP_QUEST_OBSERVATION_UNAVAILABLE;
    if (word(parent)!=QUEST_TABLE || word(parent+12)!=key) return COOP_QUEST_OBSERVATION_LAYOUT;
    if ((uint64_t)value+0x44>UINT64_C(0x100000000) ||
        !take(read,context,value+0x38,vector,12)) return COOP_QUEST_OBSERVATION_UNAVAILABLE;
    uint32_t begin=word(vector),end=word(vector+4),capacity=word(vector+8);
    if (((begin|end|capacity)&3u) || begin>end || end>capacity || (!begin&&(end||capacity)))
        return COOP_QUEST_OBSERVATION_LAYOUT;
    uint32_t amount=(end-begin)/4;
    if ((capacity-begin)/4>COOP_QUEST_OBSERVATION_CHILDREN) return COOP_QUEST_OBSERVATION_BUDGET;
    if (amount && !take(read,context,begin,array,amount*4)) return COOP_QUEST_OBSERVATION_UNAVAILABLE;
    for (uint32_t i=0;i<amount;++i) {
        pointers[i]=word(array+i*4);
        for (uint32_t j=0;j<i;++j) if (pointers[j]==pointers[i]) return COOP_QUEST_OBSERVATION_LAYOUT;
        if (!take(read,context,pointers[i],children[i],32)) return COOP_QUEST_OBSERVATION_UNAVAILABLE;
        if (word(children[i])!=OBJECTIVE_TABLE || word(children[i]+8)!=value)
            return COOP_QUEST_OBSERVATION_LAYOUT;
    }
    /* Recheck contents before final owner metadata. External reads remain
       non-atomic; no reference is acquired and an ABA cycle can be missed. */
    for (uint32_t i=0;i<amount;++i)
        if (!take(read,context,pointers[i],again,32) || memcmp(again,children[i],32))
            return COOP_QUEST_OBSERVATION_CHANGED;
    for (uint32_t i=0;i<amount;++i) {
        if (!take(read,context,begin+i*4,again,4) || word(again)!=pointers[i])
            return COOP_QUEST_OBSERVATION_CHANGED;
    }
    if (!take(read,context,value+0x38,again,12) || memcmp(again,vector,12) ||
        !take(read,context,value,again,24) || memcmp(again,parent,24))
        return COOP_QUEST_OBSERVATION_CHANGED;
    if (!stable_path(read,context,path,used,sentinel,head,root))
        return COOP_QUEST_OBSERVATION_CHANGED;
    out->key=key;out->kind=parent[16];out->state=word(parent+20);out->child_count=amount;
    for (uint32_t i=0;i<amount;++i) {
        CoopObjectiveObservation *child=&out->children[i];
        child->slot=i;child->text_id=word(children[i]+16);child->state=word(children[i]+12);
        child->name_words[0]=word(children[i]+24);child->name_words[1]=word(children[i]+28);
    }
    return COOP_QUEST_OBSERVATION_OBSERVED;
}
