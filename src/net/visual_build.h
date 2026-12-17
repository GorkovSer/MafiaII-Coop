#ifndef COOP_VISUAL_BUILD_H
#define COOP_VISUAL_BUILD_H
#include <windows.h>
#include <bcrypt.h>
#include <string.h>
#include <wchar.h>
#include "wire.h"

/* Compatibility only, NOT authentication. The existing 32-byte HELLO build
   field covers both the pinned EXE digest and the exact visual runtime bytes.
   No path, profile data or extra packet travels over the network. */
static int CoopVisualBuildToken(unsigned char token[32]) {
    wchar_t path[MAX_PATH];
    HMODULE module=NULL;
    memset(token,0,32);
#ifdef COOP_OBSERVER
    /* Identify our module rather than whichever directory the game started in. */
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        (LPCWSTR)(uintptr_t)&CoopVisualBuildToken,&module)) return 0;
#endif
    DWORD n=GetModuleFileNameW(module,path,MAX_PATH);
    if(!n || n>=MAX_PATH) return 0;
#ifndef COOP_OBSERVER
    /* Standalone bridge/trajectory fixtures carry a sibling observer. */
    wchar_t *base=wcsrchr(path,L'\\');
    if(!base || (size_t)(base-path)+1+wcslen(L"coop_observer.dll")>=MAX_PATH) return 0;
    wcscpy(base+1,L"coop_observer.dll");
#endif
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL|FILE_FLAG_SEQUENTIAL_SCAN,NULL);
    if(file==INVALID_HANDLE_VALUE) return 0;
    LARGE_INTEGER length;
    BCRYPT_ALG_HANDLE algorithm=NULL;BCRYPT_HASH_HANDLE hash=NULL;
    int ok=GetFileType(file)==FILE_TYPE_DISK && GetFileSizeEx(file,&length) &&
        length.QuadPart>0 && length.QuadPart<=32*1024*1024 &&
        BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,NULL,0)==0 &&
        BCryptCreateHash(algorithm,&hash,NULL,0,NULL,0,0)==0 &&
        BCryptHashData(hash,(PUCHAR)CoopGameBuild,32,0)==0;
    unsigned char bytes[8192];
    DWORD total=0;
    while(ok) {
        DWORD count=0;
        if(!ReadFile(file,bytes,sizeof(bytes),&count,NULL)) {ok=0;break;}
        if(!count) break;
        total+=count;
        ok=total<=length.QuadPart && BCryptHashData(hash,bytes,count,0)==0;
    }
    ok=ok && total==length.QuadPart && BCryptFinishHash(hash,token,32,0)==0;
    if(hash) BCryptDestroyHash(hash);
    if(algorithm) BCryptCloseAlgorithmProvider(algorithm,0);
    CloseHandle(file);
    if(!ok) memset(token,0,32);
    return ok;
}
#endif
