#pragma once
#include "RenderTypes.h"

namespace {
template<class T> void Release(T*& p) {
    if(p) p->Release();
    p=nullptr;
}
struct SavedState {
    Device* dev;
    IDirect3DStateBlock9* state=nullptr;
    Surface *target=nullptr, *depth=nullptr;
    D3DVIEWPORT9 viewport{};
    explicit SavedState(Device* d):dev(d){}
    bool Save() {
        if (FAILED(dev->GetRenderTarget(0,&target)) || FAILED(dev->GetViewport(&viewport))) return false;
        HRESULT hr=dev->GetDepthStencilSurface(&depth);
        if (FAILED(hr) && hr!=D3DERR_NOTFOUND) return false;
        return SUCCEEDED(dev->CreateStateBlock(D3DSBT_ALL,&state));
    }
    ~SavedState() {
        if(state) {
            dev->SetRenderTarget(0,target);
            dev->SetDepthStencilSurface(depth);
            state->Apply();
            dev->SetViewport(&viewport);
        }
        Release(state); Release(depth); Release(target);
    }
};
}
