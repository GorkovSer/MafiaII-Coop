#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "save_load_evidence.h"

_Static_assert(sizeof(void *)==4,"Pinned x86 virtual-call ABI required");
int CoopProfileWasRedirected(void);
typedef int (__attribute__((thiscall)) *LoadFile)(void *,uint32_t);
static wchar_t evidence[MAX_PATH];
static volatile LONG enabled,busy,owner_thread;
static int installed;
static uint32_t count,limit;

#ifdef COOP_SAVE_LOAD_EVIDENCE_TEST
extern volatile LONG *CoopSaveLoadTestSlot(void);
extern int __attribute__((thiscall)) CoopSaveLoadTestOriginal(void *,uint32_t);
extern int CoopSaveLoadTestSignature(void);
extern int CoopSaveLoadTestBackend(void *);
#define SLOT CoopSaveLoadTestSlot()
#define ORIGINAL CoopSaveLoadTestOriginal
#define SIGNATURE() CoopSaveLoadTestSignature()
#define BACKEND(self) CoopSaveLoadTestBackend(self)
#else
#define SLOT ((volatile LONG *)(uintptr_t)0x190c6c8)
#define ORIGINAL ((LoadFile)(uintptr_t)0x11c3340)
static int signature(void) {
    static const unsigned char expected[]={0x81,0xec,0x08,0x03,0x00,0x00};
    unsigned char bytes[sizeof(expected)];SIZE_T copied=0;
    return ReadProcessMemory(GetCurrentProcess(),(void *)(uintptr_t)0x11c3340,
        bytes,sizeof(bytes),&copied) && copied==sizeof(bytes) && !memcmp(bytes,expected,sizeof(bytes));
}
static int backend(void *self) {
    uint32_t pointer=0;SIZE_T copied=0;
    return ReadProcessMemory(GetCurrentProcess(),(void *)(uintptr_t)0x1ac0c50,
        &pointer,sizeof(pointer),&copied) && copied==sizeof(pointer) && pointer==(uintptr_t)self;
}
#define SIGNATURE() signature()
#define BACKEND(self) backend(self)
#endif

static void append(const char *line,int size) {
    if(size<=0 || size>=384) return;
    HANDLE file=CreateFileW(evidence,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,
        NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE) return;
    DWORD written;WriteFile(file,line,(DWORD)size,&written,NULL);CloseHandle(file);
}
static int __attribute__((thiscall,force_align_arg_pointer)) on_load(void *self,uint32_t id) {
    /* Preserve the original call/return and its Win32 last-error value even
       when capture is disabled, foreign, concurrent, full or cannot log. */
    int result=ORIGINAL(self,id);
    DWORD error=GetLastError();
    if(InterlockedCompareExchange(&enabled,0,0) && CoopProfileWasRedirected() &&
       BACKEND(self) && InterlockedCompareExchange(&busy,1,0)==0) {
        if(count<limit) {
            ++count;
            DWORD thread=GetCurrentThreadId();
            DWORD owner=(DWORD)InterlockedCompareExchange(&owner_thread,0,0);
            char line[384];int n=snprintf(line,sizeof(line),
                "save_load_call sequence=%lu ms=%llu thread=%lu id=%lu result=%d owner_match=%u world_verified=0 checkpoint_verified=0\r\n",
                (unsigned long)count,(unsigned long long)GetTickCount64(),
                (unsigned long)thread,(unsigned long)id,result,(unsigned int)(owner && owner==thread));
            append(line,n);
        }
        InterlockedExchange(&busy,0);
    }
    SetLastError(error);
    return result;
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
int CoopSaveLoadEvidenceStop(void) {
    InterlockedExchange(&enabled,0);
    if(!installed) return 1;
    if(!replace((LONG)(uintptr_t)on_load,(LONG)(uintptr_t)ORIGINAL)) {
        const char *failure="save_load_hook restored=0 foreign_or_protection_failure=1\r\n";
        append(failure,(int)strlen(failure));return 0;
    }
    installed=0;
    char line[128];int n=snprintf(line,sizeof(line),
        "save_load_hook restored=1 captured=%lu\r\n",(unsigned long)count);
    append(line,n);return 1;
}
int CoopSaveLoadEvidenceStart(const wchar_t *path) {
    if(installed || InterlockedCompareExchange(&busy,0,0)) return 1;
    enabled=owner_thread=0;count=0;limit=8;evidence[0]=0;
    if(!path || wcslen(path)>=MAX_PATH) return 1;
    wchar_t ini[MAX_PATH],profile[MAX_PATH],value[32];
    wcscpy(ini,path);wchar_t *tail=wcsrchr(ini,L'\\');
    if(!tail) return 0;
    *tail=0;
    if(wcslen(ini)+wcslen(L"\\save-load-observe.ini")>=MAX_PATH ||
       wcslen(ini)+wcslen(L"\\profile-localappdata")>=MAX_PATH) return 1;
    wcscpy(profile,ini);wcscat(profile,L"\\profile-localappdata");
    wcscat(ini,L"\\save-load-observe.ini");
    GetPrivateProfileStringW(L"save_load_observation",L"enabled",L"0",value,32,ini);
    if(!wcscmp(value,L"0")) return 0;
    if(wcscmp(value,L"1")) return 1;
    DWORD attributes=GetFileAttributesW(profile);
    if(attributes==INVALID_FILE_ATTRIBUTES || !(attributes&FILE_ATTRIBUTE_DIRECTORY)) return 1;
    DWORD length=GetPrivateProfileStringW(L"save_load_observation",L"capture_limit",L"8",value,32,ini);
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
       copied!=sizeof(current) || current!=(LONG)(uintptr_t)ORIGINAL) return 1;
    wcscpy(evidence,path);limit=parsed;
    if(!replace((LONG)(uintptr_t)ORIGINAL,(LONG)(uintptr_t)on_load)) {evidence[0]=0;return 1;}
    installed=1;InterlockedExchange(&enabled,1);
    char line[128];int n=snprintf(line,sizeof(line),
        "save_load_hook enabled=1 limit=%lu\r\n",(unsigned long)limit);
    append(line,n);return 0;
}
void CoopSaveLoadEvidenceEvent(unsigned int id) {
    if(!InterlockedCompareExchange(&enabled,0,0)) return;
    InterlockedCompareExchange(&owner_thread,(LONG)GetCurrentThreadId(),0);
    if(id==39) CoopSaveLoadEvidenceStop();
}
