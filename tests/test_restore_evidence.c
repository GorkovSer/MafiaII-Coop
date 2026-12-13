#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "../src/game/restore_evidence.h"

typedef unsigned char (__attribute__((thiscall)) *Load)(void *,uint32_t);
static volatile LONG *slot;
static LONG original_calls;
static void *last_self;
static uint32_t last_id;
static DWORD original_incoming_error;
static int owned,profile_ok=1,signature_ok=1,stop_during_profile,stop_after_claim,stop_in_original;
static const wchar_t *configuration_path;
static ULONGLONG fake_now;
ULONGLONG CoopRestoreTestNow(void) {SetLastError(0xbadf00d);return fake_now;}
volatile LONG *CoopRestoreTestSlot(void) {return slot;}
int CoopRestoreTestSignature(void) {return signature_ok;}
int CoopRestoreTestBackend(void *self) {return self==&owned;}
int CoopProfileWasRedirected(void) {
    if(stop_during_profile) {
        stop_during_profile=0;assert(CoopRestoreEvidenceStop());
        assert(CoopRestoreEvidenceStart(configuration_path));
    }
    return profile_ok;
}
void CoopRestoreTestClaimed(void) {
    if(stop_after_claim) {
        stop_after_claim=0;assert(CoopRestoreEvidenceStop());
        assert(CoopRestoreEvidenceStart(configuration_path));
    }
}
unsigned char __attribute__((thiscall)) CoopRestoreTestOriginal(void *self,uint32_t id) {
    original_incoming_error=GetLastError();fake_now+=2;
    if(stop_in_original) {
        stop_in_original=0;assert(CoopRestoreEvidenceStop());
        assert(CoopRestoreEvidenceStart(configuration_path)); /* Original still in flight. */
    }
    last_self=self;last_id=id;InterlockedIncrement(&original_calls);SetLastError(0x12000000u+id);
    return id==11 ? 0xff : id==22 ? 1 : 0;
}
static uint32_t last_mode;
uint32_t __attribute__((thiscall)) CoopRestoreTestQueue(void *self,uint32_t id,uint32_t mode) {
    last_mode=mode;
    CoopRestoreTestOriginal(self,id);
    return id ? 0xfedcba98u : 0;
}
static int __attribute__((thiscall)) foreign(void *self,uint32_t id) {(void)self;(void)id;return 77;}
static void set_slot(LONG value) {
    DWORD old,ignored;assert(VirtualProtect((void *)slot,4,PAGE_READWRITE,&old));
    InterlockedExchange(slot,value);assert(VirtualProtect((void *)slot,4,old,&ignored));
}
static int call(void *self,uint32_t id) {
    Load target=(Load)(uintptr_t)(uint32_t)*slot;
    SetLastError(0x77000000u+id);
    int result=target(self,id);assert(GetLastError()==0x12000000u+id);
    assert(last_self==self && last_id==id);
    assert(original_incoming_error==0x77000000u+id);return result;
}
static DWORD WINAPI another_thread(void *unused) {(void)unused;return call(&owned,11)==0xff ? 0 : 1;}
static void read_log(const wchar_t *path,char *text,DWORD capacity) {
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,0,NULL);
    assert(file!=INVALID_HANDLE_VALUE);DWORD read=0;
    assert(ReadFile(file,text,capacity-1,&read,NULL));text[read]=0;CloseHandle(file);
}
static unsigned int matches(const char *text,const char *needle) {
    unsigned int count=0;while((text=strstr(text,needle))!=NULL){++count;text+=strlen(needle);}return count;
}
int main(void) {
    wchar_t temp[MAX_PATH],root[MAX_PATH],log[MAX_PATH],ini[MAX_PATH],profile[MAX_PATH];
    assert(GetTempPathW(MAX_PATH,temp));
    assert(swprintf(root,MAX_PATH,L"%lscoop-restore-%lu-%llu",temp,
        (unsigned long)GetCurrentProcessId(),(unsigned long long)GetTickCount64())>0);
    assert(CreateDirectoryW(root,NULL));
    swprintf(log,MAX_PATH,L"%ls\\probe.log",root);swprintf(ini,MAX_PATH,L"%ls\\restore-observe.ini",root);
    configuration_path=log;
    swprintf(profile,MAX_PATH,L"%ls\\profile-localappdata",root);
    HANDLE file=CreateFileW(log,GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,CREATE_NEW,0,NULL);
    assert(file!=INVALID_HANDLE_VALUE);CloseHandle(file);
    slot=VirtualAlloc(NULL,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);assert(slot);
    *slot=(LONG)(uintptr_t)CoopRestoreTestOriginal;
    DWORD old;assert(VirtualProtect((void *)slot,4096,PAGE_READONLY,&old));

    /* .stop is one wchar longer than .ini; reject before copying either. */
    wchar_t long_path[MAX_PATH];for(unsigned int i=0;i<239;++i) long_path[i]=L'x';
    wcscpy(long_path+239,L"\\probe.log");assert(CoopRestoreEvidenceStart(long_path));
    assert(*slot==(LONG)(uintptr_t)CoopRestoreTestOriginal);
    /* Missing/default config performs no patch, including without a profile. */
    assert(!CoopRestoreEvidenceStart(log));assert(*slot==(LONG)(uintptr_t)CoopRestoreTestOriginal);
    assert(WritePrivateProfileStringW(L"restore_observation",L"enabled",L"1",ini));
    assert(CoopRestoreEvidenceStart(log));assert(*slot==(LONG)(uintptr_t)CoopRestoreTestOriginal);
    assert(CreateDirectoryW(profile,NULL));
    assert(WritePrivateProfileStringW(L"restore_observation",L"capture_limit",L"4",ini));
    signature_ok=0;assert(CoopRestoreEvidenceStart(log));signature_ok=1;
    set_slot((LONG)(uintptr_t)foreign);assert(CoopRestoreEvidenceStart(log));
    assert(*slot==(LONG)(uintptr_t)foreign);set_slot((LONG)(uintptr_t)CoopRestoreTestOriginal);

    assert(!CoopRestoreEvidenceStart(log));
    assert(CoopRestoreEvidenceStart(log)); /* No reconfiguration while installed. */
    CoopRestoreEvidenceEvent(3);
    assert(call(NULL,1)==0);profile_ok=0;assert(call(&owned,2)==0);profile_ok=1;
    assert(call(&owned,3)==0);
    HANDLE thread=CreateThread(NULL,0,another_thread,NULL,0,NULL);assert(thread);
    assert(WaitForSingleObject(thread,5000)==WAIT_OBJECT_0);DWORD code=1;
    assert(GetExitCodeThread(thread,&code) && !code);CloseHandle(thread);
    assert(call(&owned,22)==1);
    for(unsigned int i=0;i<1000;++i) assert(call(&owned,100+i)==0);
    assert(original_calls==1005);
    char text[8192];read_log(log,text,sizeof(text));
    assert(matches(text,"restore_call sequence=")==4);
    assert(strstr(text,"sequence=1 entered_ms=4 returned_ms=6 "));
    assert(strstr(text,"sequence=1 ") && strstr(text,"sequence=4 ") && !strstr(text,"sequence=5 "));
    assert(strstr(text,"result=255 owner_match=0") && strstr(text,"result=1 owner_match=1"));
    assert(!strstr(text,"id=1 ") && !strstr(text,"id=2 "));
    assert(!strstr(text,"world_verified=1") && !strstr(text,"checkpoint_verified=1"));
    CoopRestoreEvidenceEvent(39);assert(*slot==(LONG)(uintptr_t)CoopRestoreTestOriginal);
    assert(call(&owned,4)==0 && original_calls==1006);
    read_log(log,text,sizeof(text));assert(strstr(text,"restored=1 captured=4"));

    for(unsigned int i=0;i<6;++i) {
        const wchar_t *values[]={L"0",L"17",L"-1",L"invalid",L"99999999999999999999999999999999",L""};
        assert(WritePrivateProfileStringW(L"restore_observation",L"capture_limit",values[i],ini));
        assert(CoopRestoreEvidenceStart(log));assert(*slot==(LONG)(uintptr_t)CoopRestoreTestOriginal);
    }
    assert(WritePrivateProfileStringW(L"restore_observation",L"capture_limit",L"1",ini));
    assert(!CoopRestoreEvidenceStart(log));LONG our_target=*slot;
    set_slot((LONG)(uintptr_t)foreign);assert(!CoopRestoreEvidenceStop());
    assert(*slot==(LONG)(uintptr_t)foreign);set_slot(our_target);assert(CoopRestoreEvidenceStop());
    assert(*slot==(LONG)(uintptr_t)CoopRestoreTestOriginal);
    /* Reproduce Stop after the wrapper's early enabled check, before its
       capture claim. It must neither append a late record nor rearm itself. */
    assert(!CoopRestoreEvidenceStart(log));stop_during_profile=1;
    assert(call(&owned,5)==0);assert(*slot==(LONG)(uintptr_t)CoopRestoreTestOriginal);
    read_log(log,text,sizeof(text));
    if(matches(text,"restore_call sequence=")!=4) {
        puts("FAIL late capture claimed after Stop");return 3;
    }
    assert(!CoopRestoreEvidenceStart(log));our_target=*slot;stop_after_claim=1;
    assert(call(&owned,6)==0);assert(*slot==(LONG)(uintptr_t)CoopRestoreTestOriginal);
    read_log(log,text,sizeof(text));assert(matches(text,"restore_call sequence=")==5);
    /* A stale fetched wrapper pointer may still finish after restoration.
       Its cleanup/calls cannot reopen capture or require unloaded code. */
    Load stale=(Load)(uintptr_t)(uint32_t)our_target;
    assert(stale(&owned,7)==0 && GetLastError()==0x12000007u);
    read_log(log,text,sizeof(text));assert(matches(text,"restore_call sequence=")==5);
    wchar_t stop[MAX_PATH];swprintf(stop,MAX_PATH,L"%ls\\restore-observe.stop",root);
    assert(!CoopRestoreEvidenceStart(log));our_target=*slot;
    assert(CreateDirectoryW(stop,NULL));fake_now+=500;CoopRestoreEvidenceEvent(3);
    assert(*slot==our_target);assert(RemoveDirectoryW(stop));
    file=CreateFileW(stop,GENERIC_WRITE,0,NULL,CREATE_NEW,0,NULL);assert(file!=INVALID_HANDLE_VALUE);
    DWORD written;assert(WriteFile(file,"x",1,&written,NULL) && written==1);CloseHandle(file);
    fake_now+=500;CoopRestoreEvidenceEvent(3);assert(*slot==our_target);
    file=CreateFileW(stop,GENERIC_WRITE,0,NULL,TRUNCATE_EXISTING,0,NULL);assert(file!=INVALID_HANDLE_VALUE);CloseHandle(file);
    /* Cadence prevents duplicate polling in the same tick. Render is ignored. */
    CoopRestoreEvidenceEvent(3);assert(*slot==our_target);
    fake_now+=500;CoopRestoreEvidenceEvent(7);assert(*slot==our_target);
    CoopRestoreEvidenceEvent(4);assert(*slot==(LONG)(uintptr_t)CoopRestoreTestOriginal);
    read_log(log,text,sizeof(text));assert(matches(text,"restore_stop requested=1")==1);
    fake_now+=500;CoopRestoreEvidenceEvent(22);
    read_log(log,text,sizeof(text));assert(matches(text,"restore_stop requested=1")==1);
    assert(DeleteFileW(stop));
    assert(!CoopRestoreEvidenceStart(log));
    unsigned before_native_stop=matches(text,"restore_call sequence=");
    stop_in_original=1;assert(call(&owned,8)==0);
    assert(*slot==(LONG)(uintptr_t)CoopRestoreTestOriginal);
    read_log(log,text,sizeof(text));
    assert(matches(text,"restore_call sequence=")==before_native_stop);
    assert(WritePrivateProfileStringW(L"restore_observation",L"point",L"unknown",ini));
    assert(CoopRestoreEvidenceStart(log));
    assert(WritePrivateProfileStringW(L"restore_observation",L"point",L"request",ini));
    assert(CoopRestoreEvidenceStart(log)); /* Wrong target */
    set_slot((LONG)(uintptr_t)CoopRestoreTestQueue);
    assert(WritePrivateProfileStringW(L"restore_observation",L"capture_limit",L"2",ini));
    assert(!CoopRestoreEvidenceStart(log));
    CoopRestoreEvidenceEvent(3);
    typedef uint32_t (__attribute__((thiscall)) *Request)(void *,uint32_t,uint32_t);
    Request request=(Request)(uintptr_t)(uint32_t)*slot;
    assert(request!=CoopRestoreTestQueue);
    LONG before=original_calls;
    assert(request(NULL,1,1)==0xfedcba98u);
    for(uint32_t id=0;id<1000;++id) {
        SetLastError(123);
        uint32_t result=request(&owned,id,UINT32_MAX-id);
        assert(GetLastError()==0x12000000u+id && original_incoming_error==123);
        assert(result==(id ? 0xfedcba98u : 0));
        assert(last_self==&owned && last_id==id && last_mode==UINT32_MAX-id);
    }
    assert(original_calls==before+1001);
    assert(CoopRestoreEvidenceStop());
    assert(*slot==(LONG)(uintptr_t)CoopRestoreTestQueue);
    assert(!CoopRestoreEvidenceStart(log));
    stop_in_original=1;
    assert(((Request)(uintptr_t)(uint32_t)*slot)(&owned,3,7)==0xfedcba98u);
    assert(*slot==(LONG)(uintptr_t)CoopRestoreTestQueue);
    read_log(log,text,sizeof(text));
    assert(matches(text,"restore_request sequence=")==2);
    assert(strstr(text," id=0 mode=4294967295 operation_present=0 owner_match=1"));
    assert(strstr(text," id=1 mode=4294967294 operation_present=1 owner_match=1"));
    assert(!strstr(text,"4275878552"));
    assert(WritePrivateProfileStringW(L"restore_observation",L"enabled",L"0",ini));
    assert(!CoopRestoreEvidenceStart(log));
    MEMORY_BASIC_INFORMATION region;assert(VirtualQuery((void *)slot,&region,sizeof(region))==sizeof(region));
    assert(region.Protect==PAGE_READONLY);assert(VirtualFree((void *)slot,0,MEM_RELEASE));
    assert(DeleteFileW(ini));assert(DeleteFileW(log));assert(RemoveDirectoryW(profile));assert(RemoveDirectoryW(root));
    puts("PASS restore evidence: x86 thiscall/results/last-error, defaults/profile/signature/foreign-owner guards, bounded cross-thread records and restoration");
    return 0;
}
