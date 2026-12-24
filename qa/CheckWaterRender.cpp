#define NOMINMAX
#include <windows.h>
#include <d3d9.h>
#include <cassert>
#include <cmath>
#include <cstdio>
#include "../src/Water.h"

// Draw every reachable GS FIX code into a hidden D3D9 target. The XRGB
// texture has no alpha channel, like the stock waterclear256 raster.
int main() {
    constexpr int width=56,height=4;
    HWND window=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"Water Test",
                                WS_POPUP,0,0,width,height,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(window);
    auto api=Direct3DCreate9(D3D_SDK_VERSION);
    assert(api);
    D3DPRESENT_PARAMETERS pp{};
    pp.Windowed=TRUE;
    pp.hDeviceWindow=window;
    pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
    pp.BackBufferFormat=D3DFMT_X8R8G8B8;
    pp.BackBufferWidth=width;
    pp.BackBufferHeight=height;
    IDirect3DDevice9* dev=nullptr;
    assert(SUCCEEDED(api->CreateDevice(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,
                                      D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&dev)));
    IDirect3DTexture9* raster=nullptr;
    assert(SUCCEEDED(dev->CreateTexture(1,1,1,0,D3DFMT_X8R8G8B8,D3DPOOL_MANAGED,&raster,nullptr)));
    D3DLOCKED_RECT lock{};
    assert(SUCCEEDED(raster->LockRect(0,&lock,nullptr,0)));
    *static_cast<DWORD*>(lock.pBits)=0x00ffffff;
    assert(SUCCEEDED(raster->UnlockRect(0)));
    assert(SUCCEEDED(dev->SetTexture(0,raster)));
    assert(SUCCEEDED(dev->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_MODULATE)));
    assert(SUCCEEDED(dev->SetRenderState(D3DRS_ZENABLE,FALSE)));
    assert(SUCCEEDED(dev->SetRenderState(D3DRS_LIGHTING,FALSE)));
    assert(SUCCEEDED(dev->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE)));
    assert(SUCCEEDED(dev->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE)));
    assert(SUCCEEDED(dev->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA)));
    assert(SUCCEEDED(dev->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA)));
    assert(SUCCEEDED(dev->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1)));
    assert(SUCCEEDED(dev->Clear(0,nullptr,D3DCLEAR_TARGET,D3DCOLOR_XRGB(255,0,130),1,0)));
    assert(SUCCEEDED(dev->BeginScene()));
    for(int x=0;x<width;++x) {
        const auto alpha=CWaterLevel::GetBlendAlpha(BYTE(200+x));
        const DWORD colour=D3DCOLOR_ARGB(alpha,0,255,34);
        struct Vertex { float x,y,z,rhw; DWORD colour; float u,v; };
        const Vertex vertices[]={
            {x-.5f,-.5f,0,1,colour,0,0}, {x+.5f,-.5f,0,1,colour,1,0},
            {x-.5f,height-.5f,0,1,colour,0,1}, {x+.5f,height-.5f,0,1,colour,1,1}
        };
        assert(SUCCEEDED(dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,vertices,sizeof(Vertex))));
    }
    assert(SUCCEEDED(dev->EndScene()));
    IDirect3DSurface9 *back=nullptr,*copy=nullptr;
    assert(SUCCEEDED(dev->GetRenderTarget(0,&back)));
    assert(SUCCEEDED(dev->CreateOffscreenPlainSurface(width,height,D3DFMT_X8R8G8B8,
                                                     D3DPOOL_SYSTEMMEM,&copy,nullptr)));
    assert(SUCCEEDED(dev->GetRenderTargetData(back,copy)));
    assert(SUCCEEDED(copy->LockRect(&lock,nullptr,D3DLOCK_READONLY)));
    int maxError=0;
    for(int x=0;x<width;++x) {
        const int fix=(200+x)/2;
        const BYTE* pixel=static_cast<const BYTE*>(lock.pBits)+lock.Pitch+4*x;
        const int expected[]={130+int(std::floor(-96*fix/128.)),255*fix/128,
                              255+int(std::floor(-255*fix/128.))};
        for(int k=0;k<3;++k) {
            int error=std::abs(expected[k]-int(pixel[k]));
            if(error>maxError) maxError=error;
            assert(error<=1);
        }
    }
    assert(SUCCEEDED(copy->UnlockRect()));
    copy->Release();
    back->Release();
    raster->Release();
    dev->Release();
    api->Release();
    DestroyWindow(window);
    std::printf("Water D3D9 blend: 56 alpha bytes, 28 FIX values. Maximum channel error %d.\n",maxError);
}
