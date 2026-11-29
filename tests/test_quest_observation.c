/* Synthetic reader memory only; never game-goal/checkpoint acceptance. */
#include "../src/game/quest_observation.h"
#include <stdio.h>
#include <string.h>
#define MAIN 0x1cbfed8u
typedef struct {uint32_t at;size_t size;unsigned char data[0x100];} Block;
typedef struct {
    Block blocks[16];uint32_t count,reads,mutate_at,mutate_offset,mutate_value,seen,deny;
} Memory;
static void put(unsigned char *p,uint32_t value) {
    for (unsigned int i=0;i<4;++i) p[i]=(unsigned char)(value>>(i*8));
}
static Block *add(Memory *m,uint32_t at,size_t size) {
    Block *b=&m->blocks[m->count++];b->at=at;b->size=size;memset(b->data,0,sizeof(b->data));return b;
}
static void set(Memory *m,uint32_t at,uint32_t offset,uint32_t value) {
    for (uint32_t i=0;i<m->count;++i) {
        Block *b=&m->blocks[i];
        if (at>=b->at && (uint64_t)at+offset+4<=(uint64_t)b->at+b->size)
            put(b->data+at-b->at+offset,value);
    }
}
static int read_memory(void *context,uint32_t at,void *out,size_t size) {
    Memory *m=context;++m->reads;
    if (at==m->deny) return 0;
    if (at==m->mutate_at && ++m->seen==2) set(m,at,m->mutate_offset,m->mutate_value);
    for (uint32_t i=0;i<m->count;++i) {
        Block *b=&m->blocks[i];
        if (at>=b->at && (uint64_t)at+size<=(uint64_t)b->at+b->size) {
            memcpy(out,b->data+at-b->at,size);return 1;
        }
    }
    return 0;
}
static void setup(Memory *m) {
    memset(m,0,sizeof(*m));
    add(m,MAIN,36);set(m,MAIN,0,0x196c394);set(m,MAIN,4,0x196aecc);
    set(m,MAIN,12,28);set(m,MAIN,16,MAIN);set(m,MAIN,24,0x2000);set(m,MAIN,28,1);
    Block *head=add(m,0x2000,24);head->data[21]=1;set(m,0x2000,4,0x3000);
    add(m,0x3000,24);set(m,0x3000,0,0x2000);set(m,0x3000,4,0x2000);
    set(m,0x3000,8,0x2000);set(m,0x3000,12,2);set(m,0x3000,16,0x4000);
    add(m,0x4000,0x44);set(m,0x4000,0,0x196be94);set(m,0x4000,12,2);
    set(m,0x4000,16,12);set(m,0x4000,20,0);
    set(m,0x4000,0x38,0x5000);set(m,0x4000,0x3c,0x5008);set(m,0x4000,0x40,0x5008);
    add(m,0x5000,8);set(m,0x5000,0,0x6000);set(m,0x5000,4,0x6100);
    for (uint32_t i=0;i<2;++i) {
        uint32_t at=0x6000+i*0x100;add(m,at,32);set(m,at,0,0x196aed8);
        set(m,at,8,0x4000);set(m,at,12,i==0?1:0);set(m,at,16,251010003);
        set(m,at,24,0xffffffff);set(m,at,28,0x80000001);
    }
}
#define CHECK(x) do {if (!(x)) {fprintf(stderr,"quest observation FAIL line%d\n",__LINE__);return 1;}} while(0)
static int zero(const CoopQuestObservation *out) {
    CoopQuestObservation expected={0};return !memcmp(out,&expected,sizeof(expected));
}
int main(void) {
    Memory m;CoopQuestObservation out;
    setup(&m);CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_OBSERVED);
    CHECK(out.key==2 && out.kind==12 && out.state==0 && out.child_count==2);
    CHECK(out.children[0].text_id==out.children[1].text_id && out.children[0].state==1 && out.children[1].state==0);
    CHECK(out.children[1].slot==1 && out.children[1].name_words[0]==UINT32_MAX && out.children[1].name_words[1]==0x80000001);
    setup(&m);set(&m,0x6100,12,UINT32_MAX);
    CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_OBSERVED && out.children[1].state==UINT32_MAX);
    setup(&m);set(&m,0x3000,12,0);set(&m,0x4000,12,0);
    CHECK(CoopObserveQuest(read_memory,&m,0,&out)==COOP_QUEST_OBSERVATION_OBSERVED && out.key==0);
    uint32_t root_offsets[]={0,4,12,16};
    for (unsigned int i=0;i<sizeof(root_offsets)/sizeof(root_offsets[0]);++i) {
        setup(&m);set(&m,MAIN,root_offsets[i],0);memset(&out,0xff,sizeof(out));
        CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_LAYOUT && zero(&out) && m.reads==1);
    }
    setup(&m);set(&m,MAIN,28,129);
    CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_BUDGET && zero(&out));
    setup(&m);set(&m,0x4000,0x40,0x5100);
    CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_BUDGET && zero(&out));
    setup(&m);set(&m,0x4000,0x3c,0x4ffc);
    CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_LAYOUT && zero(&out));
    setup(&m);set(&m,0x4000,0x38,0);set(&m,0x4000,0x3c,0);set(&m,0x4000,0x40,0);
    CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_OBSERVED && out.child_count==0);
    setup(&m);set(&m,0x6100,8,0);
    CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_LAYOUT && zero(&out));
    setup(&m);set(&m,0x5000,4,0x6000);
    CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_LAYOUT && zero(&out));
    uint32_t mutation_at[]={0x6000,0x4000,0x3000,0x2000,MAIN};
    uint32_t mutation_offset[]={12,20,12,4,28};
    for (unsigned int i=0;i<sizeof(mutation_at)/sizeof(mutation_at[0]);++i) {
        setup(&m);m.mutate_at=mutation_at[i];m.mutate_offset=mutation_offset[i];m.mutate_value=999;
        CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_CHANGED && zero(&out));
    }
    setup(&m);CHECK(CoopObserveQuest(read_memory,&m,999,&out)==COOP_QUEST_OBSERVATION_NOT_FOUND && zero(&out));
    setup(&m);m.mutate_at=MAIN;m.mutate_offset=28;m.mutate_value=2;
    CHECK(CoopObserveQuest(read_memory,&m,999,&out)==COOP_QUEST_OBSERVATION_CHANGED && zero(&out));
    setup(&m);set(&m,MAIN,28,0);set(&m,0x2000,4,0x2000);
    CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_NOT_FOUND && zero(&out));
    setup(&m);set(&m,0x2000,4,0x2000);
    CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_LAYOUT && zero(&out));
    setup(&m);set(&m,MAIN,28,2);set(&m,0x3000,0,0x7000);
    add(&m,0x7000,24);set(&m,0x7000,0,0x2000);set(&m,0x7000,4,0x3000);
    set(&m,0x7000,8,0x2000);set(&m,0x7000,12,0xfffffffe);set(&m,0x7000,16,0x4000);
    set(&m,0x4000,12,0xfffffffe);
    CHECK(CoopObserveQuest(read_memory,&m,0xfffffffe,&out)==COOP_QUEST_OBSERVATION_OBSERVED && out.key==0xfffffffe);
    set(&m,0x7000,4,0x2000);
    CHECK(CoopObserveQuest(read_memory,&m,0xfffffffe,&out)==COOP_QUEST_OBSERVATION_LAYOUT && zero(&out));
    setup(&m);set(&m,MAIN,28,2);set(&m,0x3000,0,0x3000);
    CHECK(CoopObserveQuest(read_memory,&m,999,&out)==COOP_QUEST_OBSERVATION_LAYOUT && zero(&out));
    setup(&m);m.deny=0x6100;
    CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_UNAVAILABLE && zero(&out));
    setup(&m);m.mutate_at=0x4038;m.mutate_offset=0;m.mutate_value=0;
    /* Mutate a vector word through its containing block on the reread. */
    CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_CHANGED && zero(&out));
    setup(&m);m.mutate_at=0x5000;m.mutate_offset=4;m.mutate_value=0x6000;
    CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_CHANGED && zero(&out));
    setup(&m);set(&m,0x5000,4,0xfffffffcu);
    CHECK(CoopObserveQuest(read_memory,&m,2,&out)==COOP_QUEST_OBSERVATION_UNAVAILABLE && zero(&out));
    setup(&m);memset(&out,0xff,sizeof(out));
    CHECK(CoopObserveQuest(NULL,&m,2,&out)==COOP_QUEST_OBSERVATION_UNAVAILABLE && zero(&out));
    CHECK(CoopObserveQuest(read_memory,&m,2,NULL)==COOP_QUEST_OBSERVATION_UNAVAILABLE);
    puts("quest observation: duplicates/enums/layout/budgets/empty/rereads/path/bounds PASS; synthetic only");return 0;
}
