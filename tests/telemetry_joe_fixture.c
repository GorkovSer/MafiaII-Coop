/* Run as telemetry_host --joe-local, in a fresh fixture process. The quest
   reader, chapter/part reader, lifecycle, player fixture and real log writer
   all execute. No game, remote host, profiles or mission journal. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <wchar.h>
#include "../src/game/telemetry.h"
#include "../src/game/quest_name.h"
#define main standalone_telemetry_quest_matrix
#include "test_quest_observation.c"
#undef main

extern ULONGLONG CoopTelemetryTestNow(void);
extern void CoopTelemetryTestSetNow(ULONGLONG);
static Memory local_quest;
static int enabled;
static DWORD callback_owner=7;
static uint32_t manager_words[0x520/4],manager;
ULONGLONG CoopQuestDiagnosticsTestNow(void) {return CoopTelemetryTestNow();}
DWORD CoopQuestDiagnosticsTestThread(void) {return callback_owner;}
int CoopQuestDiagnosticsTestRead(void *ctx,uint32_t at,void *out,size_t size) {
    (void)ctx;return read_memory(&local_quest,at,out,size);
}
uint32_t CoopTelemetryTestScriptSlot(void) {
    return enabled ? (uint32_t)(uintptr_t)&manager : 0;
}
int CoopProfileWasRedirected(void) {return enabled;}

static int make_inputs(void) {
    setup(&local_quest);
    for(unsigned i=0;i<local_quest.count;i++)
        if(local_quest.blocks[i].at==0x5000) local_quest.blocks[i].size=24;
    set(&local_quest,0x4000,0x3c,0x5018);set(&local_quest,0x4000,0x40,0x5018);
    static const uint32_t ids[]={251010001,251010037,251010002,251010003,251010032,251010003};
    for(unsigned i=0;i<6;i++) {
        uint32_t at=0x6000+i*0x100;
        if(i>=2) add(&local_quest,at,32);
        set(&local_quest,0x5000,i*4,at);set(&local_quest,at,0,0x196aed8);
        set(&local_quest,at,8,0x4000);set(&local_quest,at,12,i<5);
        set(&local_quest,at,16,ids[i]);
        uint32_t words[2];char name[16];snprintf(name,sizeof(name),"%010u",ids[i]);
        if(!CoopQuestNameFromAscii(name,10,words))return 0;
        set(&local_quest,at,24,words[0]);set(&local_quest,at,28,words[1]);
    }
    manager=(uint32_t)(uintptr_t)manager_words;
    unsigned char *m=(unsigned char *)manager_words;
    const char names[]="missionNumber\0missionPart";
    memcpy(m+0x4b8,names,sizeof(names));put(m+0x4b4,2);
    put(m+4,0);put(m+16,14);
    float ch=2.0f,part=1.0f;memcpy(m+8,&ch,4);memcpy(m+20,&part,4);
    m[12]=2;m[24]=2;
    return 1;
}
static int count_rows(const wchar_t *log,const char *needle) {
    HANDLE h=CreateFileW(log,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,0,NULL);
    if(h==INVALID_HANDLE_VALUE)return -1;
    DWORD n=GetFileSize(h,NULL),got=0;
    char *text=n<=128*1024 ? calloc((size_t)n+1,1) : NULL;
    int ok=text && ReadFile(h,text,n,&got,NULL) && got==n;
    int count=0;
    if(ok) {char *hit=text;while((hit=strstr(hit,needle))!=NULL){count++;hit+=strlen(needle);}}
    free(text);CloseHandle(h);return ok ? count : -1;
}
int CoopTelemetryJoeMatches(uint64_t at,uint32_t load,uint32_t status);
static void tick(ULONGLONG t) {CoopTelemetryTestSetNow(t);CoopTelemetryEvent(3);}
static void start_load(void) {CoopTelemetryEvent(32);CoopTelemetryEvent(9);CoopTelemetryEvent(10);CoopTelemetryEvent(13);CoopTelemetryEvent(33);}
int CoopTelemetryFixtureJoe(void) {
    wchar_t temp[MAX_PATH],dir[MAX_PATH],ini[MAX_PATH],log[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH,temp)>0);
    CHECK(swprintf(dir,MAX_PATH,L"%lscoop-joe-owner-%lu-%llu",temp,(unsigned long)GetCurrentProcessId(),
                   (unsigned long long)GetTickCount64())>0 && CreateDirectoryW(dir,NULL));
    CHECK(swprintf(ini,MAX_PATH,L"%ls\\quest-observe.ini",dir)>0);
    CHECK(swprintf(log,MAX_PATH,L"%ls\\probe.log",dir)>0);
    HANDLE file=CreateFileW(log,GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,CREATE_NEW,0,NULL);
    CHECK(file!=INVALID_HANDLE_VALUE);CloseHandle(file);
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"enabled",L"1",ini));
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"candidate_key",L"2",ini));
    CHECK(WritePrivateProfileStringW(L"quest_observation",L"sample_limit",L"9",ini));
    enabled=1;CHECK(make_inputs());
    CHECK(CoopTelemetryStart(log)==0);start_load();
    tick(1000);CHECK(count_rows(log,"joe_local_observation")==0);
    CHECK(CoopTelemetryJoeMatches(0,0,0));tick(1500);CHECK(CoopTelemetryJoeMatches(1500,1,1));
    CHECK(count_rows(log,"status=active load_starts=1 observer_only=1 shared_attempt_verified=0 guest_applied=0 ms=1500\r\n")==1);
    CHECK(count_rows(log,"ms=1500\r\njoe_frame_link sample=2 ms=1500 load_starts=1 epoch=1 actor=1 status=active local_only=1\r\n")==1);
    set(&local_quest,0x6500,12,1);tick(2000);
    CHECK(count_rows(log,"status=done load_starts=1 observer_only=1 shared_attempt_verified=0 guest_applied=0 ms=2000\r\n")==1);
    CHECK(CoopTelemetryJoeMatches(2000,1,2));
    CHECK(count_rows(log,"ms=2000\r\njoe_frame_link sample=3 ms=2000 load_starts=1 epoch=1 actor=1 status=done local_only=1\r\n")==1);
    CoopTelemetryTestSetNow(2001);CoopTelemetryEvent(34);CoopTelemetryEvent(35);
    CHECK(count_rows(log,"status=withdrawn load_starts=1")==1);
    CHECK(CoopTelemetryJoeMatches(2001,1,0));
    /* Reload identical six-child history. A foreign pause/unpause entirely
       between current-owner samples must close this ambiguous series. */
    start_load();set(&local_quest,0x6500,12,0);tick(2500);tick(3000);
    CHECK(count_rows(log,"status=active load_starts=2")==1);
    callback_owner=8;CoopTelemetryEvent(34);CoopTelemetryEvent(35);callback_owner=7;
    set(&local_quest,0x6500,12,1);tick(3500);
    CHECK(count_rows(log,"status=withdrawn load_starts=2")==1);
    CHECK(count_rows(log,"status=done load_starts=2")==0);
    start_load();set(&local_quest,0x6500,12,0);tick(4000);tick(4500);
    set(&local_quest,0x6500,12,2);tick(5000);
    CHECK(count_rows(log,"status=failed load_starts=3")==1);
    CHECK(count_rows(log,"status=withdrawn load_starts=3")==1); /* budget */
    CHECK(CoopTelemetryJoeMatches(5000,3,0));
    tick(5500);CHECK(count_rows(log,"status=failed load_starts=3")==1);
    CHECK(count_rows(log,"status=withdrawn local_only=1")==0);
    CoopTelemetryEvent(39);
    CHECK(DeleteFileW(log) && DeleteFileW(ini) && RemoveDirectoryW(dir));
    puts("PASS Win32 local Joe telemetry to log: two owner frames, DONE/FAILED, reload, foreign pause, bounded budget (fixture only)");
    return 0;
}
