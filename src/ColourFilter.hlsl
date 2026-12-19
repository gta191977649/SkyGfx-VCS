// SLUS_215.90 0x1ed220, 0x40c4b8 and 0x2f0360.
// Work in byte units until the last write. The three shifted draws use the
// same snapshot, but each blend sees the previous draw as its destination.
sampler2D colourTexture : register(s1);
float4 displacement : register(c1);

float3 ReadBytes(sampler2D tex,float2 uv) {
    return floor(tex2D(tex,uv).rgb * 255.0 + 0.5);
}
float3 WhiteSprite(float3 rgb) {
    return floor(rgb * (127.0 / 128.0));
}
float4 CopyColour(float2 uv : TEXCOORD0) : COLOR {
    return float4(WhiteSprite(ReadBytes(scene,uv)) / 255.0,1);
}
float3 MixSprite(float3 dst,float3 src,float fix) {
    return dst + floor((src - dst) * (fix / 128.0));
}
float3 Smear(float3 dst,float2 uv) {
    float3 src=WhiteSprite(ReadBytes(colourTexture,uv));
    return all(uv>=0) ? MixSprite(dst,src,weights.w) : dst;
}
float4 ApplyColour(float2 uv : TEXCOORD0) : COLOR {
    float3 dst=ReadBytes(scene,uv);
    float2 p=uv-displacement.xy;
    if(weights.w>0) {
        dst=Smear(dst,float2(p.x,uv.y));
        dst=Smear(dst,p);
        dst=Smear(dst,float2(uv.x,p.y));
    }
    // ALPHA 0x68 with FIX 128 adds the tinted snapshot once.
    float3 tint=floor(ReadBytes(colourTexture,uv) * (weights.xyz / 128.0));
    dst=min(255.0,dst+tint);
    if(displacement.z>0)
        dst=MixSprite(dst,WhiteSprite(ReadBytes(previous,uv)),displacement.z);
    return float4(dst / 255.0,1);
}
