#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "quest_diagnostics.h"
#include "quest_observation.h"
#include "quest_name.h"
#include "quest_transition.h"

int CoopProfileWasRedirected(void);
static wchar_t evidence[MAX_PATH];
static wchar_t arm_file[MAX_PATH];
static int enabled;
static int deferred;
static uint32_t key, samples, sample_limit;
static char name[COOP_QUEST_NAME_BYTES];
static size_t name_length;
static CoopQuestTransition transition;
static volatile LONG owner_thread,foreign_lifecycle;
int CoopQuestDiagnosticsTakeGap(void) {return InterlockedExchange(&foreign_lifecycle,0)!=0;}
static ULONGLONG next_sample;
#ifdef COOP_QUEST_DIAGNOSTICS_TEST
extern ULONGLONG CoopQuestDiagnosticsTestNow(void);
extern DWORD CoopQuestDiagnosticsTestThread(void);
extern int CoopQuestDiagnosticsTestRead(void *,uint32_t,void *,size_t);
#define NOW() CoopQuestDiagnosticsTestNow()
#define THREAD() CoopQuestDiagnosticsTestThread()
#define READER CoopQuestDiagnosticsTestRead
#else
#define NOW() GetTickCount64()
#define THREAD() GetCurrentThreadId()
static int read_memory(void *context,uint32_t at,void *out,size_t size) {
    (void)context;
    SIZE_T copied=0;
    /* Unlike VirtualQuery + memcpy, an intervening page unmap refuses the
       read rather than dereferencing an unprotected candidate pointer. */
    return ReadProcessMemory(GetCurrentProcess(),(const void *)(uintptr_t)at,
        out,size,&copied) && copied==size;
}
#define READER read_memory
#endif
static void record(const char *line,int size) {
    if (size<=0 || size>=512) return;
    HANDLE file=CreateFileW(evidence,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,
        NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (file==INVALID_HANDLE_VALUE) return;
    DWORD written;
    WriteFile(file,line,(DWORD)size,&written,NULL);
    CloseHandle(file);
}
int CoopQuestDiagnosticsStart(const wchar_t *log_path) {
    enabled=0;key=samples=0;owner_thread=0;foreign_lifecycle=0;next_sample=0;evidence[0]=0;name_length=0;
    deferred=0;arm_file[0]=0;
    sample_limit=240;
    CoopQuestTransitionInit(&transition,1000);
    if (!log_path || wcslen(log_path)>=MAX_PATH) return 1;
    wchar_t ini[MAX_PATH],value[32];
    wcscpy(ini,log_path);
    wchar_t *tail=wcsrchr(ini,L'\\');
    /* No directory/configuration is the ordinary disabled fixture path. */
    if (!tail) return 0;
    *tail=0;
    if (wcslen(ini)+wcslen(L"\\quest-observe.ini")>=MAX_PATH) return 1;
    wcscat(ini,L"\\quest-observe.ini");
    GetPrivateProfileStringW(L"quest_observation",L"enabled",L"0",value,32,ini);
    if (!wcscmp(value,L"0")) return 0;
    if (wcscmp(value,L"1")) return 1;
    GetPrivateProfileStringW(L"quest_observation",L"deferred",L"0",value,32,ini);
    if(wcscmp(value,L"0") && wcscmp(value,L"1")) return 1;
    deferred=!wcscmp(value,L"1");
    if(deferred) {
        wcscpy(arm_file,ini);
        wchar_t *suffix=wcsrchr(arm_file,L'.');
        if(!suffix) return 1;
        wcscpy(suffix,L".arm"); /* Same bounded filename length as .ini. */
    }
    DWORD length=GetPrivateProfileStringW(L"quest_observation",L"candidate_key",L"",value,32,ini);
    if (!length || length>=31) return 1;
    uint64_t number=0;
    for (DWORD i=0;i<length;++i) {
        if (value[i]<L'0' || value[i]>L'9') return 1;
        number=number*10+(unsigned int)(value[i]-L'0');
        if (number>UINT32_MAX) return 1;
    }
    uint32_t parsed_key=(uint32_t)number;
    length=GetPrivateProfileStringW(L"quest_observation",L"sample_limit",L"240",value,32,ini);
    if(!length || length>=31) return 1;
    number=0;
    for(DWORD i=0;i<length;++i) {
        if(value[i]<L'0' || value[i]>L'9') return 1;
        number=number*10+(unsigned int)(value[i]-L'0');
        if(number>1200) return 1;
    }
    if(!number) return 1;
    sample_limit=(uint32_t)number;
    wchar_t query[COOP_QUEST_NAME_BYTES+2];
    DWORD query_length=GetPrivateProfileStringW(L"quest_observation",L"candidate_name",L"",query,
        sizeof(query)/sizeof(query[0]),ini);
    if(query_length>sizeof(name)) return 1;
    for(DWORD i=0;i<query_length;++i) {
        if(query[i]>127) return 1;
        name[i]=(char)query[i];
    }
    name_length=query_length;
    key=parsed_key;wcscpy(evidence,log_path);enabled=1;
    if(sample_limit!=240) {
        char line[128];int size=snprintf(line,sizeof(line),
            "quest_budget samples=%lu interval_ms=500\r\n",(unsigned long)sample_limit);
        record(line,size);
    }
    return 0;
}
int CoopQuestDiagnosticsJoeConfigured(void) {return enabled && key==2;}
void CoopQuestDiagnosticsEvent(unsigned int event_id) {
    CoopQuestDiagnosticsFrame(event_id,NULL);
}
void CoopQuestDiagnosticsFrame(unsigned int event_id,CoopQuestJoeFrame *out) {
    if(out) memset(out,0,sizeof(*out));
    /* Once configured, enabled stays immutable until the serialized owner's
       shutdown/budget event. Other threads do not touch diagnostic state. */
    if (!evidence[0]) return;
    DWORD thread=THREAD();
    LONG owner=InterlockedCompareExchange(&owner_thread,(LONG)thread,0);
    if (owner && (DWORD)owner!=thread) {
        /* A foreign pause/load may begin AND finish between two owner
           ticks. Record only loss of continuity, never read foreign state. */
        if(event_id!=3 && event_id!=5 && event_id!=7) InterlockedExchange(&foreign_lifecycle,1);
        return;
    }
    if (!enabled) return;
    if(out && key==2) {out->owner=1;out->gap=CoopQuestDiagnosticsTakeGap();}
    /* Ordinary tick-always5/render7 callbacks interleave with tick3. They do
       not establish a pause/load; all other non-tick callbacks conservatively
       retire the comparison, even before the sample cadence permits a row. */
    if(event_id!=3 && event_id!=5 && event_id!=7) CoopQuestTransitionInit(&transition,1000);
    if (event_id==39) {enabled=0;return;}
    if (event_id!=3 && event_id!=4 && event_id!=22) return;
    /* Installation precedes the first SHGetFolderPath call. Wait for actual
       redirection, rather than rejecting a correctly isolated startup. */
    if (!CoopProfileWasRedirected()) return;
    ULONGLONG now=NOW();
    if (now<next_sample) return;
    next_sample=now+500;
    if(deferred) {
        /* Operator-created empty marker arms this launch ONCE. Poll only on
           the owner/cadence, never read candidate memory while waiting. The
           ordinary default does not open this file. Budget exhaustion cannot
           rearm even if a marker is subsequently replaced. */
        HANDLE file=CreateFileW(arm_file,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
            NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
        if(file==INVALID_HANDLE_VALUE) return;
        char byte;DWORD copied=0;
        int empty=ReadFile(file,&byte,1,&copied,NULL) && copied==0;
        CloseHandle(file);
        if(!empty) return;
        deferred=0;CoopQuestTransitionInit(&transition,1000);
    }
    CoopQuestObservation observation;
    CoopQuestObservationStatus status=CoopObserveQuest(READER,NULL,key,&observation);
    ++samples;
    if(out && key==2 && event_id==3) {
        out->sampled=1;out->index=samples;out->ms=now;out->last=samples==sample_limit;
        out->state=status==COOP_QUEST_OBSERVATION_OBSERVED &&
            CoopQuestJoeControlHistory(&observation) ? (int)observation.children[5].state : -1;
    }
    char line[512];
    int size=snprintf(line,sizeof(line),
        "quest_observation sample=%lu ms=%llu event=%u thread=%lu status=%u key=%lu kind=%lu state=%lu children=%lu identity_verified=0\r\n",
        (unsigned long)samples,(unsigned long long)now,event_id,(unsigned long)thread,
        (unsigned int)status,(unsigned long)key,(unsigned long)observation.kind,
        (unsigned long)observation.state,(unsigned long)observation.child_count);
    record(line,size);
    if(name_length) {
        CoopObjectiveObservation selected={0};
        int matched=status==COOP_QUEST_OBSERVATION_OBSERVED &&
            CoopQuestFindObjectiveByAsciiName(&observation,name,name_length,&selected);
        size=snprintf(line,sizeof(line),
            "quest_named sample=%lu matched=%d slot=%lu text_id=%lu state=%lu name0=%lu name1=%lu\r\n",
            (unsigned long)samples,matched,(unsigned long)selected.slot,(unsigned long)selected.text_id,
            (unsigned long)selected.state,(unsigned long)selected.name_words[0],(unsigned long)selected.name_words[1]);
        record(line,size);
        CoopQuestTransitionEvidence change;
        CoopQuestTransitionResult result=CoopQuestTransitionObserve(&transition,status,&observation,
            name,name_length,now,1,event_id==3,&change);
        size=snprintf(line,sizeof(line),
            "quest_transition sample=%lu kind=%u before_ms=%llu after_ms=%llu slot=%lu from_state=%lu to_state=%lu\r\n",
            (unsigned long)samples,(unsigned int)result,(unsigned long long)change.before_ms,
            (unsigned long long)change.after_ms,(unsigned long)change.after.slot,
            (unsigned long)change.before.state,(unsigned long)change.after.state);
        record(line,size);
    }
    for (uint32_t i=0;i<observation.child_count;++i) {
        const CoopObjectiveObservation *child=&observation.children[i];
        size=snprintf(line,sizeof(line),
            "quest_child sample=%lu slot=%lu text_id=%lu state=%lu name0=%lu name1=%lu\r\n",
            (unsigned long)samples,(unsigned long)child->slot,(unsigned long)child->text_id,
            (unsigned long)child->state,(unsigned long)child->name_words[0],(unsigned long)child->name_words[1]);
        record(line,size);
    }
    size=snprintf(line,sizeof(line),"quest_sample_end sample=%lu budget_end=%d\r\n",
        (unsigned long)samples,samples==sample_limit);
    record(line,size);
    if (samples==sample_limit) enabled=0;
}
