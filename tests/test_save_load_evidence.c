#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "../src/game/save_load_evidence.h"

typedef int (__attribute__((thiscall)) *Load)(void *,uint32_t);
static volatile LONG *slot;
static LONG original_calls;
static void *last_self;
static uint32_t last_id;
static int owned,profile_ok=1,signature_ok=1;
volatile LONG *CoopSaveLoadTestSlot(void) {return slot;}
int CoopSaveLoadTestSignature(void) {return signature_ok;}
int CoopSaveLoadTestBackend(void *self) {return self==&owned;}
int CoopProfileWasRedirected(void) {return profile_ok;}
int __attribute__((thiscall)) CoopSaveLoadTestOriginal(void *self,uint32_t id) {
    last_self=self;last_id=id;InterlockedIncrement(&original_calls);SetLastError(0x12000000u+id);
    return id==11 ? -3 : id==22 ? -2 : 0;
}
static int __attribute__((thiscall)) foreign(void *self,uint32_t id) {(void)self;(void)id;return 77;}
static void set_slot(LONG value) {
    DWORD old,ignored;assert(VirtualProtect((void *)slot,4,PAGE_READWRITE,&old));
    InterlockedExchange(slot,value);assert(VirtualProtect((void *)slot,4,old,&ignored));
}
static int call(void *self,uint32_t id) {
    Load target=(Load)(uintptr_t)(uint32_t)*slot;
    int result=target(self,id);assert(GetLastError()==0x12000000u+id);
    assert(last_self==self && last_id==id);return result;
}
static DWORD WINAPI another_thread(void *unused) {(void)unused;return call(&owned,11)==-3 ? 0 : 1;}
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
    assert(swprintf(root,MAX_PATH,L"%lscoop-save-load-%lu-%llu",temp,
        (unsigned long)GetCurrentProcessId(),(unsigned long long)GetTickCount64())>0);
    assert(CreateDirectoryW(root,NULL));
    swprintf(log,MAX_PATH,L"%ls\\probe.log",root);swprintf(ini,MAX_PATH,L"%ls\\save-load-observe.ini",root);
    swprintf(profile,MAX_PATH,L"%ls\\profile-localappdata",root);
    HANDLE file=CreateFileW(log,GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,CREATE_NEW,0,NULL);
    assert(file!=INVALID_HANDLE_VALUE);CloseHandle(file);
    slot=VirtualAlloc(NULL,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);assert(slot);
    *slot=(LONG)(uintptr_t)CoopSaveLoadTestOriginal;
    DWORD old;assert(VirtualProtect((void *)slot,4096,PAGE_READONLY,&old));

    /* Missing/default config performs no patch, including without a profile. */
    assert(!CoopSaveLoadEvidenceStart(log));assert(*slot==(LONG)(uintptr_t)CoopSaveLoadTestOriginal);
    assert(WritePrivateProfileStringW(L"save_load_observation",L"enabled",L"1",ini));
    assert(CoopSaveLoadEvidenceStart(log));assert(*slot==(LONG)(uintptr_t)CoopSaveLoadTestOriginal);
    assert(CreateDirectoryW(profile,NULL));
    assert(WritePrivateProfileStringW(L"save_load_observation",L"capture_limit",L"4",ini));
    signature_ok=0;assert(CoopSaveLoadEvidenceStart(log));signature_ok=1;
    set_slot((LONG)(uintptr_t)foreign);assert(CoopSaveLoadEvidenceStart(log));
    assert(*slot==(LONG)(uintptr_t)foreign);set_slot((LONG)(uintptr_t)CoopSaveLoadTestOriginal);

    assert(!CoopSaveLoadEvidenceStart(log));
    assert(CoopSaveLoadEvidenceStart(log)); /* No reconfiguration while installed. */
    CoopSaveLoadEvidenceEvent(3);
    assert(call(NULL,1)==0);profile_ok=0;assert(call(&owned,2)==0);profile_ok=1;
    assert(call(&owned,3)==0);
    HANDLE thread=CreateThread(NULL,0,another_thread,NULL,0,NULL);assert(thread);
    assert(WaitForSingleObject(thread,5000)==WAIT_OBJECT_0);DWORD code=1;
    assert(GetExitCodeThread(thread,&code) && !code);CloseHandle(thread);
    assert(call(&owned,22)==-2);
    for(unsigned int i=0;i<1000;++i) assert(call(&owned,100+i)==0);
    assert(original_calls==1005);
    char text[8192];read_log(log,text,sizeof(text));
    assert(matches(text,"save_load_call sequence=")==4);
    assert(strstr(text,"sequence=1 ") && strstr(text,"sequence=4 ") && !strstr(text,"sequence=5 "));
    assert(strstr(text,"result=-3 owner_match=0") && strstr(text,"result=-2 owner_match=1"));
    assert(!strstr(text,"id=1 ") && !strstr(text,"id=2 "));
    assert(!strstr(text,"world_verified=1") && !strstr(text,"checkpoint_verified=1"));
    CoopSaveLoadEvidenceEvent(39);assert(*slot==(LONG)(uintptr_t)CoopSaveLoadTestOriginal);
    assert(call(&owned,4)==0 && original_calls==1006);
    read_log(log,text,sizeof(text));assert(strstr(text,"restored=1 captured=4"));

    for(unsigned int i=0;i<6;++i) {
        const wchar_t *values[]={L"0",L"17",L"-1",L"invalid",L"99999999999999999999999999999999",L""};
        assert(WritePrivateProfileStringW(L"save_load_observation",L"capture_limit",values[i],ini));
        assert(CoopSaveLoadEvidenceStart(log));assert(*slot==(LONG)(uintptr_t)CoopSaveLoadTestOriginal);
    }
    assert(WritePrivateProfileStringW(L"save_load_observation",L"capture_limit",L"1",ini));
    assert(!CoopSaveLoadEvidenceStart(log));LONG our_target=*slot;
    set_slot((LONG)(uintptr_t)foreign);assert(!CoopSaveLoadEvidenceStop());
    assert(*slot==(LONG)(uintptr_t)foreign);set_slot(our_target);assert(CoopSaveLoadEvidenceStop());
    assert(*slot==(LONG)(uintptr_t)CoopSaveLoadTestOriginal);
    assert(WritePrivateProfileStringW(L"save_load_observation",L"enabled",L"0",ini));
    assert(!CoopSaveLoadEvidenceStart(log));
    MEMORY_BASIC_INFORMATION region;assert(VirtualQuery((void *)slot,&region,sizeof(region))==sizeof(region));
    assert(region.Protect==PAGE_READONLY);assert(VirtualFree((void *)slot,0,MEM_RELEASE));
    assert(DeleteFileW(ini));assert(DeleteFileW(log));assert(RemoveDirectoryW(profile));assert(RemoveDirectoryW(root));
    puts("PASS save-load evidence: x86 thiscall/results/last-error, defaults/profile/signature/foreign-owner guards, bounded cross-thread records and restoration");
    return 0;
}
