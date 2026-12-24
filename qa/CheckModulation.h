#pragma once

// The 256 x 128 target holds the complete byte product table. The green
// channel tests vertices 128..255 while the blue channel tests 0..127.
void CheckModulation(const CBuildingPipeline& shaders) {
    assert(w==256 && h==128);
    const float light[]={0,0,0,0,1,1,1,0};
    assert(SUCCEEDED(dev->SetVertexShaderConstantF(41,light,2)));
    Texture* ramp=nullptr;
    assert(SUCCEEDED(dev->CreateTexture(w,1,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&ramp,nullptr)));
    D3DLOCKED_RECT lock{};
    assert(SUCCEEDED(ramp->LockRect(0,&lock,nullptr,0)));
    for(UINT x=0;x<w;x++) static_cast<DWORD*>(lock.pBits)[x]=D3DCOLOR_XRGB(x,x,x);
    ramp->UnlockRect(0);
    assert(SUCCEEDED(dev->SetTexture(0,ramp)));
    struct Vertex { float x,y,z; DWORD color; float u,v; };
    std::vector<Vertex> rows;
    for(UINT y=0;y<h;y++) {
        const DWORD c=D3DCOLOR_XRGB(128,y+128,y);
        const float top=1.f-2.f*y/h,bottom=top-2.f/h;
        const Vertex a{-1,top,0,c,.5f/w,0},b{1,top,0,c,1+.5f/w,0};
        const Vertex d{-1,bottom,0,c,.5f/w,0},e{1,bottom,0,c,1+.5f/w,0};
        rows.insert(rows.end(),{a,b,d,b,e,d});
    }
    Surface* result=nullptr;
    assert(SUCCEEDED(dev->CreateOffscreenPlainSurface(w,h,D3DFMT_X8R8G8B8,D3DPOOL_SYSTEMMEM,&result,nullptr)));
    unsigned errors=0;
    for(bool reference:{false,true}) for(bool textured:{false,true}) {
        CBuildingPipeline::Material m{reference,false,true,textured,true,{255,255,255,255},{1,0,0,0,0,1,0,0}};
        assert(SUCCEEDED(dev->ColorFill(back,nullptr,0)));
        assert(SUCCEEDED(dev->BeginScene()));
        assert(shaders.Render(dev,m,reinterpret_cast<BYTE*>(rows.data()),nullptr,[](BYTE* data,BYTE*) {
            assert(SUCCEEDED(dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST,h*2,data,sizeof(Vertex))));
        }));
        assert(SUCCEEDED(dev->EndScene()));
        assert(SUCCEEDED(dev->GetRenderTargetData(back,result)));
        assert(SUCCEEDED(result->LockRect(&lock,nullptr,D3DLOCK_READONLY)));
        unsigned bad=0;
        for(UINT y=0;y<h;y++) for(UINT x=0;x<w;x++) {
            auto p=static_cast<BYTE*>(lock.pBits)+y*lock.Pitch+4*x;
            for(UINT k=0;k<2;k++) {
                UINT vertex=y+128*k;
                UINT expected=textured ? std::min(255u,vertex*x/128u) : vertex;
                bad+=p[k]!=expected;
            }
        }
        result->UnlockRect();
        printf("modulate reference=%d textured=%d mismatches=%u/65536\n",reference,textured,bad);
        errors+=bad;
    }
    fflush(stdout);
    Release(result);
    dev->SetTexture(0,nullptr);
    Release(ramp);
    assert(!errors);
}
