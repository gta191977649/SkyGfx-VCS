#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <d3d9.h>

using Device = IDirect3DDevice9;
using Surface = IDirect3DSurface9;
using Texture = IDirect3DTexture9;
using Shader = IDirect3DPixelShader9;


struct Raster {
    Texture* tex=nullptr;
    Surface* surface=nullptr;
    bool Create(Device* dev, UINT w, UINT h, D3DFORMAT format) {
        return SUCCEEDED(dev->CreateTexture(w,h,1,D3DUSAGE_RENDERTARGET,format,D3DPOOL_DEFAULT,&tex,nullptr))
            && SUCCEEDED(tex->GetSurfaceLevel(0,&surface));
    }
    void Close() {
        if(surface) surface->Release();
        if(tex) tex->Release();
        surface=nullptr;
        tex=nullptr;
    }
};

namespace Screen {
struct Vertex {
    float x,y,z,rhw;
    DWORD color;
    float u,v;
};
inline void MakeQuad(Vertex* v,float w,float h,float u,float t,DWORD color,
                     float x=0,float y=0) {
    for(int i=0;i<4;i++) {
        float right=float(i>>1),bottom=float(i&1);
        v[i]={x+right*w,y+bottom*h,0,1,color,u+right,t+bottom};
    }
}
}
