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
bool SetBlendFactor(int value) {
    return SUCCEEDED(device->SetRenderState(D3DRS_BLENDFACTOR,D3DCOLOR_XRGB(value,value,value)));
}
bool Radiosity(Raster& out,int limit,int strength) {
    constexpr float w=blurWidth,h=blurHeight;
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
       !SetBlendFactor(std::clamp(int(strength*4*intensity),0,255))) return false;
    for(int i=0;i<renderPasses;i++)
        if(!Quad(width,height,.5f/width,.5f/height,0xffffffff)) return false;
    return true;
}
bool BlurOverlay(Surface* target,int limit,int strength,int alpha,int offset,float mix,DWORD tint) {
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
    if(bloom && strength && renderPasses && !Radiosity(out,limit,strength)) return false;
    if(FAILED(d->StretchRect(out.surface,nullptr,scene.surface,nullptr,D3DTEXF_NONE)) ||
       !Bind(out,scene.tex) || FAILED(d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE))) return false;
    // Keep linear sampling and use the same post-radiosity snapshot for
    // all three offset draws and the additive colour filter.
    float u=.5f/width,v=.5f/height;
    if(trails) {
        if(!Blend(D3DBLEND_BLENDFACTOR,D3DBLEND_INVBLENDFACTOR) ||
           !SetBlendFactor(int(alpha*.8f)) ||
           !Quad(width,height,u,v,0xffffffff,offset,0) ||
           !Quad(width,height,u,v,0xffffffff,offset,offset) ||
           !Quad(width,height,u,v,0xffffffff,0,offset)) return false;
    }
    if(colour && (!Blend(D3DBLEND_ONE,D3DBLEND_ONE) || !Quad(width,height,u,v,tint))) return false;
    if(mix>0 && (FAILED(d->SetTexture(0,frames[1-current].tex)) ||
       !Blend(D3DBLEND_BLENDFACTOR,D3DBLEND_INVBLENDFACTOR) ||
       !SetBlendFactor(int(mix*255+.5f)) ||
       !Quad(width,height,u,v,0xffffffff))) return false;
    return SUCCEEDED(d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE)) &&
           SUCCEEDED(d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1)) &&
           Draw(target,width,height,Blit,out.tex);
}
