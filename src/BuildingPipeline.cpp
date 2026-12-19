#include "BuildingPipeline.h"
#include <algorithm>

bool CBuildingPipeline::IsEnabled(int style,bool world,bool trailsEnabled,bool calibrated) {
    return world && style==1 && (trailsEnabled || calibrated);
}

// Return false only before submission. The caller can then draw the native mesh once.
bool CBuildingPipeline::Render(Device* d,const Material& m,BYTE* header,BYTE* mesh,DrawMesh draw) const {
    IDirect3DVertexShader9* vs=nullptr;
    Shader* ps=nullptr;
    const UINT count=m.reference ? 4 : 1;
    float saved[16]{};
    float params[16]={float(m.lit),float(m.textured),float(m.prelit),float(m.calibrated)};
    if(m.reference) {
        for(int i=0;i<4;i++) params[4+i]=m.color[i]/255.f;
        std::copy_n(m.uv,8,params+8);
    }
    bool submitted=false;
    if(SUCCEEDED(d->GetVertexShader(&vs)) && SUCCEEDED(d->GetPixelShader(&ps)) &&
       SUCCEEDED(d->GetVertexShaderConstantF(60,saved,count))) {
        submitted=SUCCEEDED(d->SetVertexShaderConstantF(60,params,count)) &&
                  SUCCEEDED(d->SetVertexShader(m.reference ? building : world)) &&
                  SUCCEEDED(d->SetPixelShader(m.reference ? modulate : base));
        if(submitted) draw(header,mesh);
        d->SetVertexShader(vs);
        d->SetPixelShader(ps);
        d->SetVertexShaderConstantF(60,saved,count);
    }
    if(vs) vs->Release();
    if(ps) ps->Release();
    return submitted;
}
