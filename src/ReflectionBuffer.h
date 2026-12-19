#pragma once
#include "Game.h"
#include "RenderTypes.h"

// librw owns the reflection camera. Redirect its draw calls only between
// BeginUpdate and EndUpdate, leaving the raster and state cache untouched.
struct CReflectionBuffer {
    // SLUS_215.90 0x35ca44 uploads two exponents of 7 to 0x2f39d8.
    static constexpr int Resolution=1<<7;
    Raster color;
    Surface* resolve=nullptr;
    int width=0;
    Surface *depth=nullptr,*oldColor=nullptr,*oldDepth=nullptr;
    D3DVIEWPORT9 viewport{};
    bool failed=false;
    void Close() {
        color.Close();
        Release(depth);
        Release(resolve);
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
        return SUCCEEDED(d->StretchRect(source,nullptr,color.surface,nullptr,D3DTEXF_NONE));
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
