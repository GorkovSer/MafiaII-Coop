#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "restore_evidence.h"

_Static_assert(sizeof(void *)==4,"Pinned x86 virtual-call ABI required");
int CoopProfileWasRedirected(void);
typedef unsigned char (__attribute__((thiscall)) *LoadFile)(void *,uint32_t);
static wchar_t evidence[MAX_PATH],stop_file[MAX_PATH];
static ULONGLONG next_stop_check;
/* enabled:0 closed,1 armed,2 capture already claimed. Stop closes atomically;
   finishing a claimed capture must never turn closed back into armed. */
static volatile LONG enabled,busy,owner_thread,active_calls;
static int installed,request_point;
typedef uint32_t (__attribute__((thiscall)) *QueueLoad)(void *,uint32_t,uint32_t);
static volatile LONG count;
static uint32_t limit;

#ifdef COOP_RESTORE_EVIDENCE_TEST
extern volatile LONG *CoopRestoreTestSlot(void);
extern unsigned char __attribute__((thiscall)) CoopRestoreTestOriginal(void *,uint32_t);
extern int CoopRestoreTestSignature(void);
extern int CoopRestoreTestBackend(void *);
extern void CoopRestoreTestClaimed(void);
extern ULONGLONG CoopRestoreTestNow(void);
extern uint32_t __attribute__((thiscall)) CoopRestoreTestQueue(void *,uint32_t,uint32_t);
#define QUEUE CoopRestoreTestQueue
#define SLOT CoopRestoreTestSlot()
#define ORIGINAL CoopRestoreTestOriginal
#define SIGNATURE() CoopRestoreTestSignature()
#define BACKEND(self) CoopRestoreTestBackend(self)
#define CLAIMED() CoopRestoreTestClaimed()
#define NOW() CoopRestoreTestNow()
#else
#define QUEUE ((QueueLoad)(uintptr_t)0xb2d020)
#define SLOT ((volatile LONG *)(uintptr_t)(request_point ? 0x1974698 : 0x190c71c))
#define ORIGINAL ((LoadFile)(uintptr_t)0x11c59a0)
static int signature(void) {
    static const unsigned char expected[]={0x81,0xec,0x84,0x01,0x00,0x00};
    static const unsigned char queue[]={0x8b,0x44,0x24,0x08,0x56,0x8b};
    unsigned char bytes[sizeof(expected)];SIZE_T copied=0;
    return ReadProcessMemory(GetCurrentProcess(),(void *)(uintptr_t)(request_point ? 0xb2d020 : 0x11c59a0),
        bytes,sizeof(bytes),&copied) && copied==sizeof(bytes) && !memcmp(bytes,request_point ? queue : expected,sizeof(bytes));
}
static int backend(void *self) {
    uint32_t pointer=0;SIZE_T copied=0;
    if(request_point) return (uintptr_t)self==0x1cc395c &&
        ReadProcessMemory(GetCurrentProcess(),self,&pointer,sizeof(pointer),&copied) &&
        copied==sizeof(pointer) && pointer==0x1974668;
    return ReadProcessMemory(GetCurrentProcess(),(void *)(uintptr_t)0x1ac0c48,
        &pointer,sizeof(pointer),&copied) && copied==sizeof(pointer) && pointer==(uintptr_t)self;
}
#define SIGNATURE() signature()
#define BACKEND(self) backend(self)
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
static void observe(void *self,uint32_t id,ULONGLONG entered,ULONGLONG returned,
                    uint32_t result,uint32_t mode,int request) {
    if(InterlockedCompareExchange(&enabled,0,0)==1 && CoopProfileWasRedirected() &&
       BACKEND(self) && InterlockedCompareExchange(&busy,1,0)==0) {
        if(InterlockedCompareExchange(&enabled,2,1)==1) {
          CLAIMED();
          if((uint32_t)InterlockedCompareExchange(&count,0,0)<limit) {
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
    uint32_t result=QUEUE(self,id,mode);
    DWORD error=GetLastError();
    ULONGLONG returned=NOW();
    observe(self,id,entered,returned,result,mode,1);
    InterlockedDecrement(&active_calls);
    SetLastError(error);
    return result;
}
static LONG target(void) {
    return request_point ? (LONG)(uintptr_t)QUEUE : (LONG)(uintptr_t)ORIGINAL;
}
static LONG wrapper(void) {
    return request_point ? (LONG)(uintptr_t)on_request : (LONG)(uintptr_t)on_load;
}
static int replace(LONG expected,LONG desired) {
    DWORD old,ignored;
    if(!VirtualProtect((void *)SLOT,sizeof(LONG),PAGE_READWRITE,&old)) return 0;
    LONG found=InterlockedCompareExchange(SLOT,desired,expected);
    int restored=VirtualProtect((void *)SLOT,sizeof(LONG),old,&ignored)!=0;
    if(found!=expected) return 0;
    if(!restored) {
        /* Keep the original callable target if page-protection restoration
           fails. Startup refuses; no attempt to overwrite a foreign owner. */
        InterlockedCompareExchange(SLOT,expected,desired);
        return 0;
    }
    return 1;
}
int CoopRestoreEvidenceStop(void) {
    InterlockedExchange(&enabled,0);
    if(!installed) return 1;
    if(!replace(wrapper(),target())) {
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
    request_point=!wcscmp(value,L"request");
    if(!request_point && wcscmp(value,L"outer")) return 1;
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
    if(!parsed || !SIGNATURE()) return 1;
    SIZE_T copied=0;LONG current=0;
    if(!ReadProcessMemory(GetCurrentProcess(),(const void *)SLOT,&current,sizeof(current),&copied) ||
       copied!=sizeof(current) || current!=target()) return 1;
    wcscpy(evidence,path);limit=parsed;
    if(!replace(target(),wrapper())) {evidence[0]=0;return 1;}
    installed=1;InterlockedExchange(&enabled,1);
    char line[128];int n=snprintf(line,sizeof(line),
        request_point ? "restore_hook enabled=1 limit=%lu point=request\r\n" : "restore_hook enabled=1 limit=%lu\r\n",(unsigned long)limit);
    append(line,n);return 0;
}
void CoopRestoreEvidenceEvent(unsigned int id) {
    if(!InterlockedCompareExchange(&enabled,0,0)) return;
    InterlockedCompareExchange(&owner_thread,(LONG)GetCurrentThreadId(),0);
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
