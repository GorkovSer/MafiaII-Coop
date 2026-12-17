#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "restore_evidence.h"
#include "restore_chain.h"
#include "script_progress.h"

_Static_assert(sizeof(void *)==4,"Pinned x86 virtual-call ABI required");
int CoopProfileWasRedirected(void);
typedef unsigned char (__attribute__((thiscall)) *LoadFile)(void *,uint32_t);
static wchar_t evidence[MAX_PATH],stop_file[MAX_PATH];
static ULONGLONG next_stop_check;
/* enabled:0 closed,1 armed,2 capture already claimed. Stop closes atomically;
   finishing a claimed capture must never turn closed back into armed. */
static volatile LONG enabled,busy,owner_thread,active_calls;
static int installed,request_point,chain_mode;
static CoopRestoreChain chain;
static volatile LONG chain_lost;
static unsigned int chain_log_budget;
typedef uint32_t (__attribute__((thiscall)) *QueueLoad)(void *,uint32_t,uint32_t);
static volatile LONG count;
static uint32_t limit;

#ifdef COOP_RESTORE_EVIDENCE_TEST
extern volatile LONG *CoopRestoreTestSlot(void);
extern volatile LONG *CoopRestoreTestSecondSlot(void);
extern int CoopRestoreTestMemory(void *,uint32_t,void *,size_t);
extern unsigned char __attribute__((thiscall)) CoopRestoreTestOriginal(void *,uint32_t);
extern int CoopRestoreTestSignature(void);
extern int CoopRestoreTestBackend(void *);
extern void CoopRestoreTestClaimed(void);
extern ULONGLONG CoopRestoreTestNow(void);
extern uint32_t __attribute__((thiscall)) CoopRestoreTestQueue(void *,uint32_t,uint32_t);
#define QUEUE CoopRestoreTestQueue
#define SLOT(request) (chain_mode && (request) ? CoopRestoreTestSecondSlot() : CoopRestoreTestSlot())
#define READ CoopRestoreTestMemory
#define ORIGINAL CoopRestoreTestOriginal
#define SIGNATURE(request) CoopRestoreTestSignature()
#define BACKEND(self,request) CoopRestoreTestBackend(self)
#define CLAIMED() CoopRestoreTestClaimed()
#define NOW() CoopRestoreTestNow()
#else
#define QUEUE ((QueueLoad)(uintptr_t)0xb2d020)
#define SLOT(request) ((volatile LONG *)(uintptr_t)((request) ? 0x1974698 : 0x190c71c))
#define ORIGINAL ((LoadFile)(uintptr_t)0x11c59a0)
static int chain_read(void *unused,uint32_t address,void *out,size_t size) {
    SIZE_T copied=0;(void)unused;
    return ReadProcessMemory(GetCurrentProcess(),(void *)(uintptr_t)address,out,size,&copied) &&
        copied==size;
}
#define READ chain_read
static int signature(int request) {
    static const unsigned char expected[]={0x81,0xec,0x84,0x01,0x00,0x00};
    static const unsigned char queue[]={0x8b,0x44,0x24,0x08,0x56,0x8b};
    unsigned char bytes[sizeof(expected)];SIZE_T copied=0;
    return ReadProcessMemory(GetCurrentProcess(),(void *)(uintptr_t)(request ? 0xb2d020 : 0x11c59a0),
        bytes,sizeof(bytes),&copied) && copied==sizeof(bytes) && !memcmp(bytes,request ? queue : expected,sizeof(bytes));
}
static int backend(void *self,int request) {
    uint32_t pointer=0;SIZE_T copied=0;
    if(request) return (uintptr_t)self==0x1cc395c &&
        ReadProcessMemory(GetCurrentProcess(),self,&pointer,sizeof(pointer),&copied) &&
        copied==sizeof(pointer) && pointer==0x1974668;
    return ReadProcessMemory(GetCurrentProcess(),(void *)(uintptr_t)0x1ac0c48,
        &pointer,sizeof(pointer),&copied) && copied==sizeof(pointer) && pointer==(uintptr_t)self;
}
#define SIGNATURE(request) signature(request)
#define BACKEND(self,request) backend(self,request)
#define CLAIMED() ((void)0)
#define NOW() GetTickCount64()
#endif

static void append(const char *line,int size) {
    if(size<=0 || size>=384) return;
    HANDLE file=CreateFileW(evidence,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,
        NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE) return;
    DWORD written;WriteFile(file,line,(DWORD)size,&written,NULL);CloseHandle(file);
}
/* No cross-thread reducer access. Foreign/reentrant native work closes the
   whole evidence stream rather than letting a stale partial chain survive. */
static int chain_owner(void) {
    if(!chain_mode || !InterlockedCompareExchange(&enabled,0,0)) return 0;
    if((DWORD)InterlockedCompareExchange(&owner_thread,0,0)!=GetCurrentThreadId()) {
        InterlockedExchange(&chain_lost,1);return 0;
    }
    if(InterlockedCompareExchange(&chain_lost,0,0)) {CoopChainClose(&chain);return 0;}
    return 1;
}
static void chain_record(CoopChainPhase before) {
    if(before==chain.phase || !chain_owner()) return;
    if(!chain_log_budget) {InterlockedExchange(&chain_lost,1);CoopChainClose(&chain);return;}
    --chain_log_budget;
    char line[192];
    int n=snprintf(line,sizeof(line),
        "attempt_trace local=%lu phase=%u mode=%lu world_verified=0 checkpoint_verified=0\r\n",
        (unsigned long)chain.generation,(unsigned int)chain.phase,(unsigned long)chain.mode);
    append(line,n);
}
static int current_operation(void) {
    return CoopChainOperation(READ,NULL,chain.operation,chain.id,chain.mode);
}
void CoopRestoreEvidenceRead(uint32_t id,int result) {
    if(!chain_owner()) return;
    CoopChainPhase before=chain.phase;
    if(current_operation()) CoopChainRead(&chain,id,result);
    else CoopChainClose(&chain);
    chain_record(before);
}
void CoopRestoreEvidencePlayer(uint32_t player,uint64_t now) {
    if(!chain_owner() || (chain.phase!=COOP_CHAIN_RETURNED && chain.phase!=COOP_CHAIN_ACTIVE))
        return;
    CoopChainPhase before=chain.phase;
    if(!player || now<chain.returned) {
        CoopChainSample(&chain,now,0,0,0,NULL);chain_record(before);return;
    }
    if(now<chain.next_sample) return;
    chain.next_sample=now+250;
    CoopScriptProgress progress={0},closing={0};CoopQuestObservation snapshot={0};
    int ok=CoopProfileWasRedirected() &&
        CoopReadScriptProgress(READ,NULL,0x1abfe24,&progress)==COOP_PROGRESS_OBSERVED &&
        CoopObserveQuest(READ,NULL,2,&snapshot)==COOP_QUEST_OBSERVATION_OBSERVED &&
        CoopReadScriptProgress(READ,NULL,0x1abfe24,&closing)==COOP_PROGRESS_OBSERVED &&
        progress.mission_number==closing.mission_number && progress.mission_part==closing.mission_part;
    CoopChainSample(&chain,now,player,progress.mission_number,progress.mission_part,ok ? &snapshot : NULL);
    chain_record(before);
}
static void observe(void *self,uint32_t id,ULONGLONG entered,ULONGLONG returned,
                    uint32_t result,uint32_t mode,int request) {
    if(InterlockedCompareExchange(&enabled,0,0)==1 && CoopProfileWasRedirected() &&
       BACKEND(self,request) && InterlockedCompareExchange(&busy,1,0)==0) {
        if(InterlockedCompareExchange(&enabled,2,1)==1) {
          CLAIMED();
          if((uint32_t)InterlockedCompareExchange(&count,0,0)<limit) {
            if(chain_owner()) {
                CoopChainPhase before=chain.phase;
                if(request) {
                    int verified=CoopChainOperation(READ,NULL,result,id,mode);
                    CoopChainRequest(&chain,id,mode,verified ? result : 0);
                } else CoopChainReturn(&chain,id,result,returned);
                chain_record(before);
            }
            LONG sequence=InterlockedIncrement(&count);
            DWORD thread=GetCurrentThreadId();
            DWORD owner=(DWORD)InterlockedCompareExchange(&owner_thread,0,0);
            char line[384];int n;
            if(request) n=snprintf(line,sizeof(line),
                "restore_request sequence=%lu entered_ms=%llu returned_ms=%llu thread=%lu id=%lu mode=%lu operation_present=%u owner_match=%u world_verified=0 checkpoint_verified=0\r\n",
                (unsigned long)sequence,(unsigned long long)entered,(unsigned long long)returned,
                (unsigned long)thread,(unsigned long)id,(unsigned long)mode,(unsigned int)(result!=0),
                (unsigned int)(owner && owner==thread));
            else n=snprintf(line,sizeof(line),
                "restore_call sequence=%lu entered_ms=%llu returned_ms=%llu thread=%lu id=%lu result=%d owner_match=%u world_verified=0 checkpoint_verified=0\r\n",
                (unsigned long)sequence,(unsigned long long)entered,(unsigned long long)returned,
                (unsigned long)thread,(unsigned long)id,(int)result,(unsigned int)(owner && owner==thread));
            append(line,n);
          }
          InterlockedCompareExchange(&enabled,1,2);
        }
        InterlockedExchange(&busy,0);
    }
}
static unsigned char __attribute__((thiscall,force_align_arg_pointer)) on_load(void *self,uint32_t id) {
    /* Preserve the original call/return and its Win32 last-error value even
       when capture is disabled, foreign, concurrent, full or cannot log. */
    DWORD incoming_error=GetLastError();
    InterlockedIncrement(&active_calls);
    ULONGLONG entered=NOW();
    SetLastError(incoming_error);
    if(chain_owner()) {
        CoopChainPhase before=chain.phase;
        if((uint32_t)InterlockedCompareExchange(&count,0,0)<limit &&
           InterlockedCompareExchange(&active_calls,0,0)==1 && BACKEND(self,0) &&
           CoopProfileWasRedirected() && current_operation()) CoopChainOuter(&chain,id);
        else CoopChainClose(&chain);
        chain_record(before);SetLastError(incoming_error);
    }
    unsigned char result=ORIGINAL(self,id);
    DWORD error=GetLastError();
    ULONGLONG returned=NOW();
    observe(self,id,entered,returned,result,0,0);
    InterlockedDecrement(&active_calls);
    SetLastError(error);
    return result;
}
/* Forward the complete EAX on both ret 8 paths. Never log the pointer. */
static uint32_t __attribute__((thiscall,force_align_arg_pointer)) on_request(
        void *self,uint32_t id,uint32_t mode) {
    DWORD incoming=GetLastError();
    InterlockedIncrement(&active_calls);
    ULONGLONG entered=NOW();
    SetLastError(incoming);
    if(chain_owner()) {
        CoopChainPhase before=chain.phase;
        CoopChainClose(&chain);chain_record(before);
        /* Reserve space for both request and outer return. The final accepted
           pair may still sample its post-load state, never a partial next one. */
        if(InterlockedCompareExchange(&active_calls,0,0)!=1 ||
           (uint32_t)InterlockedCompareExchange(&count,0,0)+2>limit)
            InterlockedExchange(&chain_lost,1);
        SetLastError(incoming);
    }
    uint32_t result=QUEUE(self,id,mode);
    DWORD error=GetLastError();
    ULONGLONG returned=NOW();
    observe(self,id,entered,returned,result,mode,1);
    InterlockedDecrement(&active_calls);
    SetLastError(error);
    return result;
}
static LONG target(int request_point) {
    return request_point ? (LONG)(uintptr_t)QUEUE : (LONG)(uintptr_t)ORIGINAL;
}
static LONG wrapper(int request_point) {
    return request_point ? (LONG)(uintptr_t)on_request : (LONG)(uintptr_t)on_load;
}
static int replace(int request,LONG expected,LONG desired) {
    volatile LONG *slot=SLOT(request);
    DWORD old,ignored;
    if(!VirtualProtect((void *)slot,sizeof(LONG),PAGE_READWRITE,&old)) return 0;
    LONG found=InterlockedCompareExchange(slot,desired,expected);
    int restored=VirtualProtect((void *)slot,sizeof(LONG),old,&ignored)!=0;
    if(found!=expected) return 0;
    if(!restored) {
        /* Keep the original callable target if page-protection restoration
           fails. Startup refuses; no attempt to overwrite a foreign owner. */
        InterlockedCompareExchange(slot,expected,desired);
        return 0;
    }
    return 1;
}
int CoopRestoreEvidenceStop(void) {
    InterlockedExchange(&enabled,0);
    if(!installed) return 1;
    for(int request=1;request>=0;--request) {
        int bit=1<<request;
        if((installed&bit) && replace(request,wrapper(request),target(request))) installed&=~bit;
    }
    if(installed) {
        const char *failure="restore_hook restored=0 foreign_or_protection_failure=1\r\n";
        append(failure,(int)strlen(failure));return 0;
    }
    installed=0;
    char line[128];int n=snprintf(line,sizeof(line),
        "restore_hook restored=1 captured=%lu\r\n",(unsigned long)InterlockedCompareExchange(&count,0,0));
    append(line,n);return 1;
}
int CoopRestoreEvidenceStart(const wchar_t *path) {
    if(installed || InterlockedCompareExchange(&busy,0,0) ||
       InterlockedCompareExchange(&active_calls,0,0)) return 1;
    enabled=owner_thread=0;count=0;limit=8;evidence[0]=stop_file[0]=0;next_stop_check=0;
    if(!path || wcslen(path)>=MAX_PATH) return 1;
    wchar_t ini[MAX_PATH],profile[MAX_PATH],value[32];
    wcscpy(ini,path);wchar_t *tail=wcsrchr(ini,L'\\');
    if(!tail) return 0;
    *tail=0;
    if(wcslen(ini)+wcslen(L"\\restore-observe.stop")>=MAX_PATH ||
       wcslen(ini)+wcslen(L"\\profile-localappdata")>=MAX_PATH) return 1;
    wcscpy(profile,ini);wcscat(profile,L"\\profile-localappdata");
    wcscat(ini,L"\\restore-observe.ini");
    wcscpy(stop_file,ini);wcscpy(wcsrchr(stop_file,L'.'),L".stop");
    GetPrivateProfileStringW(L"restore_observation",L"enabled",L"0",value,32,ini);
    if(!wcscmp(value,L"0")) return 0;
    if(wcscmp(value,L"1")) return 1;
    GetPrivateProfileStringW(L"restore_observation",L"point",L"outer",value,32,ini);
    chain_mode=!wcscmp(value,L"chain");
    memset(&chain,0,sizeof(chain));chain_lost=0;chain_log_budget=128;
    request_point=!wcscmp(value,L"request");
    if(!chain_mode && !request_point && wcscmp(value,L"outer")) return 1;
    DWORD attributes=GetFileAttributesW(profile);
    if(attributes==INVALID_FILE_ATTRIBUTES || !(attributes&FILE_ATTRIBUTE_DIRECTORY)) return 1;
    DWORD length=GetPrivateProfileStringW(L"restore_observation",L"capture_limit",L"8",value,32,ini);
    if(!length || length>=31) return 1;
    uint32_t parsed=0;
    for(DWORD i=0;i<length;++i) {
        if(value[i]<L'0' || value[i]>L'9') return 1;
        parsed=parsed*10+(unsigned int)(value[i]-L'0');
        if(parsed>16) return 1;
    }
    if(!parsed) return 1;
    int mask=chain_mode ? 3 : 1<<request_point;
    for(int request=0;request<=1;++request) if(mask&(1<<request)) {
        SIZE_T copied=0;LONG current=0;
        if(!SIGNATURE(request) ||
           !ReadProcessMemory(GetCurrentProcess(),(const void *)SLOT(request),&current,sizeof(current),&copied) ||
           copied!=sizeof(current) || current!=target(request)) return 1;
    }
    wcscpy(evidence,path);limit=parsed;
    for(int request=0;request<=1;++request) if(mask&(1<<request)) {
        if(!replace(request,target(request),wrapper(request))) {
            CoopRestoreEvidenceStop();return 1;
        }
        installed|=1<<request;
    }
    InterlockedExchange(&enabled,1);
    char line[128];int n=snprintf(line,sizeof(line),
        chain_mode ? "restore_hook enabled=1 limit=%lu point=chain\r\n" :
        request_point ? "restore_hook enabled=1 limit=%lu point=request\r\n" : "restore_hook enabled=1 limit=%lu\r\n",(unsigned long)limit);
    append(line,n);return 0;
}
void CoopRestoreEvidenceEvent(unsigned int id) {
    if(!InterlockedCompareExchange(&enabled,0,0)) return;
    /* Render/tick-always can arrive on a different thread before any menu
       callback. They cannot establish the chain's game owner. */
    if(chain_mode && (id==5 || id==7 || id==23 || id==24)) return;
    InterlockedCompareExchange(&owner_thread,(LONG)GetCurrentThreadId(),0);
    /* Rendering callbacks can run on another thread, but an unobserved
       lifecycle callback would leave old continuity eligible. */
    if(chain_mode && (id==4 || (id>=9 && id<=14) || id==20 || id==21 ||
       (id>=32 && id<=35) || id==39) && chain_owner()) {
        CoopChainPhase before=chain.phase;
        CoopChainEvent(&chain,id);chain_record(before);
    }
    if(id==39) {CoopRestoreEvidenceStop();return;}
    /* Explicit private stop request, only on the registered callback owner and
       ordinary/menu/pause cadence. No default polling, file deletion or rearm. */
    if((id!=3 && id!=4 && id!=22) ||
       (DWORD)InterlockedCompareExchange(&owner_thread,0,0)!=GetCurrentThreadId()) return;
    ULONGLONG now=NOW();if(now<next_stop_check) return;next_stop_check=now+500;
    HANDLE file=CreateFileW(stop_file,GENERIC_READ,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER size;int empty=GetFileSizeEx(file,&size) && size.QuadPart==0;
    CloseHandle(file);
    if(empty) {
        const char *line="restore_stop requested=1\r\n";
        append(line,(int)strlen(line));CoopRestoreEvidenceStop();
    }
}
