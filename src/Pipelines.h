// x64 librw in both supported executables. Use the engine's own upload,
// texture binding and dual-pass draw paths so its state cache stays valid.
template<class T> T& Field(BYTE* base,size_t offset) {
    return *reinterpret_cast<T*>(base+offset);
}
template<class R=void,class... Args> R Call(size_t thunk,Args... args) {
    return reinterpret_cast<R(*)(Args...)>(game+thunk)(args...);
}
bool FullPipeline() { return enabled && Read<int>(0xcaf9f0)==1; }

struct CRenderer {
    bool world=true,vehicle=true,environment=true,reflecting=false,valid=false;
    float envMult=.4f;
    Device* device=nullptr;
    IDirect3DVertexShader9 *building=nullptr,*car=nullptr;
    Shader *base=nullptr,*paint=nullptr,*reflection=nullptr;
    unsigned buildings=0,cars=0,reflections=0,maps=0,matFX=0;
    bool failed=false;
    void Close() {
        Release(building); Release(car); Release(base); Release(paint); Release(reflection);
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
               FAILED(d->CreatePixelShader(WorldPS,&base)) ||
               FAILED(d->CreatePixelShader(VehiclePS,&paint)) ||
               FAILED(d->CreatePixelShader(ReflectionPS,&reflection));
        if(failed) Log("Material shaders unavailable. Using native materials.");
        return !failed;
    }
    static void Draw(BYTE* header,BYTE* mesh) { Call(0x3aaa7b,header,mesh); }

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
    void DrawReflection(BYTE* header,BYTE* mesh,float coeff) {
        if(!(coeff>0) || !std::isfinite(coeff)) return;
        int alpha=int(std::min(255.f,coeff*envMult*128));
        if(!alpha) return;
        auto d=device;
        DWORD old[5]{};
        constexpr D3DRENDERSTATETYPE states[]={D3DRS_ZWRITEENABLE,D3DRS_ALPHABLENDENABLE,
            D3DRS_SRCBLEND,D3DRS_DESTBLEND,D3DRS_ALPHATESTENABLE};
        for(int i=0;i<5;i++) d->GetRenderState(states[i],&old[i]);
        d->SetRenderState(D3DRS_ZWRITEENABLE,FALSE);
        d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
        d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);
        d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
        d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);
        float factor[4]={1,1,1,alpha/255.f};
        d->SetPixelShaderConstantF(4,factor,1);
        d->SetPixelShader(reflection);
        // This pass must not run the base material's alpha split again.
        HRESULT hr=d->DrawIndexedPrimitive(Field<D3DPRIMITIVETYPE>(header,0x18),
            Field<int>(mesh,0x20),0,Field<UINT>(mesh,0x24),
            Field<UINT>(mesh,0x28),Field<UINT>(mesh,0x2c));
        if(SUCCEEDED(hr)) ++reflections;
        for(int i=0;i<5;i++) d->SetRenderState(states[i],old[i]);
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
        float saved[8]{},color[4]{};
        if(FAILED(d->GetVertexShader(&vs)) || FAILED(d->GetPixelShader(&ps)) ||
           FAILED(d->GetVertexShaderConstantF(60,saved,isCar?2:1)) ||
           (isCar && FAILED(d->GetPixelShaderConstantF(4,color,1)))) {
            Release(vs); Release(ps);
            return Draw(header,mesh);
        }
        float params[8]={float(bool(flags&0x20)),float((flags&0x84) && Field<void*>(mat,0)),
                         float(bool(flags&8)),float(bool(Field<int>(mesh,16))),0,0,0,0};
        if(isCar) {
            auto cam=Read<BYTE*>(0x1b124c8);
            auto matrix=Call<float*>(0x3a561b,Field<BYTE*>(cam,8));
            float x=matrix[8],y=matrix[9],length=std::sqrt(x*x+y*y);
            params[4]=length>1.e-6f ? -y/length : 1.f;
            params[5]=length>1.e-6f ? x/length : 0.f;
            float factor[4]={1,1,1,1};
            if(flags&0x40) for(int i=0;i<4;i++) factor[i]=mat[8+i]/255.f;
            d->SetPixelShaderConstantF(4,factor,1);
            ++cars;
        } else ++buildings;
        d->SetVertexShaderConstantF(60,params,isCar?2:1);
        d->SetVertexShader(isCar?car:building);
        d->SetPixelShader(isCar?paint:base);
        Draw(header,mesh);
        if(isCar && valid && environment && !reflecting && (flags&0x20))
            DrawReflection(header,mesh,GetEnvMapCoefficient(mat));
        d->SetVertexShader(vs);
        d->SetPixelShader(ps);
        d->SetVertexShaderConstantF(60,saved,isCar?2:1);
        if(isCar) d->SetPixelShaderConstantF(4,color,1);
        Release(vs); Release(ps);
    }
    void RenderEnvTex();
} pipeline;
void RenderBuilding(BYTE* frame) { pipeline.Render(frame,false); }
void RenderVehicle(BYTE* frame) { pipeline.Render(frame,true); }

void RenderReflectionScene(int size) {
    // Clouds project through RsGlobal, unlike 3D geometry. Keep the main
    // screen dimensions and horizon intact for the following effects.
    auto& width=Field<int>(game,0x2549958);
    auto& height=Field<int>(game,0x254995c);
    int w=width,h=height;
    BYTE sky[0x40];
    memcpy(sky,game+0x1da6768,sizeof sky);
    width=height=size;
    Call(0x3b1259,Read<int>(0x252e4bc),Read<int>(0x252e4c0),Read<int>(0x252e4c4),
        Read<int>(0x252e4c8),Read<int>(0x252e4cc),Read<int>(0x252e4d0),255);
    Call(0x3adb63); // CClouds::Render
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
    RenderReflectionScene(size);
    DrawEnvMapCoronas(matrix[8],matrix[9],size);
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
