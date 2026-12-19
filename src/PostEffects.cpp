#include "PostEffects.h"

// SLUS_215.90 0x1cce48 and 0x1ccf20. Extra colours blend the room's
// lighting, tint and radiosity but leave both weather blur values intact.
bool CTimeCycle::ApplyWeatherBlur(int hour,int oldWeather,int newWeather,const float* weights,
                                  const Table& strengthTable,const Table& offsetTable) {
    if(hour<0 || hour>=24 || oldWeather<0 || oldWeather>=8 ||
       newWeather<0 || newWeather>=8) return false;
    const int next=(hour+1)%24;
    float sum=0;
    for(int i=0;i<4;i++) {
        if(!(weights[i]>=0 && weights[i]<=1)) return false;
        sum+=weights[i];
    }
    if(!(sum>0)) return false;
    auto interpolate=[&](const Table& t) {
        return weights[0]*t[hour][oldWeather]+weights[1]*t[next][oldWeather]+
               weights[2]*t[hour][newWeather]+weights[3]*t[next][newWeather];
    };
    const float alpha=interpolate(strengthTable),shift=interpolate(offsetTable);
    if(!(alpha>=0 && alpha<=255 && shift>=0 && shift<=32)) return false;
    blur=alpha;
    offset=shift;
    return true;
}
#include "Shaders.h"
#include <algorithm>
#include <cmath>

#include "SavedState.h"

// The anniversary resolve applies an extra scale and bias after the game
// has already composed lighting and effects. Keep the draw and its alpha.
HRESULT CPostEffects::SetColourCorrection(Device* d,UINT reg,const float* input,UINT count,bool neutral) {
    if(!neutral || count!=1 || (reg!=10 && reg!=11))
        return d->SetPixelShaderConstantF(reg,input,count);
    const float rgb=reg==10 ? 1.f : 0.f;
    const float value[]={rgb,rgb,rgb,input[3]};
    return d->SetPixelShaderConstantF(reg,value,1);
}

void CPostEffects::Close() {
    for(auto& s:shaders) Release(s);
    scene.Close();
    colourCopy.Close();
    for(auto& r:blur) r.Close();
    for(auto& r:frames) r.Close();
    device=nullptr;
    last=0;
    ready=false;
}
bool CPostEffects::Open(Device* dev,const D3DSURFACE_DESC& desc,RadiosityMode mode,Logger Log) {
    if(ready && bufferMode==mode && device==dev && width==desc.Width && height==desc.Height && format==desc.Format) return true;
    Close();
    bufferMode=mode;
    const UINT filterHeight=mode==RadiosityMode::GS ? blurHeight : skyGfxHeight;
    device=dev; width=desc.Width; height=desc.Height; format=desc.Format;
    const DWORD* code[]={Compose,Copy,FilterLight,AddLight,CopyColour,ApplyColour};
    static_assert(sizeof(code)/sizeof(*code)==PassCount);
    for(int i=0;i<PassCount;i++)
        if(FAILED(dev->CreatePixelShader(code[i],&shaders[i]))) return false;
    if(!scene.Create(dev,width,height,format)) return false;
    for(auto& r:blur) if(!r.Create(dev,blurWidth,filterHeight,D3DFMT_A8R8G8B8)) return false;
    for(auto& r:frames) if(!r.Create(dev,width,height,format)) return false;
    ready=true;
    Log("CPostEffects opened %lux%lu, MSAA %d, Radiosity=%s %ux%u",
        width,height,int(desc.MultiSampleType),mode==RadiosityMode::GS ? "GS" : "SkyGfx",blurWidth,filterHeight);
    return true;
}
bool CPostEffects::Draw(Surface* target,UINT w,UINT h,Pass pass,Texture* src,Texture* prior,Texture* copy) {
    struct Vertex {float x,y,z,rhw,u,v;};
    const float x=w-.5f,y=h-.5f;
    Vertex vertices[]={{-.5f,-.5f,0,1,0,0},{x,-.5f,0,1,1,0},{-.5f,y,0,1,0,1},{x,y,0,1,1,1}};
    for(int i=0;i<3;i++) device->SetTexture(i,nullptr);
    return SUCCEEDED(device->SetRenderTarget(0,target))
        && SUCCEEDED(device->SetTexture(0,src))
        && SUCCEEDED(device->SetTexture(1,copy))
        && SUCCEEDED(device->SetTexture(2,prior))
        && SUCCEEDED(device->SetPixelShader(shaders[pass]))
        && SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,vertices,sizeof(Vertex)));
}

bool CPostEffects::Render(Device* d,int style,const CTimeCycle& time,const Settings& settings,
                          bool suppressHistory,Logger Log) {
    const float history=settings.history;
    SavedState saved(d);
    D3DSURFACE_DESC desc{};
    if(!saved.Save() || FAILED(saved.target->GetDesc(&desc)) || !Open(d,desc,settings.mode,Log)) return false;
    if(style!=1 && FAILED(d->StretchRect(saved.target,nullptr,scene.surface,nullptr,D3DTEXF_NONE))) return false;
    if(FAILED(d->SetDepthStencilSurface(nullptr)) || FAILED(d->SetVertexShader(nullptr)) ||
       FAILED(d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1))) return false;
    for(auto state:{D3DRS_ZENABLE,D3DRS_ZWRITEENABLE,D3DRS_ALPHATESTENABLE,D3DRS_ALPHABLENDENABLE,
                    D3DRS_SCISSORTESTENABLE,D3DRS_STENCILENABLE,D3DRS_FOGENABLE,D3DRS_SRGBWRITEENABLE,
                    D3DRS_LIGHTING,D3DRS_CLIPPLANEENABLE})
        d->SetRenderState(state,0);
    d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    d->SetRenderState(D3DRS_COLORWRITEENABLE,15);
    for(int i=0;i<3;i++) {
        d->SetSamplerState(i,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);
        d->SetSamplerState(i,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);
        d->SetSamplerState(i,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);
        d->SetSamplerState(i,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);
        d->SetSamplerState(i,D3DSAMP_MIPFILTER,D3DTEXF_NONE);
        d->SetSamplerState(i,D3DSAMP_SRGBTEXTURE,FALSE);
    }
    const auto now=GetTickCount64();
    // Only the PS2 branch replaces the native colour and radiosity passes.
    // Other styles already rendered their own colours. The PSP timecycle
    // lacks the extra blur columns, so use a fixed two-pixel overlay.
    const bool replacePasses=style==1;
    const int limit=time.limit, strength=time.strength;
    const float alpha=time.blur, offset=time.offset;
    if(!(alpha>=0 && alpha<=255 && offset>=0 && offset<=32)) return false;
    const bool useHistory=settings.trails && lastStyle==style && !suppressHistory && last && now-last<180;
    float mix=useHistory ? history : 0;
    if(replacePasses) {
        if(!BlurOverlay(saved.target,time,mix,settings)) return false;
    } else {
        float age=std::clamp(float(now-last)*.03f,0.35f,3.f);
        if(useHistory) mix=std::pow(history,age);
        float constants[12]={0,0,32.f/255,mix,0,0,0,0,2.f/width,2.f/height,0,0};
        if(FAILED(d->SetPixelShaderConstantF(0,constants,3)) ||
           !Draw(frames[current].surface,width,height,Overlay,scene.tex,
                 useHistory?frames[1-current].tex:scene.tex) ||
           !Draw(saved.target,width,height,Blit,frames[current].tex)) return false;
    }
    static unsigned count=0;
    if(lastStyle!=style || !last) count=0;
    lastStyle=style;
    ++count;
    if(count==1 || count==60 || count==300 || count==900)
        Log("Frame %u style=%d limit=%d intensity=%d blur=%.2f offset=%.2f sun=%.2f history=%.3f",count,style,limit,
            strength,alpha,offset,time.sunSize,mix);
    current=1-current;
    last=now;
    return true;
}

using Screen::Vertex;
using Screen::MakeQuad;
bool CPostEffects::Quad(float w,float h,float u,float v,DWORD color,float x,float y) {
    Vertex q[4];
    MakeQuad(q,w,h,u,v,color,x,y);
    return SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,q,sizeof(Vertex)));
}
bool CPostEffects::Bind(Raster& dst,Texture* src) {
    return SUCCEEDED(device->SetTexture(0,nullptr)) &&
           SUCCEEDED(device->SetRenderTarget(0,dst.surface)) &&
           SUCCEEDED(device->SetTexture(0,src));
}
bool CPostEffects::Blend(DWORD src,DWORD dst,DWORD op) {
    return SUCCEEDED(device->SetRenderState(D3DRS_SRCBLEND,src)) &&
           SUCCEEDED(device->SetRenderState(D3DRS_DESTBLEND,dst)) &&
           SUCCEEDED(device->SetRenderState(D3DRS_BLENDOP,op));
}
bool CPostEffects::SetBlendFactor(int value) {
    return SUCCEEDED(device->SetRenderState(D3DRS_BLENDFACTOR,D3DCOLOR_XRGB(value,value,value)));
}
// CMBlur::RadiosityRender in skygfx_vc. Keep the strip geometry and the
// 256 by 128 target together, independently of the building light model.
bool CPostEffects::RenderLightStrips(Raster& out,int limit,int strength,const Settings& settings) {
    const int filterPasses=settings.filterPasses;
    constexpr float w=blurWidth,h=skyGfxHeight;
    // RwRasterRenderScaled uses the entire camera image. Sample at destination
    // pixel centres, then reverse-subtract an untextured white quad.
    if(!Bind(blur[0],out.tex) || !Quad(w,h,.5f/w,.5f/h,0xffffffff) ||
       FAILED(device->SetTexture(0,nullptr)) ||
       FAILED(device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG2)) ||
       FAILED(device->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE)) ||
       !Blend(D3DBLEND_BLENDFACTOR,D3DBLEND_ONE,D3DBLENDOP_REVSUBTRACT) ||
       !SetBlendFactor(limit/2) || !Quad(w,h,0,0,0xffffffff) ||
       FAILED(device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE)) ||
       !Blend(D3DBLEND_ONE,D3DBLEND_ONE)) return false;

    // The three connecting strips also cover the full target. Keep all 14
    // triangles in order so each contribution rounds on the 8-bit raster.
    constexpr WORD indices[]={0,1,2,2,1,3, 4,5,2,2,5,3, 4,5,6,6,5,7,
        8,9,6,6,9,7, 8,9,10,10,9,11, 12,13,10,10,13,11, 12,13,14,14,13,15};
    constexpr int dx[]={-1,1,0,0,-1,1,-1,1},dy[]={0,0,-1,1,-1,-1,1,1};
    Vertex q[16];
    for(int i=0;i<filterPasses;i++) {
        for(int j=0;j<4;j++) {
            int k=4*(i&1)+j;
            MakeQuad(q+4*j,w,h,(dx[k]+.5f)/w,(dy[k]+.5f)/h,D3DCOLOR_XRGB(36,36,36));
        }
        if(!Bind(blur[1-(i&1)],blur[i&1].tex) ||
           FAILED(device->Clear(0,nullptr,D3DCLEAR_TARGET,0,1,0)) ||
           FAILED(device->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST,0,16,14,
               indices,D3DFMT_INDEX16,q,sizeof(Vertex)))) return false;
    }
    if(!Bind(out,blur[filterPasses&1].tex) ||
       !Blend(D3DBLEND_BLENDFACTOR,D3DBLEND_ONE) ||
       !SetBlendFactor(std::clamp(int(strength*4*settings.intensity),0,255))) return false;
    for(int i=0;i<settings.renderPasses;i++)
        if(!Quad(width,height,.5f/width,.5f/height,0xffffffff)) return false;
    return true;
}
bool CPostEffects::Radiosity(Raster& out,int limit,int strength,const Settings& settings) {
    const int filterPasses=settings.filterPasses;
    if(settings.mode==RadiosityMode::SkyGfx) return RenderLightStrips(out,limit,strength,settings);
    constexpr float w=blurWidth,h=blurHeight;
    // 0x32d918 and 0x32dd98: subtract a white sprite using FIX=limit>>2.
    // A negative product on the GS rounds down (arithmetic shift).
    const int subtract=((limit>>2)*255+127)/128;
    if(!Bind(blur[0],out.tex) || !Quad(w,h,.5f/w,.5f/h,0xffffffff) ||
       FAILED(device->SetTexture(0,nullptr)) ||
       FAILED(device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG2)) ||
       FAILED(device->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE)) ||
       !Blend(D3DBLEND_BLENDFACTOR,D3DBLEND_ONE,D3DBLENDOP_REVSUBTRACT) ||
       !SetBlendFactor(subtract) || !Quad(w,h,0,0,0xffffffff) ||
       FAILED(device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE)) ||
       FAILED(device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE)) ||
       FAILED(device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1))) return false;

    // 0x32de50..0x32df70: two repetitions of axial then diagonal taps.
    // Preserve submission order. The spans between successive strips
    // interpolate the offsets from the right edge back to the left.
    const float taps[2][8]={{-1,0,1,0, 0,-1,0,1},{-1,-1,1,-1, -1,1,1,1}};
    for(int i=0;i<filterPasses;i++) {
        if(FAILED(device->SetPixelShaderConstantF(0,taps[i&1],1)) ||
           FAILED(device->SetPixelShaderConstantF(3,taps[i&1]+4,1)) ||
           !Draw(blur[1-(i&1)].surface,blurWidth,blurHeight,Filter,blur[i&1].tex)) return false;
    }
    // GS FIX has 7 fractional bits. Keep the existing two-pass setting
    // as unity gain, but quantize once, as in the final GS sprite draw.
    const float gain[4]={std::min(strength*4,255)*settings.intensity*(settings.renderPasses/2.f)/128.f,0,0,0};
    return SUCCEEDED(device->SetPixelShaderConstantF(0,gain,1)) &&
           SUCCEEDED(device->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE)) &&
           Blend(D3DBLEND_ONE,D3DBLEND_ONE) &&
           Draw(out.surface,width,height,Add,blur[filterPasses&1].tex) &&
           SUCCEEDED(device->SetPixelShader(nullptr)) &&
           SUCCEEDED(device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1));
}
// SLUS_215.90: 0x21cb34 selects 640x448. 0x1ed220 copies the scene to
// a square texture with exponent 9 (0x48654c). Keep the original pixel
// displacement in that coordinate system when the host resolution changes.
bool CPostEffects::RenderColourFilter(Surface* target,const CTimeCycle& time,float historyMix,const Settings& settings) {
    constexpr UINT size=1u<<9;
    if(!colourCopy.surface && !colourCopy.Create(device,size,size,D3DFMT_A8R8G8B8)) return false;
    auto& out=frames[current];
    if(FAILED(device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE)) ||
       FAILED(device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1))) return false;

    // The two inversions at 0x1ce420 and 0x1ed240 cancel for timecycle RGB.
    // Sprite colours are shifted right once in 0x40c4b8.
    auto tint=[&](int i) {
        return settings.colour ? float(int(std::clamp(time.tint[i],0.f,255.f))>>1) : 0.f;
    };
    const int smear=settings.trails ? int(time.blur*0.4f)>>1 : 0;
    const int history=int(historyMix*255+.5f)>>1;
    const float parameters[]={
        tint(0),tint(1),tint(2),float(smear),
        time.offset/640.f,time.offset/448.f,float(history),0
    };
    return Draw(colourCopy.surface,size,size,Snapshot,scene.tex) &&
           SUCCEEDED(device->SetPixelShaderConstantF(0,parameters,2)) &&
           Draw(out.surface,width,height,Colour,scene.tex,
                history ? frames[1-current].tex : scene.tex,colourCopy.tex) &&
           Draw(target,width,height,Blit,out.tex);
}

bool CPostEffects::BlurOverlay(Surface* target,const CTimeCycle& time,float mix,const Settings& settings) {
    auto d=device;
    auto& out=frames[current];
    if(FAILED(d->SetPixelShader(nullptr)) ||
       FAILED(d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1))) return false;
    d->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE,FALSE);
    d->SetRenderState(D3DRS_COLORWRITEENABLE,7);
    d->SetRenderState(D3DRS_FILLMODE,D3DFILL_SOLID);
    d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE);
    d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
    d->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);
    d->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);
    d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE);
    d->SetTextureStageState(0,D3DTSS_TEXCOORDINDEX,0);
    d->SetTextureStageState(0,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);
    d->SetTextureStageState(0,D3DTSS_RESULTARG,D3DTA_CURRENT);
    d->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
    for(int i=0;i<3;i++) d->SetTexture(i,nullptr);
    if(FAILED(d->StretchRect(target,nullptr,out.surface,nullptr,D3DTEXF_NONE))) return false;
    if(settings.bloom && time.strength && settings.renderPasses &&
       !Radiosity(out,time.limit,time.strength,settings)) return false;
    if(FAILED(d->StretchRect(out.surface,nullptr,scene.surface,nullptr,D3DTEXF_NONE))) return false;
    if(settings.calibrated) return RenderColourFilter(target,time,mix,settings);
    if(!Bind(out,scene.tex) || FAILED(d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE))) return false;
    const int smear=int(int(time.blur)*.8f);
    const float offset=float(int(time.offset));
    auto channel=[&](int i) { return int(std::clamp(time.tint[i],0.f,255.f)); };
    const DWORD tint=D3DCOLOR_XRGB(channel(0),channel(1),channel(2));
    // Keep linear sampling and use the same post-radiosity snapshot for
    // all three offset draws and the additive colour filter.
    float u=.5f/width,v=.5f/height;
    if(settings.trails) {
        if(!Blend(D3DBLEND_BLENDFACTOR,D3DBLEND_INVBLENDFACTOR) ||
           !SetBlendFactor(smear) ||
           !Quad(width,height,u,v,0xffffffff,offset,0) ||
           !Quad(width,height,u,v,0xffffffff,offset,offset) ||
           !Quad(width,height,u,v,0xffffffff,0,offset)) return false;
    }
    if(settings.colour && (!Blend(D3DBLEND_ONE,D3DBLEND_ONE) || !Quad(width,height,u,v,tint))) return false;
    if(mix>0 && (FAILED(d->SetTexture(0,frames[1-current].tex)) ||
       !Blend(D3DBLEND_BLENDFACTOR,D3DBLEND_INVBLENDFACTOR) ||
       !SetBlendFactor(int(mix*255+.5f)) ||
       !Quad(width,height,u,v,0xffffffff))) return false;
    return SUCCEEDED(d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE)) &&
           SUCCEEDED(d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1)) &&
           Draw(target,width,height,Blit,out.tex);
}
