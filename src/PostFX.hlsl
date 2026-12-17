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
