#pragma once
#define NOMINMAX
#include <windows.h>
#include "../third_party/gtavcs20-plugin-loader/vcsplugin.h"
#include <d3d9.h>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
namespace {
BYTE* game;
VCSPluginFiles files{};
template<class T> T Read(size_t rva) {
    T value;
    memcpy(&value,game+rva,sizeof value);
    return value;
}
void Log(const char* fmt,...) {
    char message[VCS_PLUGIN_LOG_MAX]{};
    va_list args;
    va_start(args,fmt);
    vsnprintf(message,sizeof message,fmt,args);
    va_end(args);
    vcs_plugin_log(files.log_path,"%s",message);
}
enum class GameBuild { Unknown, Original, FastFix2 };
GameBuild build=GameBuild::Unknown;

GameBuild IdentifyBuild(uint64_t hash) {
    switch(hash) {
        case 0xadb46b9476471303ULL: return GameBuild::Original;
        case 0x4c051b2262126954ULL: return GameBuild::FastFix2;
        default: return GameBuild::Unknown;
    }
}
[[maybe_unused]] bool Supported(const VCSPLUGIN_Context* ctx) {
    static_assert(sizeof(void*)==8 && VCSPLUGIN_API_VERSION==2);
    if(!ctx || ctx->api_version!=VCSPLUGIN_API_VERSION ||
       ctx->struct_size<sizeof(VCSPLUGIN_Context)) {
        Log("Invalid plugin context. Requires gtavcs20-plugin-loader API 2.");
        return false;
    }
    // Both supported x64 images have the same SizeOfImage.
    if(ctx->module!=GetModuleHandleW(nullptr) || !ctx->base ||
       ctx->base!=uintptr_t(ctx->module) || ctx->image_size!=0x2609000) {
        Log("Unexpected game module or image size. Nothing changed.");
        return false;
    }
    const auto detected=IdentifyBuild(ctx->binary_hash);
    if(detected==GameBuild::Unknown) {
        Log("Unsupported executable hash %016llx. Nothing changed.",
            (unsigned long long)ctx->binary_hash);
        return false;
    }
    game=reinterpret_cast<BYTE*>(ctx->base);
    build=detected;
    Log("Game build: %s (API %u)",build==GameBuild::FastFix2 ? "fast_fix2" : "original",
        unsigned(ctx->api_version));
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
