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
    assert(pipeline.Open(dev));
    Field<int>(game,0x252e510)=101;
    Field<int>(game,0x252e50c)=32;
    bloom=true; intensity=1; renderPasses=2;
    printf("threshold and additive passes (actual/expected)");
    Frame(40); Check(Pixel(back),40); Check(Pixel(post.blur[0].surface),0);
    Frame(120); Check(Pixel(post.blur[0].surface),70); Check(Pixel(back),190,1);
    // One white column. Sample each intermediate buffer to distinguish
    // axis from diagonal taps and per-tap truncation from rounded sums.
    filterPasses=1;
    Frame(0,1,100);
    Check(Pixel(post.blur[1].surface,99,64),30);
    Check(Pixel(post.blur[1].surface,100,64),60);
    filterPasses=2;
    Frame(0,1,100);
    Check(Pixel(post.blur[0].surface,98,64),8);
    Check(Pixel(post.blur[0].surface,100,64),16);
    filterPasses=4;
    Frame(0,1,100);
    Check(Pixel(back,99,64),2);
    Check(Pixel(back,70,64),0);
    Check(Pixel(back,100,64),255);
    // Weather 4 at 04:19. Flat light on a vehicle must not accumulate
    // the extra three contributions of a connected triangle strip.
    Field<int>(game,0x252e510)=126;
    Field<int>(game,0x252e50c)=44;
    for(int grey:{61,62,63,122,139,180,215,255}) {
        Frame(grey);
        int filtered=std::max(0,grey-62);
        for(int i=0;i<4;i++) filtered=4*((filtered*19)>>7);
        Check(Pixel(post.blur[0].surface,128,200),filtered);
        Check(Pixel(back),std::min(255,grey+((filtered*176)>>7)));
    }
    renderPasses=0;
    Frame(180); Check(Pixel(back),180);
    renderPasses=2;
    Field<int>(game,0x252e50c)=0;
    Frame(180); Check(Pixel(back),180);
    printf("\ncolour and fractional offsets");
    bloom=false; colour=true;
    Field<float>(game,0x252e544)=128;
    Frame(100); Check(Pixel(back),150,1);
    colour=false; trails=true;
    Field<float>(game,0x252e564)=100;
    Field<float>(game,0x252e568)=2.75f;
    Frame(0,1,100);
    Check(Pixel(back,102,64),0);
    Check(Pixel(back,103,64),92,2);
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
