/* ASCII native-conversion subset and reverse snapshot lookup. Known pairs
   come from previous actual observations, not a fresh engine call here. */
#include "../src/game/quest_name.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    struct {const char *name;uint32_t low,high;} observed[]={
        {"0251010001",2772642289u,322605919u},
        {"0251010037",2772643566u,322606687u},
        {"0251010002",2772642290u,322605919u},
        {"0251010003",2772642291u,322605919u},
        {"0251010032",2772643563u,322606687u}
    };
    uint32_t words[2];
    for(unsigned int i=0;i<sizeof(observed)/sizeof(observed[0]);++i) {
        assert(CoopQuestNameFromAscii(observed[i].name,strlen(observed[i].name),words)==COOP_QUEST_NAME_FNV1);
        assert(words[0]==observed[i].low && words[1]==observed[i].high);
    }
    assert(CoopQuestNameFromAscii(NULL,0,words)==COOP_QUEST_NAME_EMPTY && !words[0] && !words[1]);
    assert(CoopQuestNameFromAscii("",0,words)==COOP_QUEST_NAME_EMPTY);
    assert(CoopQuestNameFromAscii("1",1,words)==COOP_QUEST_NAME_NUMBER && words[0]==1 && !words[1]);
    assert(CoopQuestNameFromAscii("4294967296",10,words)==COOP_QUEST_NAME_NUMBER && !words[0] && words[1]==1);
    assert(CoopQuestNameFromAscii("18446744073709551615",20,words)==COOP_QUEST_NAME_NUMBER &&
        words[0]==UINT32_MAX && words[1]==UINT32_MAX);
    assert(CoopQuestNameFromAscii("18446744073709551616",20,words)==COOP_QUEST_NAME_FNV1);
    const char *hashed[]={"0","01","+1","-1"," 1","1x"};
    for(unsigned int i=0;i<sizeof(hashed)/sizeof(hashed[0]);++i)
        assert(CoopQuestNameFromAscii(hashed[i],strlen(hashed[i]),words)==COOP_QUEST_NAME_FNV1);
    char bytes[COOP_QUEST_NAME_BYTES+1];memset(bytes,'a',sizeof(bytes));
    assert(CoopQuestNameFromAscii(bytes,COOP_QUEST_NAME_BYTES,words)==COOP_QUEST_NAME_FNV1);
    assert(CoopQuestNameFromAscii(bytes,sizeof(bytes),words)==COOP_QUEST_NAME_INVALID && !words[0] && !words[1]);
    bytes[3]=0;assert(!CoopQuestNameFromAscii(bytes,10,words) && !words[0] && !words[1]);
    bytes[3]=(char)0x80;assert(!CoopQuestNameFromAscii(bytes,10,words));
    assert(!CoopQuestNameFromAscii(NULL,1,words) && !CoopQuestNameFromAscii("a",1,NULL));
    CoopQuestObservation snapshot={0};snapshot.key=2;snapshot.child_count=6;
    for(uint32_t i=0;i<snapshot.child_count;++i) snapshot.children[i].slot=i;
    snapshot.children[3]=(CoopObjectiveObservation){3,251010003u,1,{2772642291u,322605919u}};
    snapshot.children[5]=(CoopObjectiveObservation){5,251010003u,0,{2772642291u,322605919u}};
    CoopObjectiveObservation selected,zero={0};CoopQuestObservation saved=snapshot;
    assert(CoopQuestFindObjectiveByAsciiName(&snapshot,"0251010003",10,&selected));
    assert(selected.slot==5 && !selected.state && !memcmp(&saved,&snapshot,sizeof(saved)));
    /* Text conversion and opaque name conversion are different contracts. */
    assert(!CoopQuestFindObjectiveByAsciiName(&snapshot,"251010003",9,&selected) &&
        !memcmp(&selected,&zero,sizeof(zero)));
    snapshot.child_count=5;
    assert(CoopQuestFindObjectiveByAsciiName(&snapshot,"0251010003",10,&selected) && selected.slot==3 && selected.state==1);
    snapshot.child_count=6;snapshot.children[5].state=UINT32_MAX;
    assert(CoopQuestFindObjectiveByAsciiName(&snapshot,"0251010003",10,&selected) && selected.state==UINT32_MAX);
    snapshot.children[0].slot=1;
    assert(!CoopQuestFindObjectiveByAsciiName(&snapshot,"0251010003",10,&selected) && !memcmp(&selected,&zero,sizeof(zero)));
    snapshot=saved;snapshot.child_count=COOP_QUEST_OBSERVATION_CHILDREN+1;
    assert(!CoopQuestFindObjectiveByAsciiName(&snapshot,"0251010003",10,&selected));
    assert(!CoopQuestFindObjectiveByAsciiName(&saved,"absent",6,&selected) && !memcmp(&selected,&zero,sizeof(zero)));
    assert(!CoopQuestFindObjectiveByAsciiName(&saved,"",0,&selected));
    assert(!CoopQuestFindObjectiveByAsciiName(NULL,"a",1,&selected));
    assert(!CoopQuestFindObjectiveByAsciiName(&saved,"a",1,NULL));
    puts("PASS quest name: known observed FNV1 pairs, ASCII/decimal boundaries and reverse duplicate lookup; synthetic only");
    return 0;
}
