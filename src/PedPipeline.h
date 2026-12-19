#pragma once
#include "RenderTypes.h"
#include <cstdint>
#include <cstring>

// Use the paired shaders for known lit, textured skins. Other materials
// retain the normal-only path when its shader signature matches.
class CPedPipeline {
public:
    struct Program {
        unsigned bytes;
        uint64_t original,modified;
        unsigned operands[4];
        DWORD constants; // DEF cN = (3,0,1,0)
        static uint64_t Hash(const void* data,unsigned size) {
            uint64_t h=14695981039346656037ULL;
            const auto* p=static_cast<const BYTE*>(data);
            while(size--) h=(h^*p++)*1099511628211ULL;
            return h;
        }
        bool FirstBone(DWORD* tokens,unsigned size) const {
            if(size!=bytes || Hash(tokens,size)!=original) return false;
            for(int j=0;j<4;j++)
                tokens[operands[j]]=(j==1 ? 0xa0aa0000u : 0xa0550000u)|constants;
            return Hash(tokens,size)==modified;
        }
    };
    static constexpr Program programs[]={
        {0x84c,0x004669b547721c5dULL,0xc3656fc6425c5cb6ULL,{228,232,261,290},4},
        {0xb14,0xdc627fb830fee722ULL,0x31f375379c5d73c9ULL,{279,283,326,369},11}
    };
    static constexpr unsigned ambientBytes=0x414,textureBytes=0x138;
    static constexpr uint64_t ambientHash=0x09e0e7af1b4d621dULL,textureHash=0x30b4f29f509fb452ULL;
    static bool IsLit(unsigned flags) {
        constexpr unsigned prelit=8,lighting=0x20;
        return (flags&(prelit|lighting))==lighting;
    }
    void Close() {
        for(auto& entry:cache) {
            entry.Clear();
        }
        if(textureSource) textureSource->Release();
        if(texture) texture->Release();
        textureSource=texture=nullptr;
    }
    bool BindLighting(Device* d,unsigned slot,IDirect3DVertexShader9* source,
                      Shader* pixel,const DWORD* vs,const DWORD* ps) {
        if(cache[slot].source!=source) Prepare(d,source,slot);
        auto& entry=cache[slot];
        if(!entry.verified) return false;
        if(textureSource!=pixel) {
            if(textureSource) textureSource->Release();
            if(texture) texture->Release();
            texture=nullptr;
            textureSource=pixel;
            pixel->AddRef();
            DWORD code[textureBytes/4];
            UINT bytes=sizeof code;
            if(SUCCEEDED(pixel->GetFunction(code,&bytes)) && bytes==textureBytes &&
               Program::Hash(code,bytes)==textureHash)
                d->CreatePixelShader(ps,&texture);
        }
        if(!texture) return false;
        if(!entry.lighting && FAILED(d->CreateVertexShader(vs,&entry.lighting))) return false;
        if(FAILED(d->SetVertexShader(entry.lighting))) return false;
        if(SUCCEEDED(d->SetPixelShader(texture))) return true;
        d->SetVertexShader(source);
        return false;
    }
    IDirect3DVertexShader9* GetShader(Device* d,IDirect3DVertexShader9* source,unsigned slot) {
        if(slot>=2) return nullptr;
        if(cache[slot].source!=source) Prepare(d,source,slot);
        return cache[slot].shader;
    }
private:
    struct Entry {
        IDirect3DVertexShader9 *source,*shader,*lighting;
        bool verified;
        void Clear() {
            if(source) source->Release();
            if(shader) shader->Release();
            if(lighting) lighting->Release();
            *this={};
        }
    };
    Entry cache[3]{};
    Shader *textureSource=nullptr,*texture=nullptr;
    void Prepare(Device* d,IDirect3DVertexShader9* source,unsigned slot) {
        auto& entry=cache[slot];
        entry.Clear();
        source->AddRef();
        entry.source=source;
        DWORD tokens[programs[1].bytes/sizeof(DWORD)];
        UINT size=sizeof tokens;
        if(FAILED(source->GetFunction(tokens,&size))) return;
        if(slot==2) {
            entry.verified=size==ambientBytes && Program::Hash(tokens,size)==ambientHash;
        } else if(programs[slot].FirstBone(tokens,size)) {
            entry.verified=true;
            d->CreateVertexShader(tokens,&entry.shader);
        }
    }
};
