#pragma once

// Exercise the production policy with a minimal librw state cache. The actual
// alpha comparison, blending, rejection and depth probe run on D3D9.
void CheckTransparency() {
    using namespace Transparency;
    struct Cache {
        int values[25]{};
        bool blended=true;
        bool Blended() const { return blended; }
        int Get(State key) const { return values[key]; }
        void Set(State key,int value) { values[key]=value; }
    } rw;
    rw.Set(AlphaReference,3);
    rw.Set(AlphaFunction,GreaterEqual);
    rw.Set(DualReference,128);
    Surface* depth=nullptr;
    assert(SUCCEEDED(dev->CreateDepthStencilSurface(w,h,D3DFMT_D16,D3DMULTISAMPLE_NONE,0,
                                                   TRUE,&depth,nullptr)));
    assert(SUCCEEDED(dev->SetDepthStencilSurface(depth)));
    assert(pipeline.Open(dev));
    const CBuildingPipeline shaders{pipeline.building,pipeline.prelit,pipeline.base,pipeline.modulate};
    struct Vertex { float x,y,z; DWORD color; float u,v; };
    const float identity[]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    const float constants[]={1,1,1,1, 1,0,0,0, 0,0,0,1};
    const float light[]={0,0,0,0,1,1,1,0};
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(0,identity,4)));
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(12,constants,3)));
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(41,light,2)));
    dev->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    dev->SetRenderState(D3DRS_ZENABLE,TRUE);
    dev->SetRenderState(D3DRS_ZFUNC,D3DCMP_LESSEQUAL);
    dev->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);
    dev->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
    dev->SetRenderState(D3DRS_ALPHATESTENABLE,TRUE);
    dev->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
    assert(SUCCEEDED(dev->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1)));
    Texture* tex=nullptr;
    assert(SUCCEEDED(dev->CreateTexture(1,1,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&tex,nullptr)));
    dev->SetTexture(0,tex);
    auto layer=[&](Pass pass,int alpha,float z,DWORD rgb,int vertex=255,int material=255,bool calibrated=true) {
        D3DLOCKED_RECT pixel{};
        assert(SUCCEEDED(tex->LockRect(0,&pixel,nullptr,0)));
        *static_cast<DWORD*>(pixel.pBits)=D3DCOLOR_ARGB(alpha,255,255,255);
        tex->UnlockRect(0);
        const DWORD c=rgb|(DWORD(vertex)<<24);
        Vertex quad[]={{-1,1,z,c,0,0},{1,1,z,c,0,0},{-1,-1,z,c,0,0},{1,-1,z,c,0,0}};
        CBuildingPipeline::Material m{true,true,true,true,calibrated,{255,255,255,BYTE(material)},{1,0,0,0,0,1,0,0}};
        auto emit=[&](int ref,D3DCMPFUNC test,bool write) {
            dev->SetRenderState(D3DRS_ALPHAFUNC,test);
            dev->SetRenderState(D3DRS_ALPHAREF,ref);
            dev->SetRenderState(D3DRS_ZWRITEENABLE,write);
            assert(shaders.Render(dev,m,reinterpret_cast<BYTE*>(quad),nullptr,[](BYTE* data,BYTE*) {
                assert(SUCCEEDED(dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,data,sizeof(Vertex))));
            }));
        };
        Cache before=rw;
        int submissions=0;
        Draw(pass,rw,[&] {
            ++submissions;
            if(rw.Get(DualPass)) {
                emit(rw.Get(DualReference),D3DCMP_GREATEREQUAL,true);
                emit(rw.Get(DualReference),D3DCMP_LESS,false);
            } else {
                assert(rw.Get(AlphaFunction)==GreaterEqual);
                emit(rw.Get(AlphaReference),D3DCMP_GREATEREQUAL,true);
            }
        });
        assert(submissions==1 && !memcmp(before.values,rw.values,sizeof rw.values));
    };
    auto clear=[] {
        dev->SetRenderState(D3DRS_ZWRITEENABLE,TRUE);
        assert(SUCCEEDED(dev->Clear(0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0,1,0)));
        assert(SUCCEEDED(dev->BeginScene()));
    };
    for(int dual:{0,1}) {
        rw.Set(DualPass,dual);
        for(auto p:{Pass::Normal,Pass::Tree,Pass::TreeDual,Pass::Transparent,Pass::Material}) {
            const int edge=p==Pass::Normal ? 16 : p==Pass::Tree ? 18 : p==Pass::TreeDual ? 128 : p==Pass::Material ? 239 : 240;
            for(int a:{0,edge-1,edge,edge+1,255}) {
                clear();
                layer(p,a,.25f,0xff);
                assert(SUCCEEDED(dev->EndScene()));
                assert(abs(Pixel(back,8,8)-(a>=edge || (p!=Pass::Normal && p!=Pass::Tree) ? a : 0))<=1);
                assert(SUCCEEDED(dev->BeginScene()));
                layer(Pass::Normal,255,.75f,0xff00);
                assert(SUCCEEDED(dev->EndScene()));
                assert(Pixel(back,8,8,1)==(a>=edge ? 0 : 255));
            }
        }
    }
    // A fading mesh inherits ONE on entry. A zero-alpha fragment must
    // leave the green background intact, even in the colour-only pass.
    rw.Set(SrcBlend,D3DBLEND_ONE);
    rw.Set(DestBlend,D3DBLEND_INVSRCALPHA);
    for(int a:{0,1,32,128,239,254,255}) {
        clear();
        layer(Pass::Normal,255,.75f,0xff00);
        DrawFadingMesh(rw,true,BYTE(a),[&] {
            dev->SetRenderState(D3DRS_SRCBLEND,rw.Get(SrcBlend));
            layer(Pass::Transparent,255,.25f,0xff,255,a);
        });
        assert(rw.Get(SrcBlend)==D3DBLEND_ONE);
        dev->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);
        assert(SUCCEEDED(dev->EndScene()));
        assert(Pixel(back,8,8)==a && Pixel(back,8,8,1)==255-a);
    }
    DrawFadingMesh(rw,false,64,[&]{ assert(rw.Get(SrcBlend)==D3DBLEND_ONE); });
    rw.Set(DestBlend,D3DBLEND_ONE);
    DrawFadingMesh(rw,true,64,[&]{ assert(rw.Get(SrcBlend)==D3DBLEND_ONE); });
    // A blue layer over green tests both signs of (src - dst). Each
    // fragment must blend exactly once, including equality at the split.
    int maxBlendError=0;
    for(int a=0;a<=255;++a) {
        clear();
        layer(Pass::Normal,255,.75f,0xff00);
        layer(Pass::TreeDual,255,.25f,0xff,255,a);
        assert(SUCCEEDED(dev->EndScene()));
        const int blue=Pixel(back,8,8),green=Pixel(back,8,8,1);
        assert(blue==a && green==255-a);
        // 0x39E7F0 packs material alpha. GS negative products round down.
        const int gsAlpha=(a+1)>>1;
        const int gsBlue=255*gsAlpha/128;
        const int gsGreen=255-(255*gsAlpha+127)/128;
        maxBlendError=std::max({maxBlendError,abs(blue-gsBlue),abs(green-gsGreen)});
    }
    printf("D3D9 blend sweep: 256 material values, maximum GS byte difference %d.\n",maxBlendError);
    assert(maxBlendError<=1);
    // Submit a front fringe before the solid leaf behind it. The low-alpha
    // edge must not block the rear leaf when the viewer split is selected.
    for(auto pass:{Pass::Tree,Pass::TreeDual}) {
        clear();
        layer(pass,64,.25f,0xff);
        layer(pass,255,.75f,0xff00);
        assert(SUCCEEDED(dev->EndScene()));
        assert(Pixel(back,8,8,1)==(pass==Pass::TreeDual ? 255 : 0));
    }
    clear();
    layer(Pass::Tree,128,.25f,0xff,128,128);
    assert(SUCCEEDED(dev->EndScene()));
    assert(abs(Pixel(back,8,8)-32)<=1);
    clear();
    layer(Pass::Native,128,.25f,0xff,255,255,false);
    assert(SUCCEEDED(dev->EndScene()));
    assert(Pixel(back,8,8)==255);
    dev->SetTexture(0,nullptr);
    dev->SetDepthStencilSurface(nullptr);
    Release(tex);
    Release(depth);
    Reset();
    puts("Alpha comparisons, texture x vertex x material, cache and depth probes passed.");
}
