#pragma once
#include "Game.h"
#include "RenderTypes.h"

// Scope sampler 1 to a single MatFX draw. The host caches its state.
struct CReflectionSampler {
    static constexpr D3DSAMPLERSTATETYPE states[]={D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV,
                                                 D3DSAMP_MINFILTER,D3DSAMP_MAGFILTER};
    DWORD saved[4]{};
    IDirect3DBaseTexture9* previous=nullptr;
    Device* device=nullptr;
    bool Bind(Device* d,Texture* texture) {
        if(!texture) return false;
        for(int i=0;i<4;i++) if(FAILED(d->GetSamplerState(1,states[i],saved+i))) return false;
        if(FAILED(d->GetTexture(1,&previous))) return false;
        device=d;
        if(FAILED(d->SetTexture(1,texture))) return false;
        for(int i=0;i<4;i++)
            if(FAILED(d->SetSamplerState(1,states[i],i<2 ? DWORD(D3DTADDRESS_WRAP) : DWORD(D3DTEXF_LINEAR))))
                return false;
        return true;
    }
    ~CReflectionSampler() {
        if(!device) return;
        device->SetTexture(1,previous);
        Release(previous);
        for(int i=0;i<4;i++) device->SetSamplerState(1,states[i],saved[i]);
    }
};

// librw owns the reflection camera. Redirect its draw calls only between
// BeginUpdate and EndUpdate, leaving the raster and state cache untouched.
struct CReflectionBuffer {
    // SLUS_215.90 0x35ca44 uploads two exponents of 7 to 0x2f39d8.
    static constexpr int Resolution=1<<7;
    Raster color;
    Surface* resolve=nullptr;
    Surface* downsample[2]{};
    int width=0;
    Surface *depth=nullptr,*oldColor=nullptr,*oldDepth=nullptr;
    D3DVIEWPORT9 viewport{};
    bool failed=false;
    void Close() {
        color.Close();
        Release(depth);
        Release(resolve);
        for(auto& surface:downsample) Release(surface);
        width=0;
        failed=false;
    }
    bool Open(Device* d,int size) {
        if(depth && width!=size) Close();
        if(failed || depth) return depth!=nullptr;
        if(color.Create(d,size,size,D3DFMT_A8R8G8B8)) {
            width=size;
            for(auto format:{D3DFMT_D24S8,D3DFMT_D16})
                if(SUCCEEDED(d->CreateDepthStencilSurface(size,size,format,D3DMULTISAMPLE_NONE,
                                                        0,TRUE,&depth,nullptr))) return true;
        }
        Close();
        failed=true;
        Log("Reflection buffer unavailable. Using native camera resolution.");
        return false;
    }
    // 0x2f3bf8 maps the entire frame onto the square before adding the
    // two wrapped highlights. Resolve MSAA at source size before resizing.
    bool CopyFrame(Device* d,Surface* source) {
        D3DSURFACE_DESC src{};
        if(!source || FAILED(source->GetDesc(&src)) || !Open(d,Resolution)) return false;
        if(src.MultiSampleType!=D3DMULTISAMPLE_NONE) {
            D3DSURFACE_DESC tmp{};
            if(resolve && (FAILED(resolve->GetDesc(&tmp)) || tmp.Width!=src.Width ||
                           tmp.Height!=src.Height || tmp.Format!=src.Format)) Release(resolve);
            if(!resolve && FAILED(d->CreateRenderTarget(src.Width,src.Height,src.Format,
                            D3DMULTISAMPLE_NONE,0,FALSE,&resolve,nullptr))) return false;
            if(FAILED(d->StretchRect(source,nullptr,resolve,nullptr,D3DTEXF_NONE))) return false;
            source=resolve;
        }
        // A flat panel can project to one texel. Reduce the scene in
        // filtered steps so a single wire or leaf cannot light the panel.
        for(unsigned i=0;i<2;i++) {
            const UINT size=Resolution<<(2-i);
            if(src.Width<size || src.Height<size) continue;
            auto& target=downsample[i];
            if(!target && FAILED(d->CreateRenderTarget(size,size,D3DFMT_A8R8G8B8,
                                    D3DMULTISAMPLE_NONE,0,FALSE,&target,nullptr))) break;
            if(FAILED(d->StretchRect(source,nullptr,target,nullptr,D3DTEXF_LINEAR))) break;
            source=target;
        }
        return SUCCEEDED(d->StretchRect(source,nullptr,color.surface,nullptr,D3DTEXF_LINEAR)) ||
               SUCCEEDED(d->StretchRect(source,nullptr,color.surface,nullptr,D3DTEXF_NONE));
    }
    void EndUpdate(Device* d) {
        d->SetDepthStencilSurface(nullptr);
        d->SetRenderTarget(0,oldColor);
        d->SetDepthStencilSurface(oldDepth);
        d->SetViewport(&viewport);
        Release(oldColor);
        Release(oldDepth);
    }
    bool BeginUpdate(Device* d,int size,D3DCOLOR sky,bool copied=false) {
        if(!Open(d,size) || FAILED(d->GetViewport(&viewport)) ||
           FAILED(d->GetRenderTarget(0,&oldColor))) return false;
        HRESULT hr=d->GetDepthStencilSurface(&oldDepth);
        if(FAILED(hr) && hr!=D3DERR_NOTFOUND) {
            Release(oldColor);
            return false;
        }
        const DWORD clear=copied ? D3DCLEAR_ZBUFFER : (D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER);
        if(SUCCEEDED(d->SetDepthStencilSurface(nullptr)) &&
           SUCCEEDED(d->SetRenderTarget(0,color.surface)) &&
           SUCCEEDED(d->SetDepthStencilSurface(depth)) &&
           SUCCEEDED(d->Clear(0,nullptr,clear,sky,1,0))) return true;
        EndUpdate(d);
        return false;
    }
};
