// x64 librw in both supported executables. Use the engine's own upload,
// texture binding and dual-pass draw paths so its state cache stays valid.
template<class T> T& Field(BYTE* base,size_t offset) {
    return *reinterpret_cast<T*>(base+offset);
}
template<class R=void,class... Args> R Call(size_t thunk,Args... args) {
    return reinterpret_cast<R(*)(Args...)>(game+thunk)(args...);
}
bool FullPipeline() { return enabled && Read<int>(0xcaf9f0)==1; }

void* Get2dEffect(int model,int index) {
    auto info=Call<void*>(0x3acbf0,model);
    auto source=Call<void*>(0x3a670f,info,index);
    return visualStyle.Selected() ? lightEffects.Get(model,source) : source;
}

// The two entity light paths pass colour/255. SLUS_215.90 0x32ed38
// passes colour/256 before the same range and cone attenuation.
template<size_t Position>
void AddLight(BYTE* frame,void*,void*,float radius,float r,float g,float b,BYTE fog,BYTE shadows) {
    const float scale=visualStyle.Selected() ? 255.f/256.f : 1.f;
    Call(0x3ac56a,0,frame+Position,frame+Position+0x30,radius,r*scale,g*scale,b*scale,fog,shadows);
}

// SLUS_215.90 0x32ed38. Only the active static light shadow uses this
// gain. Leave the point light, corona, off transition and dynamic lights alone.
constexpr BYTE ShadowColour(BYTE channel,BYTE strength) {
    return BYTE(std::min(255.f,channel*(strength*6.3f)/256.f));
}
// 0x389338 packs each vertex channel with >> 2. Type 2 uses ONE/ONE,
// so alpha is irrelevant. Convert GS modulation (/128) to the host /255
// multiplier before handing the colour to the unmodified shadow renderer.
constexpr BYTE ShadowModulation(BYTE channel,BYTE strength) {
    return BYTE(((ShadowColour(channel,strength)>>2)*255+64)/128);
}
bool StoreStaticShadow(BYTE* frame,unsigned id,void*,void*,float fx,float fy,float sx,float sy,
                       short intensity,BYTE r,BYTE g,BYTE b,float z,float scale,float distance,
                       bool temporary,float up) {
    auto effect=Field<BYTE*>(frame,0x48);
    if(visualStyle.Selected()) {
        r=ShadowModulation(effect[12],effect[43]);
        g=ShadowModulation(effect[13],effect[43]);
        b=ShadowModulation(effect[14],effect[43]);
        distance=40.f;
    }
    return Call<bool>(0x3acbff,id,BYTE(2),Field<void*>(effect,0x38),frame+0x68,
                      fx,fy,sx,sy,intensity,r,g,b,z,scale,distance,temporary,up);
}

// CPointLights::GenerateLightsAffectingObject, SLUS_215.90 0x40e380.
// The anniversary game already computes range and cone attenuation but
// omits the final half intensity. Apply it once, before light selection.
void AddAnExtraDirectionalLight(void*,float x,float y,float z,float r,float g,float b) {
    auto world=Read<void*>(0x1b124c0);
    if(!visualStyle.Selected()) return Call(0x3a36fe,world,x,y,z,r,g,b);
    r*=.5f; g*=.5f; b*=.5f;
    auto& count=Field<int>(game,0x2547568);
    if(count<0 || count>3) return;
    const auto* peaks=reinterpret_cast<const int*>(game+0x2547558);
    int slot=VehicleLighting::FindLight(count,peaks,r,g,b);
    if(slot<0) return;
    // The host appends to count and updates its own frame and flags.
    // Reuse the weakest slot without enabling a fourth local light.
    const int next=std::min(count+1,3);
    count=slot;
    Call(0x3a36fe,world,x,y,z,r,g,b);
    count=next;
}

#include "ReflectionBuffer.h"
#include "Transparency.h"
#include "Interior.h"

struct CRenderer {
    CReflectionBuffer buffer;
    bool useReferenceMaterials=true;
    int mapSize=256;
    bool redirected=false,capturePending=false;
    bool world=true,vehicle=true,environment=true,reflecting=false,valid=false;
    float envMult=.4f;
    Device* device=nullptr;
    IDirect3DVertexShader9 *building=nullptr,*car=nullptr;
    IDirect3DVertexShader9 *diffuse=nullptr,*prelit=nullptr;
    IDirect3DVertexShader9* rigid=nullptr;
    Shader *rigidPaint=nullptr,*rigidGlass=nullptr;
    Shader *modulate=nullptr;
    Shader *base=nullptr,*paint=nullptr,*premultiplied=nullptr,*reflection=nullptr;
    unsigned buildings=0,cars=0,reflections=0,maps=0,matFX=0;
    bool failed=false;
    void Close() {
        buffer.Close();
        redirected=capturePending=false;
        Release(diffuse); Release(prelit); Release(modulate);
        Release(building); Release(car); Release(base); Release(paint); Release(reflection);
        Release(premultiplied);
        Release(rigid); Release(rigidPaint); Release(rigidGlass);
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
               FAILED(d->CreateVertexShader(RigidVS,&rigid)) ||
               FAILED(d->CreatePixelShader(RigidPS,&rigidPaint)) ||
               FAILED(d->CreatePixelShader(RigidPremultipliedPS,&rigidGlass)) ||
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
    void DrawReflection(BYTE* header,BYTE* mesh,float coeff,bool reference) {
        bool chrome=reference && Read<BYTE>(0x2558439);
        if(!chrome && (!(coeff>0) || !std::isfinite(coeff))) return;
        float alpha=reference ? (chrome ? 1.f : coeff*.5f)
                              : int(std::min(255.f,coeff*envMult*128))/255.f;
        if(Transparency::Active()) alpha*=Field<BYTE*>(mesh,8)[11]/255.f;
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
    void Render(BYTE* frame,bool isCar) {
        // Both debug builds spill the atomic and instance header at the
        // same offsets relative to the original callback's frame pointer.
        size_t args=isCar ? 0x210 : 0x280;
        auto header=Field<BYTE*>(frame,args+8);
        auto mesh=Field<BYTE*>(frame,isCar?0xa8:0x68);
        // Window coverage remains active with TRAILS off. The original
        // shader and the existing reflection switch stay independent.
        const auto draw=isCar && vehicle && Transparency::Active() ? Transparency::DrawVehicle : Draw;
        if(!(isCar ? vehicle && FullPipeline() :
             CBuildingPipeline::IsEnabled(Read<int>(0xcaf9f0),world,enabled,visualStyle.Selected())) ||
           !Open(Read<Device*>(0x2561368))) return draw(header,mesh);
        auto atomic=Field<BYTE*>(frame,args);
        auto geometry=Field<BYTE*>(atomic,0x28);
        unsigned flags=Field<unsigned>(geometry,0x10);
        auto mat=Field<BYTE*>(mesh,8);
        auto d=device;
        IDirect3DVertexShader9* vs=nullptr;
        Shader* ps=nullptr;
        if(!isCar) {
            CBuildingPipeline::Material input{};
            input.reference=useReferenceMaterials && (flags&8);
            input.lit=flags&0x20;
            input.prelit=flags&8;
            input.textured=(flags&0x84) && Field<void*>(mat,0);
            input.calibrated=visualStyle.Selected();
            std::memcpy(input.color,mat+8,4);
            if(input.reference) SetTextureMatrix(mat,input.uv);
            const CBuildingPipeline shaders{building,prelit,base,modulate};
            Transparency::RenderStates rw;
            bool rendered=false;
            Transparency::DrawFadingMesh(rw,input.calibrated,mat[11],[&] {
                rendered=shaders.Render(d,input,header,mesh,Transparency::WorldDraw(atomic));
            });
            if(rendered) ++buildings;
            else Draw(header,mesh);
            return;
        }
        const bool reference=useReferenceMaterials;
        UINT registers=reference ? 4 : 2;
        float saved[16]{},color[4]{};
        if(FAILED(d->GetVertexShader(&vs)) || FAILED(d->GetPixelShader(&ps)) ||
           FAILED(d->GetVertexShaderConstantF(60,saved,registers)) ||
           FAILED(d->GetPixelShaderConstantF(4,color,1))) {
            Release(vs); Release(ps);
            return Draw(header,mesh);
        }
        float params[16]={float(bool(flags&0x20)),float((flags&0x84) && Field<void*>(mat,0)),
                         float(bool(flags&8)),float(bool(Field<int>(mesh,16))),0,0,0,0};
        auto cam=Read<BYTE*>(0x1b124c8);
        auto matrix=Call<float*>(0x3a561b,Field<BYTE*>(cam,8));
        float x=matrix[8],y=matrix[9],length=std::sqrt(x*x+y*y);
        params[4]=length>1.e-6f ? -y/length : 1.f;
        params[5]=length>1.e-6f ? x/length : 0.f;
        const bool sceneReflection=reference && visualStyle.Selected();
        const bool reflect=valid && environment && !reflecting && (flags&0x20);
        CReflectionSampler sampler;
        if(sceneReflection) {
            VehicleLighting::GetCameraRight(x,y,params+4);
            if(reflect && Call<int>(0x3a3677,mat)==2 &&
               !(Call<unsigned>(0x3a6d9a,atomic)&0x6000)) {
                const float weight=Read<BYTE>(0x2558439) ? 1.f :
                    VehicleLighting::ReflectionAlpha(GetEnvMapCoefficient(mat));
                if(weight>0 && sampler.Bind(d,buffer.color.tex)) {
                    params[7]=weight;
                    ++reflections;
                }
            }
        }
        float factor[4]={1,1,1,1};
        if(reference) {
            for(int i=0;i<4;i++) params[8+i]=mat[8+i]/255.f;
        } else if(flags&0x40) for(int i=0;i<4;i++) factor[i]=mat[8+i]/255.f;
        d->SetPixelShaderConstantF(4,factor,1);
        ++cars;
        d->SetVertexShaderConstantF(60,params,registers);
        const bool lit=reference && visualStyle.Selected() && (flags&0x30)==0x30 && !(flags&8);
        const bool calibrated=Transparency::Active();
        auto pixel=VehicleShader(mat);
        d->SetVertexShader(lit ? rigid : reference ? diffuse : car);
        d->SetPixelShader(lit ? (pixel==premultiplied ? rigidGlass : rigidPaint) : pixel);
        Transparency::RenderStates rw;
        Transparency::DrawFadingMesh(rw,calibrated && pixel!=premultiplied,mat[11],[&]{ draw(header,mesh); });
        if(reflect && !sceneReflection) {
            if(reference) EnvMapPass(atomic,header,mesh);
            else DrawReflection(header,mesh,GetEnvMapCoefficient(mat),false);
        }
        d->SetVertexShader(vs);
        d->SetPixelShader(ps);
        d->SetVertexShaderConstantF(60,saved,registers);
        d->SetPixelShaderConstantF(4,color,1);
        Release(vs); Release(ps);
    }
    // SLUS_215.90 0x21efb8 builds the map before the later entity list.
    // In the host, drivers can precede the vehicle. Stop at the first of
    // either kind so neither one can feed back into a flat body panel.
    void BeginScene() {
        capturePending=vehicle && environment && useReferenceMaterials &&
                       visualStyle.Selected() && FullPipeline() && !reflecting &&
                       Open(Read<Device*>(0x2561368));
        if(capturePending) valid=false;
    }
    void CaptureEnvironment() {
        if(!capturePending) return;
        // Consume even a failed attempt. Retrying after another draw would
        // give different vehicles different views of the same frame.
        capturePending=false;
        Surface* source=nullptr;
        if(FAILED(device->GetRenderTarget(0,&source))) return;
        valid=buffer.CopyFrame(device,source);
        Release(source);
        if(valid) ReportEnvironment(CReflectionBuffer::Resolution,true);
    }
    void RenderEnvTex();
    void ReportEnvironment(int size,bool fromFrame);
} pipeline;
void RenderBuilding(BYTE* frame) { pipeline.Render(frame,false); }
void RenderVehicle(BYTE* frame) {
    pipeline.CaptureEnvironment();
    pipeline.Render(frame,true);
}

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
    else {
        const BYTE blocked=game[0x1da6b64];
        Call(0x3adb63); // CClouds::Render clears the main view's corona mask.
        game[0x1da6b64]=blocked;
    }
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
    Screen::Vertex v[16];
    WORD indices[24];
    for(int i=0;i<4;i++) {
        float side=(i%2?89:38)*scale;
        float top=i%2 ? 0.f : 12.f;
        Screen::MakeQuad(v+i*4,side,side,0,0,0xffffffff,left,top);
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
    capturePending=false;
    if(vehicle && useReferenceMaterials && visualStyle.Selected() && FullPipeline()) return;
    valid=false;
    if(!FullPipeline() || !vehicle || !Open(Read<Device*>(0x2561368))) {
        Call(0x3a70c4);
        return;
    }
    if(!environment) return;
    auto cam=Read<BYTE*>(0x1b124c8);
    if(!cam) return;
    auto env=Read<BYTE*>(0x1b5f7f0);
    if(!env || !Read<void*>(0x1b5f7f8)) return;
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
    const bool reference=useReferenceMaterials;
    reflecting=true;
    Call(0x3aeed2,cam);
    Call(0x3ab87c,env,cam+0x38);
    Call(0x3ab1ec,frame,matrix,0);
    BYTE clear[]={Read<BYTE>(0x252e4bc),Read<BYTE>(0x252e4c0),Read<BYTE>(0x252e4c4),255};
    Call(0x3a7542,env,clear,3);
    Call(0x3af931,env);
    BYTE previous=game[0x1b5f7ec];
    game[0x1b5f7ec]=1;
    redirected=reference && mapSize!=size &&
        buffer.BeginUpdate(device,mapSize,D3DCOLOR_XRGB(clear[0],clear[1],clear[2]));
    if(redirected) size=mapSize;
    RenderReflectionScene(size,reference);
    DrawEnvMapCoronas(matrix[8],matrix[9],reference ? 128 : size);
    if(redirected) buffer.EndUpdate(device);
    game[0x1b5f7ec]=previous;
    Call(0x3aeed2,env);
    Call(0x3ab87c,env,oldView);
    Call(0x3ab1ec,frame,oldMatrix,0);
    Call(0x3af931,cam);
    reflecting=false;
    valid=true;
    ReportEnvironment(size,false);
}
void CRenderer::ReportEnvironment(int size,bool fromFrame) {
    ++maps;
    if(maps==1 || maps==60 || maps==300 || maps==900)
        Log("Environment %d maps=%u world=%u vehicles=%u reflections=%u MatFX=%u source=%s",
            size,maps,buildings,cars,reflections,matFX,fromFrame ? "frame" : "camera");
}
void RenderScene() {
    pipeline.BeginScene();
    if(Transparency::Active())
        interiors.Render(reinterpret_cast<BYTE**>(game+0x24f9540),Read<int>(0x24f953c),
                         []{ Call(0x3ab75f); });
    else Call(0x3ab75f);
    pipeline.RenderEnvTex();
    Call(0x3b2a28);
}
