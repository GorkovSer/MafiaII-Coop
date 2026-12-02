/* Read-only external acceptance of the C quest reader. No window/input calls. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <wchar.h>
#include <string.h>
#include "../game/quest_observation.h"
#include "../game/quest_name.h"
static int pinned_image(HANDLE process) {
    static const char wanted[]="16c79a3be483e582719e43d7b451e887e89414be81ca7ecfc0536dd8185e6c2f";
    wchar_t path[32768];DWORD length=32768;
    if (!QueryFullProcessImageNameW(process,0,path,&length)) return 0;
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if (file==INVALID_HANDLE_VALUE) return 0;
    HCRYPTPROV provider=0;HCRYPTHASH hash=0;unsigned char data[8192],digest[32];DWORD count=0,size=32;
    int ok=CryptAcquireContextW(&provider,NULL,NULL,PROV_RSA_AES,CRYPT_VERIFYCONTEXT) &&
        CryptCreateHash(provider,CALG_SHA_256,0,0,&hash);
    while (ok) {
        if (!ReadFile(file,data,sizeof(data),&count,NULL)) {ok=0;break;}
        if (!count) break;
        ok=CryptHashData(hash,data,count,0);
    }
    if (ok) ok=CryptGetHashParam(hash,HP_HASHVAL,digest,&size,0) && size==32;
    char hex[65];
    if (ok) {
        for (unsigned int i=0;i<32;++i) snprintf(hex+i*2,3,"%02x",digest[i]);
        ok=!strcmp(hex,wanted);
    }
    if (hash) CryptDestroyHash(hash);
    if (provider) CryptReleaseContext(provider,0);
    CloseHandle(file);return ok;
}
static int number(const wchar_t *text,uint64_t *out) {
    if (!text || !*text) return 0;
    uint64_t value=0;
    for (;*text;++text) {
        if (*text<L'0' || *text>L'9' || value>(UINT64_MAX-(unsigned)(*text-L'0'))/10) return 0;
        value=value*10+(unsigned)(*text-L'0');
    }
    *out=value;return 1;
}
static int read_memory(void *context,uint32_t at,void *out,size_t size) {
    SIZE_T copied=0;
    return ReadProcessMemory((HANDLE)context,(const void *)(uintptr_t)at,out,size,&copied) && copied==size;
}
int wmain(int argc,wchar_t **argv) {
    uint64_t pid,creation,key;
    if ((argc!=4 && argc!=5) || !number(argv[1],&pid) || !pid || pid>UINT32_MAX ||
        !number(argv[2],&creation) || !creation || !number(argv[3],&key) || key>UINT32_MAX) {
        fputs("usage: coop_questcheck PID CREATION_FILETIME CANDIDATE_KEY [ASCII_OBJECTIVE_NAME]\n",stderr);return 2;
    }
    char name[COOP_QUEST_NAME_BYTES];size_t name_length=0;
    if(argc==5) {
        name_length=wcslen(argv[4]);
        if(!name_length || name_length>sizeof(name)) return 2;
        for(size_t i=0;i<name_length;++i) {
            if(argv[4][i]>127) return 2;
            name[i]=(char)argv[4][i];
        }
    }
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_VM_READ|SYNCHRONIZE,FALSE,(DWORD)pid);
    FILETIME created,exited,kernel,user;
    if (!process) return 3;
    int valid=GetProcessTimes(process,&created,&exited,&kernel,&user) &&
        (((uint64_t)created.dwHighDateTime<<32)|created.dwLowDateTime)==creation &&
        WaitForSingleObject(process,0)==WAIT_TIMEOUT && pinned_image(process);
    if (!valid) {CloseHandle(process);fputs("process/image refused\n",stderr);return 3;}
    CoopQuestObservation result;
    CoopQuestObservationStatus status=CoopObserveQuest(read_memory,process,(uint32_t)key,&result);
    if (WaitForSingleObject(process,0)!=WAIT_TIMEOUT) {memset(&result,0,sizeof(result));status=COOP_QUEST_OBSERVATION_UNAVAILABLE;}
    CloseHandle(process);
    printf("{\"schema\":1,\"status\":%u,\"identity_verified\":false,\"memory_writes\":0,\"game_api_calls\":0,\"parent_state\":%lu,\"children\":[",
        (unsigned)status,(unsigned long)result.state);
    for (uint32_t i=0;i<result.child_count;++i) {
        const CoopObjectiveObservation *child=&result.children[i];
        printf("%s{\"slot\":%lu,\"text_id\":%lu,\"state\":%lu,\"name_words\":[%lu,%lu]}",
            i?",":"",(unsigned long)child->slot,(unsigned long)child->text_id,(unsigned long)child->state,
            (unsigned long)child->name_words[0],(unsigned long)child->name_words[1]);
    }
    printf("]");
    if(argc==5) {
        CoopObjectiveObservation selected;
        int found=status==COOP_QUEST_OBSERVATION_OBSERVED &&
            CoopQuestFindObjectiveByAsciiName(&result,name,name_length,&selected);
        printf(",\"name_query_matched\":%s,\"name_query_slot\":",found ? "true" : "false");
        if(found) printf("%lu",(unsigned long)selected.slot);else printf("null");
    }
    puts("}");return status==COOP_QUEST_OBSERVATION_OBSERVED?0:4;
}
