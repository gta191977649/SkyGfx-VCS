#include "../src/SkyGfx.cpp"
#include <cassert>
#include <vector>

// Hidden D3D9 integration test. No game process or window activation.
Device* dev;
Surface* back;
UINT w=256,h=128;
void Reset(D3DMULTISAMPLE_TYPE samples=D3DMULTISAMPLE_NONE) {
    D3DPRESENT_PARAMETERS pp{};
    D3DDEVICE_CREATION_PARAMETERS cp{};
    assert(SUCCEEDED(dev->GetCreationParameters(&cp)));
    pp.hDeviceWindow=cp.hFocusWindow;
    pp.Windowed=TRUE;
    pp.MultiSampleType=samples;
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
int Pixel(Surface* src,int x=0,int y=0,int channel=0) {
    D3DSURFACE_DESC desc{};
    assert(SUCCEEDED(src->GetDesc(&desc)));
    Surface* copy=nullptr;
    assert(SUCCEEDED(dev->CreateOffscreenPlainSurface(desc.Width,desc.Height,desc.Format,
                                                     D3DPOOL_SYSTEMMEM,&copy,nullptr)));
    assert(SUCCEEDED(dev->GetRenderTargetData(src,copy)));
    D3DLOCKED_RECT lock{};
    assert(SUCCEEDED(copy->LockRect(&lock,nullptr,D3DLOCK_READONLY)));
    int b=static_cast<BYTE*>(lock.pBits)[y*lock.Pitch+4*x+channel];
    copy->UnlockRect();
    Release(copy);
    return b;
}
void Frame(int grey,int style=1,int edge=-1,bool calibrated=true) {
    assert(SUCCEEDED(dev->ColorFill(back,nullptr,D3DCOLOR_XRGB(grey,grey,grey))));
    if(edge>=0) {
        RECT r={edge,0,edge+1,LONG(h)};
        assert(SUCCEEDED(dev->ColorFill(back,&r,0xffffffff)));
    }
    assert(SUCCEEDED(dev->BeginScene()));
    assert(RenderEffects(dev,style,calibrated && style==1));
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
void CheckInterior() {
    auto& a=Field<CTimeCycle::Table>(game,0x252de80);
    auto& b=Field<CTimeCycle::Table>(game,0x252e180);
    Field<int>(game,0x252e510)=158;
    Field<int>(game,0x252e50c)=3;
    Field<float>(game,0x252e53c)=1;
    Field<float>(game,0x252e564)=43;
    Field<float>(game,0x252e568)=2.1f;
    Field<BYTE>(game,0x19a7c7c)=23;
    Field<short>(game,0x2546e64)=0;
    Field<short>(game,0x2546e68)=4;
    auto weights=reinterpret_cast<float*>(game+0x2538fc0);
    weights[0]=.375f; weights[1]=.375f; weights[2]=.125f; weights[3]=.125f;
    a[23][0]=30; a[0][0]=34; a[23][4]=36; a[0][4]=44;
    b[23][0]=1; b[0][0]=3; b[23][4]=4; b[0][4]=4;
    for(float fade:{0.f,.25f,1.f}) {
        Field<float>(game,0x252e578)=fade;
        const auto t=GetCurrentColours(true);
        assert(t.blur==(fade>0 ? 34.f : 43.f));
        assert(t.offset==(fade>0 ? 2.5f : 2.1f));
        assert(t.tint[0]==1 && t.limit==158 && t.strength==3);
        assert(GetCurrentColours(false).blur==43);
    }
    Field<short>(game,0x2546e68)=-1;
    assert(GetCurrentColours(true).blur==43);
    Field<short>(game,0x2546e68)=8;
    assert(GetCurrentColours(true).blur==43);
    Field<short>(game,0x2546e68)=4;
    weights[0]=NAN;
    assert(GetCurrentColours(true).blur==43);
    puts("interior fade, weather blend, midnight wrap, invalid input and stock style OK");
}
void CheckPedLighting() {
    assert(CPedPipeline::IsLit(0x77) && !CPedPipeline::IsLit(0x7f) && !CPedPipeline::IsLit(0x57));
    struct V {float x,y,z,nx,ny,nz,u,v;DWORD color;float weights[4];DWORD indices;};
    const D3DVERTEXELEMENT9 elements[]={
        {0,0,D3DDECLTYPE_FLOAT3,0,D3DDECLUSAGE_POSITION,0},
        {0,12,D3DDECLTYPE_FLOAT3,0,D3DDECLUSAGE_NORMAL,0},
        {0,24,D3DDECLTYPE_FLOAT2,0,D3DDECLUSAGE_TEXCOORD,0},
        {0,32,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_COLOR,0},
        {0,36,D3DDECLTYPE_FLOAT4,0,D3DDECLUSAGE_BLENDWEIGHT,0},
        {0,52,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_BLENDINDICES,0},
        D3DDECL_END()
    };
    IDirect3DVertexDeclaration9* decl=nullptr;
    assert(SUCCEEDED(dev->CreateVertexDeclaration(elements,&decl)));
    dev->SetVertexDeclaration(decl);
    V quad[4]{};
    for(int i=0;i<4;i++){
        quad[i].x=i&1 ? 1 : -1;
        quad[i].y=i&2 ? -1 : 1;
        quad[i].nz=1;
        quad[i].color=0xff000000;
        quad[i].weights[0]=quad[i].weights[1]=.5f;
        quad[i].indices=0x100;
    }
    const float identity[]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    const float bones[]={1,0,0,0,0,1,0,0,0,0,1,0,
                         1,0,0,0,0,1,0,0,0,0,-1,0};
    // Generic interior. The second bone would cancel the normal if blended.
    float light[]={1,1,1,1, 1,1,1,0, 0,0,0,1, 69/255.f,65/255.f,61/255.f,1,
                         0,1,1,0, 81/255.f,78/255.f,83/255.f,1, 0,0,0,0, 0,0,-1,0};
    const int counts[]={1,0,0,0,0,0,0,0,0,0,0,0};
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(0,identity,4)));
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(4,identity,4)));
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(8,identity,3)));
    float world[3]{},directional[3]{};
    CBrightness::SetLightsWithTimeOfDayColour(CBrightness::Default,world,light+12,directional);
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(12,light,8)));
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(41,bones,6)));
    assert(SUCCEEDED(dev->SetVertexShaderConstantI(0,counts,3)));
    Shader* ps=nullptr;
    assert(SUCCEEDED(dev->CreatePixelShader(PedPS,&ps)));
    dev->SetPixelShader(ps);
    dev->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    dev->SetRenderState(D3DRS_ZENABLE,FALSE);
    Texture* tex=nullptr;
    assert(SUCCEEDED(dev->CreateTexture(1,1,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&tex,nullptr)));
    D3DLOCKED_RECT pixel{};
    assert(SUCCEEDED(tex->LockRect(0,&pixel,nullptr,0)));
    *static_cast<DWORD*>(pixel.pBits)=D3DCOLOR_XRGB(128,128,128);
    tex->UnlockRect(0);
    dev->SetTexture(0,tex);
    printf("skin ambient, directional and mixed RGB");
    const DWORD* programs[]={PedAmbientVS,PedDirectionalVS,PedMixedVS};
    for(auto code:programs) {
        IDirect3DVertexShader9* vs=nullptr;
        assert(SUCCEEDED(dev->CreateVertexShader(code,&vs)));
        assert(SUCCEEDED(dev->SetVertexShader(vs)));
        assert(SUCCEEDED(dev->ColorFill(back,nullptr,0)));
        assert(SUCCEEDED(dev->BeginScene()));
        assert(SUCCEEDED(dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,quad,sizeof(V))));
        assert(SUCCEEDED(dev->EndScene()));
        const bool ambient=code==PedAmbientVS;
        Check(Pixel(back,64,64,2),ambient ? 63 : 103);
        Check(Pixel(back,64,64,1),ambient ? 59 : 98);
        Check(Pixel(back,64,64,0),ambient ? 56 : 97);
        Release(vs);
    }
    // Rigid body and skin share a four-lane light budget. A fifth light
    // would saturate the sample. A white key would erase its blue tint.
    assert(pipeline.Open(dev));
    const float carColour[]={1,1,1,1};
    const float lamps[]={
        10/255.f,20/255.f,30/255.f,1, 0,0,0,0, 0,0,-1,0,
        20/255.f,20/255.f,10/255.f,1, 0,0,0,0, 0,0,-1,0,
        10/255.f,10/255.f,10/255.f,1, 0,0,0,0, 0,0,-1,0,
        1,1,1,1, 0,0,0,0, 0,0,-1,0
    };
    const int five[]={5,0,0,0};
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(20,lamps,12)));
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(62,carColour,1)));
    assert(SUCCEEDED(dev->SetVertexShaderConstantI(0,five,1)));
    IDirect3DVertexShader9* skin=nullptr;
    assert(SUCCEEDED(dev->CreateVertexShader(PedDirectionalVS,&skin)));
    printf(" skin and vehicle with local lights");
    for(bool rigid:{false,true}) {
        assert(SUCCEEDED(dev->SetVertexShader(rigid ? pipeline.rigid : skin)));
        assert(SUCCEEDED(dev->SetPixelShader(rigid ? pipeline.rigidPaint : ps)));
        assert(SUCCEEDED(dev->BeginScene()));
        assert(SUCCEEDED(dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,quad,sizeof(V))));
        assert(SUCCEEDED(dev->EndScene()));
        Check(Pixel(back,64,64,2),123);
        Check(Pixel(back,64,64,1),123);
        Check(Pixel(back,64,64,0),122);
    }
    // PRIM 0x6C disables texturing. The white host placeholder must not
    // brighten an untextured rigid mesh. With TME set it must modulate.
    assert(SUCCEEDED(tex->LockRect(0,&pixel,nullptr,0)));
    *static_cast<DWORD*>(pixel.pBits)=0xffffffff;
    tex->UnlockRect(0);
    for(bool textured:{false,true}) {
        const float params[]={1,float(textured),0,0};
        assert(SUCCEEDED(dev->SetVertexShaderConstantF(60,params,1)));
        assert(SUCCEEDED(dev->BeginScene()));
        assert(SUCCEEDED(dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,quad,sizeof(V))));
        assert(SUCCEEDED(dev->EndScene()));
        Check(Pixel(back,64,64,2),textured ? 123*255/128 : 123);
    }
    // A short input normal must reach the centre of the left texel.
    // Ignore the reflection alpha and fog the combined paint exactly once.
    for(auto& v:quad) { v.nx=.5f; v.nz=.5f; }
    Texture* map=nullptr;
    assert(SUCCEEDED(dev->CreateTexture(2,2,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&map,nullptr)));
    assert(SUCCEEDED(map->LockRect(0,&pixel,nullptr,0)));
    for(int row=0;row<2;++row) {
        auto values=reinterpret_cast<DWORD*>(static_cast<BYTE*>(pixel.pBits)+row*pixel.Pitch);
        values[0]=0x00ff0000;
        values[1]=0x000000ff;
    }
    map->UnlockRect(0);
    const float halfFog[]={0,0,.5f,0};
    const float black[]={0,0,0,.5f};
    const float params[]={1,0,0,0, .70710678f,0,0,.5f};
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(60,params,2)));
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(62,black,1)));
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(14,halfFog,1)));
    assert(SUCCEEDED(dev->SetPixelShaderConstantF(0,black,1)));
    dev->SetTexture(1,tex);
    dev->SetSamplerState(1,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);
    dev->SetSamplerState(1,D3DSAMP_MINFILTER,D3DTEXF_POINT);
    {
        CReflectionSampler sampler;
        assert(sampler.Bind(dev,map));
        for(bool glass:{false,true}) {
            assert(SUCCEEDED(dev->SetPixelShader(glass ? pipeline.rigidGlass : pipeline.rigidPaint)));
            assert(SUCCEEDED(dev->BeginScene()));
            assert(SUCCEEDED(dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,quad,sizeof(V))));
            assert(SUCCEEDED(dev->EndScene()));
            Check(Pixel(back,64,64,2),glass ? 32 : 64,1);
            Check(Pixel(back,64,64,0),0,1);
        }
    }
    DWORD value{};
    assert(SUCCEEDED(dev->GetSamplerState(1,D3DSAMP_ADDRESSU,&value)) && value==D3DTADDRESS_CLAMP);
    assert(SUCCEEDED(dev->GetSamplerState(1,D3DSAMP_MINFILTER,&value)) && value==D3DTEXF_POINT);
    IDirect3DBaseTexture9* restored=nullptr;
    assert(SUCCEEDED(dev->GetTexture(1,&restored)) && restored==tex);
    Release(restored);
    dev->SetTexture(1,nullptr);
    Release(map);
    Release(skin);
    puts("");
    Release(ps);Release(decl);Release(tex);
    Reset();
}
#include "CheckModulation.h"

void CheckBuildings() {
    assert(pipeline.Open(dev));
    const CBuildingPipeline shaders{pipeline.building,pipeline.prelit,pipeline.base,pipeline.modulate};
    struct Vertex {float x,y,z; DWORD color; float u,v;};
    const float matrix[]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    const float constants[]={1,1,1,1, 1,0,0,0, 0,0,0,1};
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(0,matrix,4)));
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(12,constants,3)));
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(60,matrix,4)));
    dev->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    dev->SetRenderState(D3DRS_ZENABLE,FALSE);
    assert(SUCCEEDED(dev->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1)));
    CheckModulation(shaders);
    printf("sector RGB555, fallback and RGB resolve");
    for(bool reference:{false,true}) {
        CBuildingPipeline::Material m{reference,true,true,false,true,{255,255,255,255},{1,0,0,0,0,1,0,0}};
        auto sample=[&](int b,float primary,float add,int expected) {
            const float light[]={0,0,add/255,0,0,0,primary/255,0};
            assert(SUCCEEDED(dev->SetVertexShaderConstantF(41,light,2)));
            DWORD c=D3DCOLOR_XRGB(b,b,b);
            Vertex quad[]={{-1,1,0,c,0,0},{1,1,0,c,0,0},{-1,-1,0,c,0,0},{1,-1,0,c,0,0}};
            assert(SUCCEEDED(dev->ColorFill(back,nullptr,0)));
            assert(SUCCEEDED(dev->BeginScene()));
            assert(shaders.Render(dev,m,reinterpret_cast<BYTE*>(quad),nullptr,[](BYTE* data,BYTE*) {
                assert(SUCCEEDED(dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,data,sizeof(Vertex))));
            }));
            assert(SUCCEEDED(dev->EndScene()));
            int result=expected;
            if(m.textured) result=expected*129/128;
            Check(Pixel(back,8,8),result);
            float restored[16];
            assert(SUCCEEDED(dev->GetVertexShaderConstantF(60,restored,4)));
            assert(!memcmp(restored,matrix,sizeof matrix));
        };
        sample(13*255/31,162,26,80);
        sample(13*255/31,79.5f,25.5f,45);
        sample(13*255/31,119,50,74);
        sample(255,79.5f,25.5f,91);
        sample(107,79.5f,25.5f,46); // Not on the expansion grid
        Texture* tex=nullptr;
        assert(SUCCEEDED(dev->CreateTexture(1,1,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&tex,nullptr)));
        D3DLOCKED_RECT pixel{};
        assert(SUCCEEDED(tex->LockRect(0,&pixel,nullptr,0)));
        *static_cast<DWORD*>(pixel.pBits)=D3DCOLOR_XRGB(129,129,129);
        tex->UnlockRect(0);
        dev->SetTexture(0,tex);
        m.textured=true;
        sample(13*255/31,162,26,80);
        sample(13*255/31,119,50,74);
        dev->SetTexture(0,nullptr);
        Release(tex);
    }
    for(bool neutral:{true,false}) for(UINT reg:{9u,10u,11u}) {
        float input[]={0.1f,0.2f,0.3f,0.4f},out[4];
        assert(SUCCEEDED(CPostEffects::SetColourCorrection(dev,reg,input,1,neutral)));
        assert(SUCCEEDED(dev->GetPixelShaderConstantF(reg,out,1)));
        for(int i=0;i<4;i++)
            assert(out[i]==(neutral && reg!=9 && i!=3 ? float(reg==10) : input[i]));
    }
    printf("\n");
    Reset();
}
#include "CheckTransparency.h"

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
            const int first=(194*alpha+30*(255-alpha)+127)/255;
            Check(Pixel(back,8,8),first,1);
            // A second pane in front of the first. Both the straight and
            // premultiplied paths must attenuate the background exactly once.
            for(auto& v:quad) v.color=D3DCOLOR_ARGB(76,140,120,60);
            mat[11]=76;
            assert(SUCCEEDED(dev->BeginScene()));
            assert(SUCCEEDED(dev->SetPixelShader(pipeline.VehicleShader(mat))));
            assert(SUCCEEDED(dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,quad,sizeof(Vertex))));
            assert(SUCCEEDED(dev->EndScene()));
            Check(Pixel(back,8,8),(60*76+first*179+127)/255,2);
        }
    }
    dev->SetTexture(0,nullptr);
    Release(tex);
    printf("\n");
    Reset();
}
void CheckReflections() {
    assert(pipeline.Open(dev));
    Surface* scene=nullptr;
    assert(SUCCEEDED(dev->CreateRenderTarget(1024,512,D3DFMT_A8R8G8B8,
                                            D3DMULTISAMPLE_NONE,0,FALSE,&scene,nullptr)));
    // Single-pixel alternating bars should become neutral grey.
    assert(SUCCEEDED(dev->ColorFill(scene,nullptr,0xff000000)));
    for(int x=0;x<1024;x+=2) {
        RECT stripe{x,0,x+1,512};
        assert(SUCCEEDED(dev->ColorFill(scene,&stripe,0xffffffff)));
    }
    assert(pipeline.buffer.CopyFrame(dev,scene));
    Check(Pixel(pipeline.buffer.color.surface,64,64),128,1);
    Release(scene);
    for(int size:{128,256,512,1024}) {
        assert(pipeline.Open(dev));
        auto& buffer=pipeline.buffer;
        assert(buffer.BeginUpdate(dev,size,D3DCOLOR_XRGB(12,34,56)));
        D3DVIEWPORT9 vp{};
        assert(SUCCEEDED(dev->GetViewport(&vp)) && vp.Width==UINT(size) && vp.Height==UINT(size));
        buffer.EndUpdate(dev);
        assert(SUCCEEDED(dev->GetViewport(&vp)) && vp.Width==w && vp.Height==h);
        assert(Pixel(buffer.color.surface,size-1,size-1)==56);
        // A split frame catches cropping or the wrong source.
        assert(SUCCEEDED(dev->ColorFill(back,nullptr,D3DCOLOR_XRGB(11,21,31))));
        RECT right={LONG(w/2),0,LONG(w),LONG(h)};
        assert(SUCCEEDED(dev->ColorFill(back,&right,D3DCOLOR_XRGB(41,51,61))));
        assert(buffer.CopyFrame(dev,back));
        assert(buffer.BeginUpdate(dev,128,0,true));
        buffer.EndUpdate(dev);
        assert(Pixel(buffer.color.surface,32,64)==31);
        assert(Pixel(buffer.color.surface,96,64)==61);
        assert(buffer.BeginUpdate(dev,size,0));
        buffer.EndUpdate(dev);
        assert(buffer.width==size);
        Surface* current=nullptr;
        assert(SUCCEEDED(dev->GetRenderTarget(0,&current)) && current==back);
        Release(current);
        Reset();
        assert(!buffer.color.tex && !buffer.depth);
        assert(!buffer.downsample[0] && !buffer.downsample[1]);
    }
}
void CheckOutputSelection() {
    const char* names[]={"FED_PSP","FED_PS2","FED_PC"};
    int8_t native=1;
    CCFOSelect option{};
    option.value=&native;
    option.texts=names;
    option.count=3;
    option.change=[](int8_t,int8_t){};
    assert(!SelectedForOutput());
    yCbCrCorrection=true;
    assert(SelectedForOutput());
    yCbCrCorrection=false;
    assert(!SelectedForOutput());
    yCbCrCorrection=true;
    assert(visualStyle.Attach(option,true,ChangeVisualStyle));
    visualStyle.Change(3);
    Field<BYTE>(game,BrightnessHooks::FadeAlpha)=0;
    // The first dynamic mesh captures the background. The second must
    // not feed its predecessor back into the same frame's reflection.
    const bool wasEnabled=enabled;
    enabled=true;
    Field<Device*>(game,0x2561368)=dev;
    Field<int>(game,0xcaf9f0)=1;
    pipeline.BeginScene();
    assert(pipeline.capturePending && !pipeline.valid);
    assert(SUCCEEDED(dev->ColorFill(back,nullptr,0xff234567)));
    assert(SUCCEEDED(dev->BeginScene()));
    pipeline.CaptureEnvironment();
    assert(pipeline.valid && !pipeline.capturePending);
    assert(SUCCEEDED(dev->EndScene()));
    assert(SUCCEEDED(dev->ColorFill(back,nullptr,0xff6789ab)));
    pipeline.CaptureEnvironment();
    assert(Pixel(pipeline.buffer.color.surface,64,64)==0x67);
    pipeline.BeginScene();
    assert(!pipeline.valid);
    pipeline.CaptureEnvironment();
    assert(Pixel(pipeline.buffer.color.surface,64,64)==0xab);
    pipeline.BeginScene();
    pipeline.RenderEnvTex();
    assert(!pipeline.valid && !pipeline.capturePending);
    enabled=false;
    pipeline.BeginScene();
    assert(!pipeline.capturePending);
    Field<Device*>(game,0x2561368)=nullptr;
    Field<int>(game,0xcaf9f0)=0;
    enabled=wasEnabled;
    Reset();
    puts("Scene reflection capture order and frame invalidation OK");
    const auto previousBrightness=brightness;
    for(int level=CBrightness::Minimum;level<=CBrightness::Maximum;level+=CBrightness::Step) {
        brightness=CBrightness(level);
        Field<BYTE>(game,0x19b5f34)=1;
        assert(!BrightnessHooks::DrawFade());
        assert(!SelectedForOutput());
        Field<BYTE>(game,0x19b5f34)=0;
        assert(SUCCEEDED(dev->ColorFill(back,nullptr,0xff36aa21)));
        assert(SelectedForOutput());
        assert(display.DrawFinalEffects(dev,CColourCorrection::Output::Corrected));
        const double y=.299*54+.587*170+.114*33;
        int c=0;
        for(int ch:{33,170,54}) Check(Pixel(back,0,0,c++),int(round(16+219*y/255+1.23*(ch-y))),1);
        assert(BrightnessHooks::DrawFade()==(level<256));
    }
    brightness=previousBrightness;
    puts("Frontend unchanged at all nine brightness settings OK");
    const bool previousWorld=pipeline.world, previousEnabled=enabled;
    for(int style:{3,1,3,0,2,3,1}) {
        visualStyle.Change(int8_t(style));
        for(bool on:{true,false}) for(bool world:{true,false}) {
            enabled=on;
            pipeline.world=world;
            Field<BYTE>(game,0x19b5f34)=1;
            assert(!SelectedForOutput());
            Field<BYTE>(game,0x19b5f34)=0;
            assert(SelectedForOutput());
            yCbCrCorrection=false;
            assert(!SelectedForOutput());
            yCbCrCorrection=true;
        }
    }
    pipeline.world=previousWorld;
    enabled=previousEnabled;
    visualStyle=CVisualStyle{};
    yCbCrCorrection=0;
}
void CheckMultisampling(IDirect3D9* api) {
    for(auto mode:{D3DMULTISAMPLE_2_SAMPLES,D3DMULTISAMPLE_4_SAMPLES}) {
        if(FAILED(api->CheckDeviceMultiSampleType(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,
                D3DFMT_X8R8G8B8,TRUE,mode,nullptr))) {
            printf("MSAA %d unavailable\n",int(mode));
            continue;
        }
        Reset(mode);
        assert(SUCCEEDED(dev->ColorFill(back,nullptr,0xffffffff)));
        assert(pipeline.Open(dev));
        assert(pipeline.buffer.CopyFrame(dev,back));
        assert(Pixel(pipeline.buffer.color.surface,32,64)==255);
        assert(display.DrawFinalEffects(dev,CColourCorrection::Output::Native));
        assert(display.DrawFinalEffects(dev,CColourCorrection::Output::Corrected));
        Raster resolved;
        assert(resolved.Create(dev,w,h,D3DFMT_X8R8G8B8));
        assert(SUCCEEDED(dev->StretchRect(back,nullptr,resolved.surface,nullptr,D3DTEXF_NONE)));
        Check(Pixel(resolved.surface,123,60),235);
        resolved.Close();
        printf(" MSAA %d OK\n",int(mode));
    }
    Reset();
}
void CheckDisplay() {
    using Output=CColourCorrection::Output;
    assert(!display.DrawFinalEffects(nullptr,Output::Corrected));
    for(auto colour:{0xff000000u,0xffffffffu,0xff36aa21u,0xffa09b87u,0xff808080u,0xffff0000u,0xff00ffffu}) {
        assert(SUCCEEDED(dev->ColorFill(back,nullptr,colour)));
        assert(display.DrawFinalEffects(dev,Output::Native));
        Check(Pixel(back),colour&255);
        const int r=(colour>>16)&255,g=(colour>>8)&255,b=colour&255;
        const double y=.299*r+.587*g+.114*b;
        const double cb=(b-y)/1.772, cr=(r-y)/1.402;
        assert(display.DrawFinalEffects(dev,Output::Native));
        Check(Pixel(back,0,0,0),b);
        Check(Pixel(back,0,0,1),g);
        Check(Pixel(back,0,0,2),r);
        assert(SUCCEEDED(dev->SetRenderState(D3DRS_COLORWRITEENABLE,15)));
        assert(display.DrawFinalEffects(dev,Output::Corrected));
        DWORD mask=0;
        assert(SUCCEEDED(dev->GetRenderState(D3DRS_COLORWRITEENABLE,&mask)) && mask==15);
        int c=0;
        for(double delta:{1.772*cb,-.344136*cb-.714136*cr,1.402*cr})
            Check(Pixel(back,0,0,c++),int(fmin(255.,fmax(0.,round(16+219*y/255+1.23*delta)))),1);
    }
    Reset();
    CRadar::Vertex tiles[4]{};
    for(auto& v:tiles) v.colour=0xff36aa21;
    static bool blending=false;
    auto state=[](int id,uintptr_t value){ assert(id==12); blending=value!=0;return 1; };
    auto draw=[](int type,CRadar::Vertex* v,int count){
        assert(type==5 && count==4);
        for(int i=0;i<count;i++)assert(v[i].colour==(blending ? 0xd136aa21u : 0xff36aa21u));
        return 1;
    };
    for(bool selected:{false,true,false}) {
        assert(CRadar::DrawRadarSection(tiles,4,selected,state,draw)==1);
        assert(!blending && tiles[0].colour==0xff36aa21u);
    }
}

int main() {
    GetFullPathNameA("build\\test-render.log",MAX_PATH,files.log_path,nullptr);
    std::vector<BYTE> memory(0x2609000);
    game=memory.data();
    CheckInterior();
    std::fill(memory.begin(),memory.end(),0);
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
    CheckOutputSelection();
    CheckMultisampling(api);
    CheckDisplay();
    CheckPedLighting();
    CheckBuildings();
    CheckVehicleAlpha();
    CheckTransparency();
    CheckReflections();
    assert(pipeline.Open(dev));
    enabled=true; bloom=true; intensity=1; renderPasses=2;
    printf("SkyGfx glow and style transitions");
    // 06:00, weather 4. Use a narrow highlight to measure the halo outside its source.
    Field<int>(game,0x252e510)=115;
    Field<int>(game,0x252e50c)=38;
    filterPasses=4;
    assert(selectedRadiosity==RadiosityMode::SkyGfx);
    Frame(0,1,100);
    int halo=Pixel(back,99,64);
    assert(halo>0 && Pixel(back,70,64)==0);
    Frame(0,1,100,false); Check(Pixel(back,99,64),halo);
    bloom=false;
    Frame(0,1,100); Check(Pixel(back,99,64),0);
    bloom=true;
    selectedRadiosity=RadiosityMode::GS;
    Frame(0,1,100);
    const int gsHalo=Pixel(back,99,64);
    assert(gsHalo>0 && Pixel(back,70,64)==0);
    Frame(0,1,100,false); Check(Pixel(back,99,64),halo);
    Frame(0,1,100);
    Check(Pixel(back,99,64),gsHalo);
    Field<int>(game,0x252e510)=101;
    Field<int>(game,0x252e50c)=32;
    filterPasses=0;
    printf("\nthreshold and additive passes (actual/expected)");
    Frame(40); Check(Pixel(back),40); Check(Pixel(post.blur[0].surface),0);
    Frame(120); Check(Pixel(post.blur[0].surface),70); Check(Pixel(back),190,1);
    // A flat field exercises four forward and three return spans per pass,
    // with integer modulation before each addition.
    Field<int>(game,0x252e510)=126;
    Field<int>(game,0x252e50c)=44;
    for(int grey:{61,62,63,122,139,180,215,255}) {
        int filtered=std::max(0,grey-62);
        for(filterPasses=1;filterPasses<=4;filterPasses++) {
            Frame(grey);
            filtered=std::min(255,7*((filtered*19)/128));
            Check(Pixel(post.blur[filterPasses&1].surface,128,64),filtered);
            Check(Pixel(back),std::min(255,grey+filtered*176/128),1);
        }
    }
    filterPasses=1;
    Frame(0,1,100);
    Check(Pixel(back,99,64),((255-62)*19/128)*176/128,1);
    // The first return span fetches x+1 at the left, x in the middle
    // and x-1 at the right. The second also fetches x+1 on the right.
    const int contribution=(255-62)*19/128;
    Check(Pixel(post.blur[1].surface,100,64),5*contribution);
    Frame(0,1,24);
    Check(Pixel(post.blur[1].surface,23,64),2*contribution);
    Frame(0,1,224);
    Check(Pixel(post.blur[1].surface,223,64),2*contribution);
    Check(Pixel(post.blur[1].surface,225,64),2*contribution);
    Frame(0,1,100);
    assert(Pixel(back,70,64)==0 && Pixel(back,100,64)==255);
    filterPasses=4;
    renderPasses=1;
    Frame(112); int single=Pixel(back);
    renderPasses=2;
    Frame(112); Check(Pixel(back),112+2*(single-112),1);
    renderPasses=0;
    Frame(180); Check(Pixel(back),180);
    renderPasses=2;
    Field<int>(game,0x252e50c)=0;
    Frame(180); Check(Pixel(back),180);
    printf("\ncolour and integer timecycle getters");
    bloom=false; colour=true;
    Field<float>(game,0x252e544)=128;
    // White is 127/128 during the copy. The tint has seven useful bits.
    Frame(100); Check(Pixel(back),149);
    Field<float>(game,0x252e544)=129;
    enabled=false;
    Frame(100); Check(Pixel(back),149);
    enabled=true;
    colour=false; trails=true;
    w=640; h=448; Reset();
    Field<float>(game,0x252e564)=100;
    Field<float>(game,0x252e568)=2.f;
    Frame(0,1,100);
    int edge=Pixel(back,102,64);
    assert(edge>0 && Pixel(back,104,64)==0);
    Field<float>(game,0x252e564)=38.99f;
    Frame(0,1,100);
    assert(Pixel(back,102,64)>0 && Pixel(back,102,64)<edge);
    w=1280; h=896; Reset();
    Frame(0,1,200);
    assert(Pixel(back,204,128)>0 && Pixel(back,209,128)==0);
    w=256; h=128; Reset();
    Field<float>(game,0x252e564)=0;
    history=32.f/255;
    printf("\nhistory at simulated 30/60/120 fps, native override, style switch and reset");
    for(unsigned fps:{30,60,120}) {
        post.last=0; Frame(255); Check(Pixel(back),255);
        post.last=GetTickCount64()-1000/fps;
        Frame(0); Check(Pixel(back),31);
    }
    post.last=0; history=33.f/255;
    Frame(255); Frame(0); Check(Pixel(back),31);
    history=32.f/255;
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
