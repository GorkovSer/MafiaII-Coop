/* Real configuration/logging and production reader; injected clock/thread and
   synthetic memory. Never evidence of a game-thread or game-goal transition. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <wchar.h>
#include "../src/game/quest_diagnostics.h"
#define main quest_reader_fixture_main
#include "test_quest_observation.c"
#undef main
static Memory memory;
static ULONGLONG clock_ms;
static DWORD thread_id=7;
static int redirected=1;
ULONGLONG CoopQuestDiagnosticsTestNow(void) {return clock_ms;}
DWORD CoopQuestDiagnosticsTestThread(void) {return thread_id;}
int CoopProfileWasRedirected(void) {return redirected;}
int CoopQuestDiagnosticsTestRead(void *context,uint32_t at,void *out,size_t size) {
    (void)context;return read_memory(&memory,at,out,size);
}
static int contains(const wchar_t *path,const char *text) {
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,0,NULL);
    if (file==INVALID_HANDLE_VALUE) return 0;
    DWORD size=GetFileSize(file,NULL),copied=0;
    char *bytes=calloc((size_t)size+1,1);
    int found=bytes && ReadFile(file,bytes,size,&copied,NULL) && copied==size && strstr(bytes,text)!=NULL;
    free(bytes);CloseHandle(file);return found;
}
int main(void) {
    CHECK(quest_reader_fixture_main()==0);
    wchar_t temp[MAX_PATH],directory[MAX_PATH],log[MAX_PATH],ini[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH,temp)>0);
    CHECK(swprintf(directory,MAX_PATH,L"%lscoop-quest-diag-%lu-%llu",temp,
        (unsigned long)GetCurrentProcessId(),(unsigned long long)GetTickCount64())>0);
    CHECK(CreateDirectoryW(directory,NULL));
    CHECK(swprintf(log,MAX_PATH,L"%ls\\probe.log",directory)>0);
    CHECK(swprintf(ini,MAX_PATH,L"%ls\\quest-observe.ini",directory)>0);
    HANDLE file=CreateFileW(log,GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,CREATE_NEW,0,NULL);
    CHECK(file!=INVALID_HANDLE_VALUE);CloseHandle(file);
    setup(&memory);clock_ms=1000;
    for(uint32_t i=0;i<2;++i) {
        set(&memory,0x6000+i*0x100,24,2772642291u);
        set(&memory,0x6000+i*0x100,28,322605919u);
    }
    CHECK(CoopQuestDiagnosticsStart(log)==0);CoopQuestDiagnosticsEvent(3);CHECK(!memory.reads);
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"enabled",L"1",ini));
    const wchar_t *bad[]={L"",L"-1",L"+2",L"2x",L"4294967296",L"1844674407370955161600000000000000000000"};
    for (unsigned int i=0;i<sizeof(bad)/sizeof(bad[0]);++i) {
        CHECK(WritePrivateProfileStringW(L"quest_observation",L"candidate_key",bad[i],ini));
        CHECK(CoopQuestDiagnosticsStart(log)==1);CoopQuestDiagnosticsEvent(3);CHECK(!memory.reads);
    }
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"candidate_key",L"2",ini));
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"candidate_name",L"\x0410",ini));
    CHECK(CoopQuestDiagnosticsStart(log)==1);
    wchar_t long_name[260];
    for(unsigned int i=0;i<259;++i) long_name[i]=L'a';
    long_name[259]=0;
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"candidate_name",long_name,ini));
    CHECK(CoopQuestDiagnosticsStart(log)==1);
    long_name[129]=0;
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"candidate_name",long_name,ini));
    CHECK(CoopQuestDiagnosticsStart(log)==1);
    long_name[128]=0;
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"candidate_name",long_name,ini));
    CHECK(CoopQuestDiagnosticsStart(log)==0 && !memory.reads);
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"candidate_name",L"0251010003",ini));
    redirected=0;CHECK(CoopQuestDiagnosticsStart(log)==0);
    CoopQuestDiagnosticsEvent(22);CHECK(!memory.reads);redirected=1;
    CHECK(CoopQuestDiagnosticsStart(log)==0);
    CoopQuestDiagnosticsEvent(32);CHECK(!memory.reads); /* Pins callback owner, no load-time reads. */
    thread_id=8;CoopQuestDiagnosticsEvent(3);CHECK(!memory.reads);
    thread_id=7;CoopQuestDiagnosticsEvent(3);CHECK(memory.reads);
    CHECK(contains(log,"sample=1 ms=1000 event=3 thread=7 status=5 key=2 kind=12 state=0 children=2 identity_verified=0"));
    CHECK(contains(log,"slot=0 text_id=251010003 state=1"));
    CHECK(contains(log,"slot=1 text_id=251010003 state=0"));
    CHECK(contains(log,"quest_named sample=1 matched=1 slot=1 text_id=251010003 state=0 name0=2772642291 name1=322605919"));
    uint32_t reads=memory.reads;
    clock_ms=1499;CoopQuestDiagnosticsEvent(3);CHECK(memory.reads==reads);
    clock_ms=1500;CoopQuestDiagnosticsEvent(4);CHECK(memory.reads>reads);
    CHECK(contains(log,"sample=2 ms=1500 event=4"));
    /* Every failure clears former children instead of publishing a stale snapshot. */
    memory.deny=MAIN;clock_ms=2000;CoopQuestDiagnosticsEvent(22);
    CHECK(contains(log,"sample=3 ms=2000 event=22 thread=7 status=0 key=2 kind=0 state=0 children=0"));
    CHECK(!contains(log,"quest_child sample=3"));memory.deny=0;
    CHECK(contains(log,"quest_named sample=3 matched=0 slot=0 text_id=0 state=0 name0=0 name1=0"));
    for (unsigned int i=3;i<240;++i) {clock_ms+=500;CoopQuestDiagnosticsEvent(3);}
    CHECK(contains(log,"quest_sample_end sample=240 budget_end=1"));
    reads=memory.reads;clock_ms+=500;CoopQuestDiagnosticsEvent(3);CHECK(memory.reads==reads);
    CHECK(!contains(log,"sample=241"));
    CHECK(CoopQuestDiagnosticsStart(log)==0);CoopQuestDiagnosticsEvent(39);
    reads=memory.reads;clock_ms+=500;CoopQuestDiagnosticsEvent(3);CHECK(memory.reads==reads);
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"candidate_key",L"4294967295",ini));
    CHECK(CoopQuestDiagnosticsStart(log)==0);CoopQuestDiagnosticsEvent(22);
    CHECK(contains(log,"status=3 key=4294967295 kind=0 state=0 children=0"));
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"candidate_key",L"0",ini));
    CHECK(CoopQuestDiagnosticsStart(log)==0);CoopQuestDiagnosticsEvent(22);
    CHECK(contains(log,"status=3 key=0 kind=0 state=0 children=0"));
    /* A fresh private log exercises transition logging through the real owner
       integration, including lifecycle events hidden by sampling cadence. */
    CHECK(swprintf(log,MAX_PATH,L"%ls\\transition.log",directory)>0);
    file=CreateFileW(log,GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,CREATE_NEW,0,NULL);
    CHECK(file!=INVALID_HANDLE_VALUE);CloseHandle(file);
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"candidate_key",L"2",ini));
    clock_ms=1000;set(&memory,0x6100,12,0);
    CHECK(CoopQuestDiagnosticsStart(log)==0);CoopQuestDiagnosticsEvent(3);
    CHECK(contains(log,"quest_transition sample=1 kind=1 before_ms=0 after_ms=0 slot=0 from_state=0 to_state=0"));
    clock_ms=1001;CoopQuestDiagnosticsEvent(5);CoopQuestDiagnosticsEvent(7);
    clock_ms=1500;set(&memory,0x6100,12,1);CoopQuestDiagnosticsEvent(3);
    CHECK(contains(log,"quest_transition sample=2 kind=3 before_ms=1000 after_ms=1500 slot=1 from_state=0 to_state=1"));
    clock_ms=2000;CoopQuestDiagnosticsEvent(3);
    CHECK(contains(log,"quest_transition sample=3 kind=2"));
    clock_ms=2001;CoopQuestDiagnosticsEvent(4); /* Too soon to log, still resets. */
    clock_ms=2500;CoopQuestDiagnosticsEvent(3);
    CHECK(contains(log,"quest_transition sample=4 kind=1"));
    clock_ms=3000;set(&memory,0x6100,12,0);CoopQuestDiagnosticsEvent(3);
    clock_ms=3001;CoopQuestDiagnosticsEvent(32);
    clock_ms=3500;set(&memory,0x6100,12,1);CoopQuestDiagnosticsEvent(3);
    CHECK(contains(log,"quest_transition sample=6 kind=1") && !contains(log,"quest_transition sample=6 kind=3"));
    for(unsigned int i=0;i<6;++i) {
        const wchar_t *invalid_limits[]={L"0",L"-1",L"+2",L"1201",L"2x",L"18446744073709551616000000000000000000"};
        CHECK(WritePrivateProfileStringW(L"quest_observation",L"sample_limit",invalid_limits[i],ini));
        CHECK(CoopQuestDiagnosticsStart(log)==1);
    }
    CHECK(swprintf(log,MAX_PATH,L"%ls\\budget.log",directory)>0);
    file=CreateFileW(log,GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,CREATE_NEW,0,NULL);
    CHECK(file!=INVALID_HANDLE_VALUE);CloseHandle(file);
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"sample_limit",L"2",ini));
    CHECK(CoopQuestDiagnosticsStart(log)==0 && contains(log,"quest_budget samples=2 interval_ms=500"));
    clock_ms=4000;CoopQuestDiagnosticsEvent(3);clock_ms=4500;CoopQuestDiagnosticsEvent(3);
    CHECK(contains(log,"quest_sample_end sample=2 budget_end=1"));
    reads=memory.reads;clock_ms=5000;CoopQuestDiagnosticsEvent(3);
    CHECK(memory.reads==reads && !contains(log,"quest_observation sample=3"));
    CHECK(swprintf(log,MAX_PATH,L"%ls\\deferred.log",directory)>0);
    file=CreateFileW(log,GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,CREATE_NEW,0,NULL);
    CHECK(file!=INVALID_HANDLE_VALUE);CloseHandle(file);
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"deferred",L"2",ini));
    CHECK(CoopQuestDiagnosticsStart(log)==1);
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"deferred",L"1",ini));
    CHECK(CoopQuestDiagnosticsStart(log)==0);reads=memory.reads;
    clock_ms=6000;CoopQuestDiagnosticsEvent(3);clock_ms=6500;CoopQuestDiagnosticsEvent(3);
    CHECK(memory.reads==reads && !contains(log,"quest_observation "));
    wchar_t marker[MAX_PATH];CHECK(swprintf(marker,MAX_PATH,L"%ls\\quest-observe.arm",directory)>0);
    file=CreateFileW(marker,GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,CREATE_NEW,0,NULL);
    CHECK(file!=INVALID_HANDLE_VALUE);DWORD written;CHECK(WriteFile(file,"x",1,&written,NULL));CloseHandle(file);
    clock_ms=7000;CoopQuestDiagnosticsEvent(3);CHECK(memory.reads==reads);
    CHECK(DeleteFileW(marker));
    file=CreateFileW(marker,GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,CREATE_NEW,0,NULL);
    CHECK(file!=INVALID_HANDLE_VALUE);CloseHandle(file);
    clock_ms=7500;CoopQuestDiagnosticsEvent(3);
    CHECK(memory.reads>reads && contains(log,"quest_observation sample=1 ms=7500"));
    CHECK(DeleteFileW(marker)); /* Arming is latched; no continuing file dependency. */
    clock_ms=8000;CoopQuestDiagnosticsEvent(3);
    CHECK(contains(log,"quest_sample_end sample=2 budget_end=1"));reads=memory.reads;
    file=CreateFileW(marker,GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,CREATE_NEW,0,NULL);
    CHECK(file!=INVALID_HANDLE_VALUE);CloseHandle(file);
    clock_ms=8500;CoopQuestDiagnosticsEvent(3);
    CHECK(memory.reads==reads && !contains(log,"quest_observation sample=3"));
    puts("quest diagnostics: opt-in/config/profile/thread/cadence/raw history/refusal/budget/shutdown PASS; synthetic only");
    return 0;
}
