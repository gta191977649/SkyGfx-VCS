#pragma once
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <d3d9.h>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
namespace {
BYTE* game;
wchar_t logPath[MAX_PATH];
template<class T> T Read(size_t rva) {
    T value;
    memcpy(&value,game+rva,sizeof value);
    return value;
}
void Log(const char* fmt,...) {
    FILE* f = _wfopen(logPath,L"a");
    if (!f) return;
    va_list args;
    va_start(args,fmt);
    vfprintf(f,fmt,args);
    va_end(args);
    fputc('\n',f);
    fclose(f);
}
enum class GameBuild { Unknown, Original, FastFix2 };
GameBuild build=GameBuild::Unknown;

GameBuild IdentifyBuild(const wchar_t* file) {
    FILE* f=_wfopen(file,L"rb");
    if (!f) return GameBuild::Unknown;
    BCRYPT_ALG_HANDLE alg=nullptr;
    BCRYPT_HASH_HANDLE hash=nullptr;
    BYTE digest[32]{}, block[32768];
    bool ok=BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)==0 &&
            BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0)==0;
    while (ok) {
        auto n=fread(block,1,sizeof block,f);
        if (!n) break;
        ok=BCryptHashData(hash,block,ULONG(n),0)==0;
    }
    ok=ok && !ferror(f) && BCryptFinishHash(hash,digest,32,0)==0;
    fclose(f);
    if(hash) BCryptDestroyHash(hash);
    if(alg) BCryptCloseAlgorithmProvider(alg,0);
    constexpr BYTE original[] = {0xe5,0x76,0x37,0xd0,0x91,0x44,0x79,0xb3,0x96,0xb4,0xb8,0xf1,0xf6,0x7e,0xd9,0x05,
                          0xda,0x51,0x6c,0x89,0xa8,0xfb,0xc6,0x34,0x09,0x70,0x95,0x56,0xf9,0x5b,0x83,0x18};
    constexpr BYTE fastFix2[] = {0xe8,0x80,0x5d,0x4f,0xbb,0x57,0x81,0x7c,0x6f,0x02,0x0e,0x93,0x68,0xe0,0x79,0x34,
                                 0x4e,0xae,0x70,0xd9,0xc0,0x32,0x38,0x78,0x69,0x6f,0x12,0x3d,0x7b,0x4f,0x88,0xb7};
    if(ok && !memcmp(digest,original,sizeof digest)) return GameBuild::Original;
    if(ok && !memcmp(digest,fastFix2,sizeof digest)) return GameBuild::FastFix2;
    return GameBuild::Unknown;
}
bool Supported() {
    wchar_t file[MAX_PATH]{};
    DWORD n=GetModuleFileNameW(nullptr,file,MAX_PATH);
    if(!n || n>=MAX_PATH) return false;
    build=IdentifyBuild(file);
    if(build==GameBuild::Unknown) return false;
    Log("Game build: %s",build==GameBuild::FastFix2 ? "fast_fix2" : "original");
    return true;
}
template<class T> void Release(T*& p) {
    if (p) p->Release();
    p=nullptr;
}
// These sites are all existing x64 calls with shadow space. Validate the
// complete displaced instructions before changing any site.
struct Site {
    size_t rva;
    const char* expected;
    uintptr_t function;
    BYTE original[40]{}, replacement[40]{};
    size_t length=0;
    bool Prepare() {
        if(!expected) return false;
        length=strlen(expected)/2;
        if(length<12 || length>sizeof original) return false;
        for(size_t i=0;i<length;i++) {
            unsigned n=0;
            if(sscanf(expected+2*i,"%2x",&n)!=1) return false;
            original[i]=BYTE(n);
        }
        if(memcmp(game+rva,original,length)) return false;
        memset(replacement,0x90,length);
        replacement[0]=0x48; replacement[1]=0xb8;
        memcpy(replacement+2,&function,8);
        replacement[10]=0xff; replacement[11]=0xd0;
        return true;
    }
    bool Write(const BYTE* data) {
        DWORD protection,unused;
        if(!VirtualProtect(game+rva,length,PAGE_EXECUTE_READWRITE,&protection)) return false;
        memcpy(game+rva,data,length);
        FlushInstructionCache(GetCurrentProcess(),game+rva,length);
        VirtualProtect(game+rva,length,protection,&unused);
        return true;
    }
};

// Both executables share the same data layout and function entry thunks.
// Code locations and their relative operands differ by function.
struct Location {
    size_t rva;
    const char* expected;
};
Site SelectSite(Location original,Location fastFix2,uintptr_t fn) {
    if(build==GameBuild::Unknown) return {};
    const auto& location=build==GameBuild::FastFix2 ? fastFix2 : original;
    return {location.rva,location.expected,fn};
}
}
