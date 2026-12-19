#include "ColourCorrection.h"
#include "SavedState.h"
#include "Shaders.h"
#include <initializer_list>

void CColourCorrection::Close() {
    copy.Close();
    if(shader) shader->Release();
    shader=nullptr;
    device=nullptr;
}

bool CColourCorrection::Open(Device* d,const D3DSURFACE_DESC& desc) {
    if(device==d && width==desc.Width && height==desc.Height && format==desc.Format) return true;
    Close();
    width=desc.Width;
    height=desc.Height;
    format=desc.Format;
    if(!copy.Create(d,width,height,format) || FAILED(d->CreatePixelShader(GradeDisplay,&shader))) {
        Close();
        return false;
    }
    device=d;
    return true;
}

bool CColourCorrection::DrawFinalEffects(Device* d,Output output) {
    if(output==Output::Native) return true;
    if(!d) return false;
    Surface* back=nullptr;
    if(FAILED(d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back))) return false;
    SavedState saved(d);
    D3DSURFACE_DESC desc{};
    // Resolve outside BeginScene. No draw is issued until every state is ready.
    const bool ready=saved.Save() && SUCCEEDED(back->GetDesc(&desc)) && Open(d,desc) &&
        SUCCEEDED(d->StretchRect(back,nullptr,copy.surface,nullptr,D3DTEXF_NONE)) &&
        SUCCEEDED(d->SetDepthStencilSurface(nullptr)) && SUCCEEDED(d->SetRenderTarget(0,back));
    back->Release();
    if(!ready) return false;
    for(auto state:{D3DRS_ZENABLE,D3DRS_ZWRITEENABLE,D3DRS_ALPHATESTENABLE,D3DRS_ALPHABLENDENABLE,
                    D3DRS_SCISSORTESTENABLE,D3DRS_STENCILENABLE,D3DRS_FOGENABLE,D3DRS_SRGBWRITEENABLE,
                    D3DRS_LIGHTING,D3DRS_CLIPPLANEENABLE,D3DRS_DITHERENABLE})
        if(FAILED(d->SetRenderState(state,0))) return false;
    const float range[4]={output==Output::StudioRange ? 1.f : 0.f,0,0,0};
    if(FAILED(d->SetPixelShaderConstantF(0,range,1)) ||
       FAILED(d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE)) ||
       FAILED(d->SetRenderState(D3DRS_FILLMODE,D3DFILL_SOLID)) ||
       FAILED(d->SetRenderState(D3DRS_COLORWRITEENABLE,7)) ||
       FAILED(d->SetSamplerState(0,D3DSAMP_SRGBTEXTURE,FALSE)) ||
       FAILED(d->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_POINT)) ||
       FAILED(d->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_POINT)) ||
       FAILED(d->SetSamplerState(0,D3DSAMP_MIPFILTER,D3DTEXF_NONE)) ||
       FAILED(d->SetTexture(0,copy.tex)) || FAILED(d->SetVertexShader(nullptr)) ||
       FAILED(d->SetPixelShader(shader)) ||
       FAILED(d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1))) return false;
    Screen::Vertex quad[4];
    Screen::MakeQuad(quad,float(width),float(height),0,0,0xffffffff,-.5f,-.5f);
    if(FAILED(d->BeginScene())) return false;
    HRESULT hr=d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,quad,sizeof(Screen::Vertex));
    return SUCCEEDED(d->EndScene()) && SUCCEEDED(hr);
}
