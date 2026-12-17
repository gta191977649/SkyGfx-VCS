// x64 librw in both supported executables. Use the engine's own upload,
// texture binding and dual-pass draw paths so its state cache stays valid.
template<class T> T& Field(BYTE* base,size_t offset) {
    return *reinterpret_cast<T*>(base+offset);
}
template<class R=void,class... Args> R Call(size_t thunk,Args... args) {
    return reinterpret_cast<R(*)(Args...)>(game+thunk)(args...);
}
bool FullPipeline() { return enabled && Read<int>(0xcaf9f0)==1; }

// librw owns the reflection camera. Redirect its draw calls only between
// BeginUpdate and EndUpdate, leaving the raster and state cache untouched.
struct CReflectionBuffer {
    Raster color;
    Surface *depth=nullptr,*oldColor=nullptr,*oldDepth=nullptr;
    D3DVIEWPORT9 viewport{};
    bool failed=false;
    void Close() {
        color.Close();
        Release(depth);
        failed=false;
    }
    bool Open(Device* d,int size) {
        if(failed || depth) return depth!=nullptr;
        if(color.Create(d,size,size,D3DFMT_A8R8G8B8)) {
            for(auto format:{D3DFMT_D24S8,D3DFMT_D16})
                if(SUCCEEDED(d->CreateDepthStencilSurface(size,size,format,D3DMULTISAMPLE_NONE,
                                                        0,TRUE,&depth,nullptr))) return true;
        }
        Close();
        failed=true;
        Log("Reflection buffer unavailable. Using native camera resolution.");
        return false;
    }
    void EndUpdate(Device* d) {
        d->SetDepthStencilSurface(nullptr);
        d->SetRenderTarget(0,oldColor);
        d->SetDepthStencilSurface(oldDepth);
        d->SetViewport(&viewport);
        Release(oldColor);
        Release(oldDepth);
    }
    bool BeginUpdate(Device* d,int size,D3DCOLOR sky) {
        if(!Open(d,size) || FAILED(d->GetViewport(&viewport)) ||
           FAILED(d->GetRenderTarget(0,&oldColor))) return false;
        HRESULT hr=d->GetDepthStencilSurface(&oldDepth);
        if(FAILED(hr) && hr!=D3DERR_NOTFOUND) {
            Release(oldColor);
            return false;
        }
        if(SUCCEEDED(d->SetDepthStencilSurface(nullptr)) &&
           SUCCEEDED(d->SetRenderTarget(0,color.surface)) &&
           SUCCEEDED(d->SetDepthStencilSurface(depth)) &&
           SUCCEEDED(d->Clear(0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,sky,1,0))) return true;
        EndUpdate(d);
        return false;
    }
};

struct CRenderer {
    CReflectionBuffer buffer;
    bool useReferenceMaterials=true;
    int mapSize=256;
    bool redirected=false;
    bool world=true,vehicle=true,environment=true,reflecting=false,valid=false;
    float envMult=.4f;
    Device* device=nullptr;
    IDirect3DVertexShader9 *building=nullptr,*car=nullptr;
    IDirect3DVertexShader9 *diffuse=nullptr,*prelit=nullptr;
    Shader *modulate=nullptr;
    Shader *base=nullptr,*paint=nullptr,*premultiplied=nullptr,*reflection=nullptr;
    unsigned buildings=0,cars=0,reflections=0,maps=0,matFX=0;
    bool failed=false;
    void Close() {
        buffer.Close();
        redirected=false;
        Release(diffuse); Release(prelit); Release(modulate);
        Release(building); Release(car); Release(base); Release(paint); Release(reflection);
        Release(premultiplied);
        device=nullptr;
        valid=failed=false;
    }
    bool Open(Device* d) {
        if(!d) return false;
        if(device==d) return !failed;
        Close();
        device=d;
        failed=FAILED(d->CreateVertexShader(WorldVS,&building)) ||
               FAILED(d->CreateVertexShader(VehicleVS,&car)) ||
               FAILED(d->CreateVertexShader(DiffuseVS,&diffuse)) ||
               FAILED(d->CreateVertexShader(BuildingVS,&prelit)) ||
               FAILED(d->CreatePixelShader(BuildingPS,&modulate)) ||
               FAILED(d->CreatePixelShader(WorldPS,&base)) ||
               FAILED(d->CreatePixelShader(VehiclePS,&paint)) ||
               FAILED(d->CreatePixelShader(VehiclePremultipliedPS,&premultiplied)) ||
               FAILED(d->CreatePixelShader(ReflectionPS,&reflection));
        if(failed) Log("Material shaders unavailable. Using native materials.");
        return !failed;
    }
    static void Draw(BYTE* header,BYTE* mesh) { Call(0x3aaa7b,header,mesh); }

    Shader* VehicleShader(BYTE* mat) {
        // The host enables blending inside Draw. Its factors are already set
        // here. Untextured glass supplies straight material RGB and alpha.
        if(mat[11]==255 || Field<void*>(mat,0)) return paint;
        DWORD src=0,dst=0;
        if(SUCCEEDED(device->GetRenderState(D3DRS_SRCBLEND,&src)) && src==D3DBLEND_ONE &&
           SUCCEEDED(device->GetRenderState(D3DRS_DESTBLEND,&dst)) && dst==D3DBLEND_INVSRCALPHA)
            return premultiplied;
        return paint;
    }

    // The native vehicle callback binds the reflection texture to s1. Use
    // only the MatFX environment coefficient, never Neo specular strength.
    float GetEnvMapCoefficient(BYTE* material) {
        auto data=Call<BYTE*>(0x3b2280,material);
        if(data && Call<int>(0x3aaa35,data,2)>=0) {
            ++matFX;
            return Call<float>(0x3aad37,data);
        }
        return 0;
    }
    void SetTextureMatrix(BYTE* mat,float* uv) {
        uv[0]=uv[5]=1;
        auto data=Call<BYTE*>(0x3b2280,mat);
        if(!data || Field<unsigned>(data,0x50)!=5) return;
        int slot=Call<int>(0x3aaa35,data,5); // rw::MatFX::UVTRANSFORM
        if(slot<0) return;
        auto matrix=Field<float*>(data,slot*0x28+8);
        if(matrix) for(int i=0;i<4;i++) {
            uv[i]=matrix[4*i];
            uv[4+i]=matrix[4*i+1];
        }
    }
    void DrawReflection(BYTE* header,BYTE* mesh,float coeff,bool reference) {
        bool chrome=reference && Read<BYTE>(0x2558439);
        if(!chrome && (!(coeff>0) || !std::isfinite(coeff))) return;
        float alpha=reference ? (chrome ? 1.f : coeff*.5f)
                              : int(std::min(255.f,coeff*envMult*128))/255.f;
        if(!alpha) return;
        auto d=device;
        IDirect3DBaseTexture9* previous=nullptr;
        if(reference && redirected) {
            if(FAILED(d->GetTexture(1,&previous))) return;
            if(FAILED(d->SetTexture(1,buffer.color.tex))) { Release(previous); return; }
        }
        DWORD old[6]{};
        constexpr D3DRENDERSTATETYPE states[]={D3DRS_ZWRITEENABLE,D3DRS_ALPHABLENDENABLE,
            D3DRS_SRCBLEND,D3DRS_DESTBLEND,D3DRS_ALPHATESTENABLE,D3DRS_FOGENABLE};
        for(int i=0;i<6;i++) d->GetRenderState(states[i],&old[i]);
        d->SetRenderState(D3DRS_ZWRITEENABLE,FALSE);
        d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
        d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);
        d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
        d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);
        if(reference) d->SetRenderState(D3DRS_FOGENABLE,FALSE);
        float factor[4]={1,1,1,alpha};
        d->SetPixelShaderConstantF(4,factor,1);
        d->SetPixelShader(reflection);
        // This pass must not run the base material's alpha split again.
        HRESULT hr=d->DrawIndexedPrimitive(Field<D3DPRIMITIVETYPE>(header,0x18),
            Field<int>(mesh,0x20),0,Field<UINT>(mesh,0x24),
            Field<UINT>(mesh,0x28),Field<UINT>(mesh,0x2c));
        if(SUCCEEDED(hr)) ++reflections;
        for(int i=0;i<6;i++) d->SetRenderState(states[i],old[i]);
        if(reference && redirected) {
            d->SetTexture(1,previous);
            Release(previous);
        }
    }
    // Run the environment pass after all base meshes of this atomic.
    void EnvMapPass(BYTE* atomic,BYTE* header,BYTE* mesh) {
        auto first=Field<BYTE*>(header,0x68);
        auto count=Field<unsigned>(header,8);
        if(!count || mesh!=first+size_t(count-1)*0x30) return;
        // Both builds use this CVisibilityPlugins::GetAtomicId thunk in
        // their vehicle callbacks. Let librw locate the atomic extension.
        if(Call<unsigned>(0x3a6d9a,atomic)&0x6000) return;
        for(unsigned i=0;i<count;i++,first+=0x30) {
            auto mat=Field<BYTE*>(first,8);
            if(Call<int>(0x3a3677,mat)==2)
                DrawReflection(header,first,GetEnvMapCoefficient(mat),true);
        }
    }
    void Render(BYTE* frame,bool isCar) {
        // Both debug builds spill the atomic and instance header at the
        // same offsets relative to the original callback's frame pointer.
        size_t args=isCar ? 0x210 : 0x280;
        auto header=Field<BYTE*>(frame,args+8);
        auto mesh=Field<BYTE*>(frame,isCar?0xa8:0x68);
        if(!FullPipeline() || !(isCar?vehicle:world) ||
           !Open(Read<Device*>(0x2561368))) return Draw(header,mesh);
        auto atomic=Field<BYTE*>(frame,args);
        auto geometry=Field<BYTE*>(atomic,0x28);
        unsigned flags=Field<unsigned>(geometry,0x10);
        auto mat=Field<BYTE*>(mesh,8);
        auto d=device;
        IDirect3DVertexShader9* vs=nullptr;
        Shader* ps=nullptr;
        const bool reference=useReferenceMaterials && (isCar || (flags&8));
        UINT registers=reference ? 4 : isCar ? 2 : 1;
        float saved[16]{},color[4]{};
        if(FAILED(d->GetVertexShader(&vs)) || FAILED(d->GetPixelShader(&ps)) ||
           FAILED(d->GetVertexShaderConstantF(60,saved,registers)) ||
           (isCar && FAILED(d->GetPixelShaderConstantF(4,color,1)))) {
            Release(vs); Release(ps);
            return Draw(header,mesh);
        }
        float params[16]={float(bool(flags&0x20)),float((flags&0x84) && Field<void*>(mat,0)),
                         float(bool(flags&8)),float(bool(Field<int>(mesh,16))),0,0,0,0};
        if(isCar) {
            auto cam=Read<BYTE*>(0x1b124c8);
            auto matrix=Call<float*>(0x3a561b,Field<BYTE*>(cam,8));
            float x=matrix[8],y=matrix[9],length=std::sqrt(x*x+y*y);
            params[4]=length>1.e-6f ? -y/length : 1.f;
            params[5]=length>1.e-6f ? x/length : 0.f;
            float factor[4]={1,1,1,1};
            if(reference) {
                for(int i=0;i<4;i++) params[8+i]=mat[8+i]/255.f;
            } else if(flags&0x40) for(int i=0;i<4;i++) factor[i]=mat[8+i]/255.f;
            d->SetPixelShaderConstantF(4,factor,1);
            ++cars;
        } else {
            if(reference) {
                for(int i=0;i<4;i++) params[4+i]=mat[8+i]/255.f;
                SetTextureMatrix(mat,params+8);
            }
            ++buildings;
        }
        d->SetVertexShaderConstantF(60,params,registers);
        d->SetVertexShader(isCar ? (reference?diffuse:car) : (reference?prelit:building));
        d->SetPixelShader(isCar ? VehicleShader(mat) : (reference?modulate:base));
        Draw(header,mesh);
        if(isCar && valid && environment && !reflecting && (flags&0x20)) {
            if(reference) EnvMapPass(atomic,header,mesh);
            else DrawReflection(header,mesh,GetEnvMapCoefficient(mat),false);
        }
        d->SetVertexShader(vs);
        d->SetPixelShader(ps);
        d->SetVertexShaderConstantF(60,saved,registers);
        if(isCar) d->SetPixelShaderConstantF(4,color,1);
        Release(vs); Release(ps);
    }
    void RenderEnvTex();
} pipeline;
void RenderBuilding(BYTE* frame) { pipeline.Render(frame,false); }
void RenderVehicle(BYTE* frame) { pipeline.Render(frame,true); }

void RenderReflectionScene(int size,bool reference) {
    // Clouds project through RsGlobal, unlike 3D geometry. Keep the main
    // screen dimensions and horizon intact for the following effects.
    auto& width=Field<int>(game,0x2549958);
    auto& height=Field<int>(game,0x254995c);
    int w=width,h=height;
    BYTE sky[0x44];
    memcpy(sky,game+0x1da6768,sizeof sky);
    width=height=size;
    if(reference && Read<BYTE>(0x2546e66)) // CWeather::LightningFlash
        Call(0x3b1259,255,255,255,255,255,255,255);
    else
        Call(0x3b1259,Read<int>(0x252e4bc),Read<int>(0x252e4c0),Read<int>(0x252e4c4),
            Read<int>(0x252e4c8),Read<int>(0x252e4cc),Read<int>(0x252e4d0),255);
    if(reference) Call(0x3a6f6b); // CClouds::RenderHorizon
    else Call(0x3adb63); // CClouds::Render
    width=w; height=h;
    memcpy(game+0x1da6768,sky,sizeof sky);
    Call(0x3b18e4,14,1);
    Call(0x3b18e4,12,1);
    Call(0x3b11cd,2);
    Call(0x3aa27e); // DeActivateDirectional
    Call(0x3ad285); // SetAmbientColours
    auto render=[](BYTE* e) {
        if(e && (e[0x60]&7)==1 && Field<void*>(e,0x58)) Call(0x3b1bf0,e);
    };
    int n=Read<int>(0x24f953c);
    for(int i=0;i<n;i++) render(Read<BYTE*>(0x24f9540+8*i));
    BYTE* head=game+0x2547750;
    for(auto link=Field<BYTE*>(head,0x30);link && link!=head;link=Field<BYTE*>(link,16))
        render(Field<BYTE*>(link,0));
}
void DrawEnvMapCoronas(float x,float y,int size) {
    auto tex=Read<BYTE*>(0x1da6b10);
    if(!tex || !Field<void*>(tex,0)) return;
    float turn=std::atan2(x,-y)/6.28318530718f;
    if(turn<0) turn+=1;
    float scale=size/128.f, left=(turn-1)*127*scale;
    CPostEffects::Vertex v[16];
    WORD indices[24];
    for(int i=0;i<4;i++) {
        float side=(i%2?89:38)*scale;
        CPostEffects::MakeQuad(v+i*4,side,side,0,0,0xffffffff,left,i%2?0:12);
        for(int j=0;j<4;j++) v[i*4+j].rhw=10;
        constexpr WORD order[]={0,1,3,0,3,2};
        for(int j=0;j<6;j++) indices[i*6+j]=WORD(i*4+order[j]);
        left+=side;
    }
    Call(0x3aab43,5,1); Call(0x3aab43,6,2); Call(0x3aab43,7,2);
    Call(0x3ac20e,0,Field<void*>(tex,0));
    Call(0x3a67d7,3,v,16,indices,24);
    Call(0x3aab43,6,5); Call(0x3aab43,7,6);
}
void CRenderer::RenderEnvTex() {
    if(reflecting) return;
    valid=false;
    if(!FullPipeline() || !vehicle || !Open(Read<Device*>(0x2561368))) {
        Call(0x3a70c4);
        return;
    }
    if(!environment) return;
    auto cam=Read<BYTE*>(0x1b124c8),env=Read<BYTE*>(0x1b5f7f0);
    if(!cam || !env || !Read<void*>(0x1b5f7f8)) return;
    auto raster=Field<BYTE*>(env,0x190);
    if(!raster) return;
    int size=Field<int>(raster,0x14);
    // The existing librw camera has its own depth buffer and 0.1/250
    // clipping planes. The game owns it across video-mode changes.
    auto frame=Field<BYTE*>(env,8);
    auto matrix=Call<float*>(0x3a561b,Field<BYTE*>(cam,8));
    float oldMatrix[16],oldView[2];
    memcpy(oldMatrix,frame+0x30,sizeof oldMatrix);
    memcpy(oldView,env+0x38,sizeof oldView);
    reflecting=true;
    Call(0x3aeed2,cam);
    Call(0x3ab87c,env,cam+0x38);
    Call(0x3ab1ec,frame,matrix,0);
    BYTE clear[]={Read<BYTE>(0x252e4bc),Read<BYTE>(0x252e4c0),Read<BYTE>(0x252e4c4),255};
    Call(0x3a7542,env,clear,3);
    Call(0x3af931,env);
    BYTE previous=game[0x1b5f7ec];
    game[0x1b5f7ec]=1;
    const bool reference=useReferenceMaterials;
    redirected=reference && mapSize!=size &&
        buffer.BeginUpdate(device,mapSize,D3DCOLOR_XRGB(clear[0],clear[1],clear[2]));
    if(redirected) size=mapSize;
    RenderReflectionScene(size,reference);
    DrawEnvMapCoronas(matrix[8],matrix[9],reference?128:size);
    if(redirected) buffer.EndUpdate(device);
    game[0x1b5f7ec]=previous;
    Call(0x3aeed2,env);
    Call(0x3ab87c,env,oldView);
    Call(0x3ab1ec,frame,oldMatrix,0);
    Call(0x3af931,cam);
    reflecting=false;
    valid=true;
    ++maps;
    if(maps==1 || maps==60 || maps==300 || maps==900)
        Log("Environment %d maps=%u world=%u vehicles=%u reflections=%u MatFX=%u",
            size,maps,buildings,cars,reflections,matFX);
}
void RenderScene() {
    Call(0x3ab75f);
    pipeline.RenderEnvTex();
    Call(0x3b2a28);
}
