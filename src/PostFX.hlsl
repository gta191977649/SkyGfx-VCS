// PSP and PC already have native colour processing and bloom.
sampler2D scene : register(s0);
sampler2D previous : register(s2);
float4 weights : register(c0);
float4 shift : register(c2);

float4 Compose(float2 uv : TEXCOORD0) : COLOR {
    float3 base = tex2D(scene,uv).rgb;
    float2 p = uv - shift.xy;
    float2 valid = step(0,p) * step(p,1);
    float3 rgb = lerp(base, tex2D(scene,float2(p.x,uv.y)).rgb, weights.z*valid.x);
    rgb = lerp(rgb, tex2D(scene,p).rgb, weights.z*valid.x*valid.y);
    rgb = lerp(rgb, tex2D(scene,float2(uv.x,p.y)).rgb, weights.z*valid.y);
    rgb = saturate(rgb);
    return float4(lerp(rgb,tex2D(previous,uv).rgb,weights.w),1);
}
float4 Copy(float2 uv : TEXCOORD0) : COLOR { return tex2D(scene,uv); }

// Each strip in 0x32d480 uses RGB=0x13. The GS truncates each
// modulated texture sample before adding it.
float3 SampleLight(float2 uv) {
    float3 rgb = floor(tex2D(scene,uv).rgb * 255.0 + 0.5);
    return floor(rgb * (19.0 / 128.0));
}
float4 stripEnd : register(c3);
float3 JoinStrips(float2 uv,float2 right,float2 left) {
    // The previous pair is at x=256, the next pair at x=0. ST starts
    // at +8/16 texel and the GS point-samples at integer pixel positions.
    float column=floor(uv.x*256.0);
    float2 offset=floor(0.5+lerp(left,right,column/256.0));
    return SampleLight(uv+offset/256.0);
}
float4 FilterLight(float2 uv : TEXCOORD0) : COLOR {
    // 0x32d258 writes PRIM=0x5c once. The four GIF packets use XYZ2
    // with PRE clear. Three return spans remain part of this same strip.
    float3 sum = SampleLight(uv+weights.xy/256.0) + SampleLight(uv+weights.zw/256.0)
               + SampleLight(uv+stripEnd.xy/256.0) + SampleLight(uv+stripEnd.zw/256.0)
               + JoinStrips(uv,weights.xy,weights.zw)
               + JoinStrips(uv,weights.zw,stripEnd.xy)
               + JoinStrips(uv,stripEnd.xy,stripEnd.zw);
    return float4(sum / 255.0, 1);
}
float4 AddLight(float2 uv : TEXCOORD0) : COLOR {
    float3 rgb = floor(tex2D(scene,uv).rgb * 255.0 + 0.5);
    return float4(floor(rgb * weights.x) / 255.0, 1);
}

#include "ColourFilter.hlsl"
#include "ColourCorrection.hlsl"
