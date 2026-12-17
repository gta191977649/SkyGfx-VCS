// Included inside CPostEffects. Keep the output off the back buffer until
// the last copy so native post effects can still run after a failed draw.
struct Vertex {
    float x,y,z,rhw;
    DWORD color;
    float u,v;
};
static void MakeQuad(Vertex* v,float w,float h,float u,float t,DWORD color,
                     float x=0,float y=0) {
    for(int i=0;i<4;i++) {
        float right=float(i>>1),bottom=float(i&1);
        v[i]={x+right*w,y+bottom*h,0,1,color,u+right,t+bottom};
    }
}
bool Quad(float w,float h,float u,float v,DWORD color,float x=0,float y=0) {
    Vertex q[4];
    MakeQuad(q,w,h,u,v,color,x,y);
    return SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,q,sizeof(Vertex)));
}
bool Bind(Raster& dst,Texture* src) {
    return SUCCEEDED(device->SetTexture(0,nullptr)) &&
           SUCCEEDED(device->SetRenderTarget(0,dst.surface)) &&
           SUCCEEDED(device->SetTexture(0,src));
}
bool Blend(DWORD src,DWORD dst,DWORD op=D3DBLENDOP_ADD) {
    return SUCCEEDED(device->SetRenderState(D3DRS_SRCBLEND,src)) &&
           SUCCEEDED(device->SetRenderState(D3DRS_DESTBLEND,dst)) &&
           SUCCEEDED(device->SetRenderState(D3DRS_BLENDOP,op));
}
bool RadiosityRender(Raster& out,int limit,int strength) {
    // SLUS_215.90 0x32D880. The GS uses FIX / 128. The legacy setting of
    // two D3D draws represents one full GS composite, even in existing CFGs.
    const int gain=std::clamp(int(strength*4*intensity),0,255);
    const int threshold=std::clamp(limit/4,0,128);
    const float params[]={float(threshold),gain*(renderPasses/2.f),0,0};
    if(FAILED(device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1)) ||
       FAILED(device->SetPixelShaderConstantF(0,params,1)) ||
       !Draw(blur[0].surface,blurSize,blurSize,Extract,out.tex)) return false;

    // 0x32DE4C: two pairs of axis/diagonal passes, four independent
    // samples per pass. Do not connect adjacent quads across the target.
    constexpr float step=1.f/blurSize;
    constexpr float offsets[][4]={{step,0,0,step},{step,step,step,-step}};
    for(int i=0;i<filterPasses;i++) {
        if(FAILED(device->SetPixelShaderConstantF(2,offsets[i&1],1)) ||
           !Draw(blur[1-(i&1)].surface,blurSize,blurSize,Filter,blur[i&1].tex)) return false;
    }
    return SUCCEEDED(device->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE)) &&
           Blend(D3DBLEND_ONE,D3DBLEND_ONE) &&
           Draw(out.surface,width,height,Add,blur[filterPasses&1].tex) &&
           SUCCEEDED(device->SetPixelShader(nullptr)) &&
           SUCCEEDED(device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1));
}
bool OverlayRender(Surface* target,int limit,int strength,float alpha,float offset,float mix,DWORD tint) {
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
    if(bloom && strength && renderPasses && !RadiosityRender(out,limit,strength)) return false;
    if(FAILED(d->StretchRect(out.surface,nullptr,scene.surface,nullptr,D3DTEXF_NONE)) ||
       !Bind(out,scene.tex) || FAILED(d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE))) return false;
    d->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_POINT);
    d->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
    float u=.5f/width,v=.5f/height;
    if(trails) {
        DWORD a=D3DCOLOR_ARGB(int(alpha*.8f),255,255,255);
        if(!Blend(D3DBLEND_SRCALPHA,D3DBLEND_INVSRCALPHA) ||
           !Quad(width,height,u,v,a,offset,0) ||
           !Quad(width,height,u,v,a,offset,offset) ||
           !Quad(width,height,u,v,a,0,offset)) return false;
    }
    if(colour && (!Blend(D3DBLEND_ONE,D3DBLEND_ONE) || !Quad(width,height,u,v,tint))) return false;
    if(mix>0 && (FAILED(d->SetTexture(0,frames[1-current].tex)) ||
       !Blend(D3DBLEND_SRCALPHA,D3DBLEND_INVSRCALPHA) ||
       !Quad(width,height,u,v,D3DCOLOR_ARGB(int(mix*255+.5f),255,255,255)))) return false;
    return SUCCEEDED(d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE)) &&
           SUCCEEDED(d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1)) &&
           Draw(target,width,height,Blit,out.tex);
}
