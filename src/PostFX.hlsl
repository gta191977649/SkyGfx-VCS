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

// PS2 radiosity. Convert UNORM samples back to bytes before the GS
// integer multiply. A GS modulation or blend factor of 128 is unity.
float3 SampleByte(float2 uv) {
    return floor(tex2D(scene,uv).rgb * 255.0 + 0.5);
}

float4 BrightPass(float2 uv : TEXCOORD0) : COLOR {
    // ALPHA 0x62: Cd + ((0 - 255) * FIX >> 7).
    float subtract = floor(-255.0 * weights.x / 128.0);
    return float4(max(0, SampleByte(uv) + subtract) / 255.0, 1);
}

float3 Tap(float2 uv) {
    // 0x32D480 writes RGB 0x13 to RGBAQ for each additive strip.
    return floor(SampleByte(uv) * 19.0 / 128.0);
}

float4 FilterPass(float2 uv : TEXCOORD0) : COLOR {
    float3 sum = Tap(uv - shift.xy) + Tap(uv + shift.xy)
               + Tap(uv - shift.zw) + Tap(uv + shift.zw);
    return float4(sum / 255.0, 1);
}

float4 AddLight(float2 uv : TEXCOORD0) : COLOR {
    // ALPHA 0x68: Cd + (Cs * FIX >> 7). D3D adds Cd after shading.
    return float4(floor(SampleByte(uv) * weights.y / 128.0) / 255.0, 1);
}
