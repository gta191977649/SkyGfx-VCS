#include "../src/SkyGfx.cpp"
#include <cassert>
#include <vector>

// Hidden D3D9 integration test. No game process or window activation.
Device* dev;
Surface* back;
UINT w=256,h=128;
void Reset() {
    D3DPRESENT_PARAMETERS pp{};
    D3DDEVICE_CREATION_PARAMETERS cp{};
    assert(SUCCEEDED(dev->GetCreationParameters(&cp)));
    pp.hDeviceWindow=cp.hFocusWindow;
    pp.Windowed=TRUE;
    pp.BackBufferWidth=w;
    pp.BackBufferHeight=h;
    pp.BackBufferFormat=D3DFMT_X8R8G8B8;
    pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
    pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    Close();
    Release(back);
    assert(SUCCEEDED(dev->Reset(&pp)));
    assert(SUCCEEDED(dev->GetRenderTarget(0,&back)));
}
int Pixel(Surface* src,int x=0,int y=0) {
    D3DSURFACE_DESC desc{};
    assert(SUCCEEDED(src->GetDesc(&desc)));
    Surface* copy=nullptr;
    assert(SUCCEEDED(dev->CreateOffscreenPlainSurface(desc.Width,desc.Height,desc.Format,
                                                     D3DPOOL_SYSTEMMEM,&copy,nullptr)));
    assert(SUCCEEDED(dev->GetRenderTargetData(src,copy)));
    D3DLOCKED_RECT lock{};
    assert(SUCCEEDED(copy->LockRect(&lock,nullptr,D3DLOCK_READONLY)));
    int b=static_cast<BYTE*>(lock.pBits)[y*lock.Pitch+4*x];
    copy->UnlockRect();
    Release(copy);
    return b;
}
void Frame(int grey,int style=1,int edge=-1) {
    assert(SUCCEEDED(dev->ColorFill(back,nullptr,D3DCOLOR_XRGB(grey,grey,grey))));
    if(edge>=0) {
        RECT r={edge,0,edge+1,LONG(h)};
        assert(SUCCEEDED(dev->ColorFill(back,&r,0xffffffff)));
    }
    assert(SUCCEEDED(dev->BeginScene()));
    assert(post.Render(dev,style));
    assert(SUCCEEDED(dev->EndScene()));
    Surface* current=nullptr;
    assert(SUCCEEDED(dev->GetRenderTarget(0,&current)) && current==back);
    Release(current);
}
void Check(int value,int expected,int tolerance=0) {
    printf(" %d/%d",value,expected);
    fflush(stdout);
    assert(abs(value-expected)<=tolerance);
}
void CheckVehicleAlpha() {
    assert(pipeline.Open(dev));
    alignas(void*) BYTE mat[16]{};
    mat[11]=76;
    dev->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
    dev->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_ONE);
    assert(pipeline.VehicleShader(mat)==pipeline.premultiplied);
    Field<void*>(mat,0)=dev;
    assert(pipeline.VehicleShader(mat)==pipeline.paint);
    Field<void*>(mat,0)=nullptr;
    dev->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_ONE);
    assert(pipeline.VehicleShader(mat)==pipeline.paint);
    dev->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
    dev->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
    dev->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    dev->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1|D3DFVF_TEXCOORDSIZE3(0));
    // librw binds a white fallback texture for untextured material draws.
    IDirect3DTexture9* tex=nullptr;
    assert(SUCCEEDED(dev->CreateTexture(1,1,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&tex,nullptr)));
    D3DLOCKED_RECT lock{};
    assert(SUCCEEDED(tex->LockRect(0,&lock,nullptr,0)));
    *static_cast<DWORD*>(lock.pBits)=0xffffffff;
    tex->UnlockRect(0);
    dev->SetTexture(0,tex);
    const float white[4]={1,1,1,1};
    dev->SetPixelShaderConstantF(4,white,1);
    printf("vehicle glass, straight and premultiplied blending");
    for(int src:{D3DBLEND_ONE,D3DBLEND_SRCALPHA}) {
        dev->SetRenderState(D3DRS_SRCBLEND,src);
        for(int alpha:{0,76,101,255}) {
            mat[11]=BYTE(alpha);
            auto shader=pipeline.VehicleShader(mat);
            if(alpha==255 || src==D3DBLEND_SRCALPHA) assert(shader==pipeline.paint);
            DWORD glass=D3DCOLOR_ARGB(alpha,102,182,194);
            struct Vertex {float x,y,z,rhw; DWORD color; float u,v,fog;};
            Vertex quad[]={{0,0,0,1,glass,0,0,1},{16,0,0,1,glass,0,0,1},
                           {0,16,0,1,glass,0,0,1},{16,16,0,1,glass,0,0,1}};
            assert(SUCCEEDED(dev->ColorFill(back,nullptr,D3DCOLOR_XRGB(30,30,30))));
            assert(SUCCEEDED(dev->BeginScene()));
            assert(SUCCEEDED(dev->SetPixelShader(shader)));
            assert(SUCCEEDED(dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,quad,sizeof(Vertex))));
            assert(SUCCEEDED(dev->EndScene()));
            Check(Pixel(back,8,8),(194*alpha+30*(255-alpha)+127)/255,1);
        }
    }
    dev->SetTexture(0,nullptr);
    Release(tex);
    printf("\n");
    Reset();
}
void CheckReflections() {
    for(int size:{128,256,512,1024}) {
        assert(pipeline.Open(dev));
        auto& buffer=pipeline.buffer;
        assert(buffer.BeginUpdate(dev,size,D3DCOLOR_XRGB(12,34,56)));
        D3DVIEWPORT9 vp{};
        assert(SUCCEEDED(dev->GetViewport(&vp)) && vp.Width==UINT(size) && vp.Height==UINT(size));
        buffer.EndUpdate(dev);
        assert(SUCCEEDED(dev->GetViewport(&vp)) && vp.Width==w && vp.Height==h);
        assert(Pixel(buffer.color.surface,size-1,size-1)==56);
        Surface* current=nullptr;
        assert(SUCCEEDED(dev->GetRenderTarget(0,&current)) && current==back);
        Release(current);
        Reset();
        assert(!buffer.color.tex && !buffer.depth);
    }
}
int main() {
    GetFullPathNameA("build\\test-render.log",MAX_PATH,files.log_path,nullptr);
    std::vector<BYTE> memory(0x2609000);
    game=memory.data();
    auto api=Direct3DCreate9(D3D_SDK_VERSION);
    assert(api);
    HWND window=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"Render Test",
        WS_POPUP,-10000,-10000,256,128,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    D3DPRESENT_PARAMETERS pp{};
    pp.Windowed=TRUE;
    pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
    assert(SUCCEEDED(api->CreateDevice(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,
        D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&dev)));
    Reset();
    CheckVehicleAlpha();
    CheckReflections();
    assert(pipeline.Open(dev));
    Field<int>(game,0x252e510)=101;
    Field<int>(game,0x252e50c)=32;
    bloom=true; intensity=1; renderPasses=2;
    printf("threshold and additive passes (actual/expected)");
    Frame(40); Check(Pixel(back),40); Check(Pixel(post.blur[0].surface),0);
    Frame(120); Check(Pixel(post.blur[0].surface),70); Check(Pixel(back),190,1);
    // A flat field exercises all seven spans in each indexed draw,
    // including each 8-bit blend before the following contribution.
    Field<int>(game,0x252e510)=126;
    Field<int>(game,0x252e50c)=44;
    for(int grey:{61,62,63,122,139,180,215,255}) {
        int filtered=std::max(0,grey-63);
        for(filterPasses=1;filterPasses<=4;filterPasses++) {
            Frame(grey);
            filtered=7*((filtered*36+127)/255);
            Check(Pixel(post.blur[filterPasses&1].surface,128,64),filtered);
            Check(Pixel(back),std::min(255,grey+2*((filtered*176+127)/255)),2);
        }
    }
    filterPasses=4;
    Frame(0,1,100);
    assert(Pixel(back,99,64)>0 && Pixel(back,70,64)==0 && Pixel(back,100,64)==255);
    renderPasses=1;
    Frame(139); int single=Pixel(back);
    renderPasses=2;
    Frame(139); Check(Pixel(back),139+2*(single-139),1);
    renderPasses=0;
    Frame(180); Check(Pixel(back),180);
    renderPasses=2;
    Field<int>(game,0x252e50c)=0;
    Frame(180); Check(Pixel(back),180);
    printf("\ncolour and integer timecycle getters");
    bloom=false; colour=true;
    Field<float>(game,0x252e544)=128;
    Frame(100); Check(Pixel(back),150,1);
    colour=false; trails=true;
    Field<float>(game,0x252e564)=100;
    Field<float>(game,0x252e568)=2.75f;
    Frame(0,1,100);
    Check(Pixel(back,102,64),92,2);
    Check(Pixel(back,103,64),0);
    Field<float>(game,0x252e564)=38.99f;
    Frame(0,1,100); Check(Pixel(back,102,64),50,1);
    Field<float>(game,0x252e564)=0;
    history=32.f/255;
    printf("\nhistory at simulated 30/60/120 fps, native override, style switch and reset");
    for(unsigned fps:{30,60,120}) {
        post.last=0; Frame(255); Check(Pixel(back),255);
        post.last=GetTickCount64()-1000/fps;
        Frame(0); Check(Pixel(back),32,1);
    }
    Frame(255); game[0x1bf1021]=1;
    Frame(0); Check(Pixel(back),0);
    game[0x1bf1021]=0;
    Frame(255,0); Check(Pixel(back),255);
    Frame(0,2); Check(Pixel(back),0);
    Frame(255); Check(Pixel(back),255);
    w=960; h=600;
    Reset(); Frame(0); Check(Pixel(back),0);
    Close(); Release(back); Release(dev); Release(api);
    DestroyWindow(window);
    puts("\nD3D9 OK");
}
