// Screen-space VCS passes, based on the project's vcsPost.fx.
sampler2D scene : register(s0);
sampler2D glow : register(s1);
sampler2D previous : register(s2);
float4 weights : register(c0); // threshold, bloom gain, offset blend, history blend
float4 tint : register(c1);
float4 shift : register(c2);

float4 Threshold(float2 uv : TEXCOORD0) : COLOR {
    return float4(saturate(tex2D(scene, uv).rgb - weights.x), 1);
}

float4 Blur(float2 uv : TEXCOORD0, bool diagonal) {
    float2 step = float2(1.0/256.0,1.0/128.0);
    float2 a = diagonal ? -step : float2(-step.x,0);
    float2 b = diagonal ? float2(step.x,-step.y) : float2(step.x,0);
    float2 c = diagonal ? -b : float2(0,-step.y);
    float2 d = diagonal ? step : float2(0,step.y);
    float3 sum = tex2D(scene,uv+a).rgb + tex2D(scene,uv+b).rgb
               + tex2D(scene,uv+c).rgb + tex2D(scene,uv+d).rgb;
    // Three additional strips between the four offset quads.
    sum += tex2D(scene,uv+lerp(b,a,uv.x)).rgb;
    sum += tex2D(scene,uv+lerp(c,b,uv.x)).rgb;
    sum += tex2D(scene,uv+lerp(d,c,uv.x)).rgb;
    return float4(sum*(36.0/255.0),1);
}
float4 Cross(float2 uv : TEXCOORD0) : COLOR { return Blur(uv,false); }
float4 Diagonal(float2 uv : TEXCOORD0) : COLOR { return Blur(uv,true); }

float3 Lit(float2 uv) {
    return saturate(tex2D(scene,uv).rgb + tex2D(glow,uv).rgb*weights.y);
}
float4 Compose(float2 uv : TEXCOORD0) : COLOR {
    float3 base = Lit(uv);
    float2 p = uv - shift.xy;
    float2 valid = step(0,p) * step(p,1);
    float3 rgb = lerp(base, Lit(float2(p.x,uv.y)), weights.z*valid.x);
    rgb = lerp(rgb, Lit(p), weights.z*valid.x*valid.y);
    rgb = lerp(rgb, Lit(float2(uv.x,p.y)), weights.z*valid.y);
    rgb = saturate(rgb + base*tint.rgb);
    return float4(lerp(rgb,tex2D(previous,uv).rgb,weights.w),1);
}
float4 Copy(float2 uv : TEXCOORD0) : COLOR { return tex2D(scene,uv); }
