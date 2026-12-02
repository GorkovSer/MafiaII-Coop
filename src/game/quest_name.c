#include "quest_name.h"
#include <string.h>
CoopQuestNameKind CoopQuestNameFromAscii(const char *text,size_t length,uint32_t words[2]) {
    if(!words) return COOP_QUEST_NAME_INVALID;
    words[0]=words[1]=0;
    if(length>COOP_QUEST_NAME_BYTES || (!text && length)) return COOP_QUEST_NAME_INVALID;
    if(!length) return COOP_QUEST_NAME_EMPTY;
    for(size_t i=0;i<length;++i)
        if(!(unsigned char)text[i] || (unsigned char)text[i]>127) return COOP_QUEST_NAME_INVALID;
    int numeric=text[0]>='1' && text[0]<='9';
    uint64_t number=0,hash=UINT64_C(0xcbf29ce484222325);
    for(size_t i=0;i<length;++i) {
        unsigned char byte=(unsigned char)text[i];
        hash=(hash*UINT64_C(0x100000001b3))^byte;
        if(numeric) {
            if(byte<'0' || byte>'9' || number>(UINT64_MAX-(unsigned int)(byte-'0'))/10)
                numeric=0;
            else number=number*10+(unsigned int)(byte-'0');
        }
    }
    uint64_t value=numeric ? number : hash;
    words[0]=(uint32_t)value;words[1]=(uint32_t)(value>>32);
    return numeric ? COOP_QUEST_NAME_NUMBER : COOP_QUEST_NAME_FNV1;
}
int CoopQuestFindObjectiveByAsciiName(const CoopQuestObservation *snapshot,
    const char *text,size_t length,CoopObjectiveObservation *out) {
    if(!out) return 0;
    memset(out,0,sizeof(*out));
    uint32_t words[2];
    if(!snapshot || !length || snapshot->child_count>COOP_QUEST_OBSERVATION_CHILDREN ||
        !CoopQuestNameFromAscii(text,length,words)) return 0;
    for(uint32_t i=0;i<snapshot->child_count;++i)
        if(snapshot->children[i].slot!=i) return 0;
    for(uint32_t i=snapshot->child_count;i>0;--i) {
        const CoopObjectiveObservation *child=&snapshot->children[i-1];
        if(child->name_words[0]==words[0] && child->name_words[1]==words[1]) {
            *out=*child;return 1;
        }
    }
    return 0;
}
