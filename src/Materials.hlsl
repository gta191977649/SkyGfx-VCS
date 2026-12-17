// librw supplies row vectors, material properties, fog, and the light list.
// c60/c61 are private to the duration of a mesh draw.
row_major float4x4 combined : register(c0);
row_major float3x3 normals : register(c8);
float4 material : register(c12);
float4 surface : register(c13);
float4 fog : register(c14);
float3 ambientLight : register(c15);
float firstLight : register(c16);
struct Light { float4 color, position, direction; };
Light lights[8] : register(c17);
int4 lightCount : register(i0);
float3 emissive : register(c41);
float3 ambient : register(c42);
float4 flags : register(c60); // light, textured, prelit, vertex alpha
float4 right : register(c61);

struct Output {
    float4 position : POSITION;
    float3 uv : TEXCOORD0;
    float4 diffuse : COLOR0;
    float2 env : TEXCOORD1;
};
Output Transform(float4 pos,float2 uv) {
    Output o;
    o.position=mul(pos,combined);
    o.uv=float3(uv,min(1,max(fog.w,(o.position.w-fog.y)*fog.z)));
    o.env=0;
    o.diffuse=1;
    return o;
}
Output WorldVS(float4 pos:POSITION,float2 uv:TEXCOORD0,float4 pre:COLOR0) {
    Output o=Transform(pos,uv);
    o.diffuse=pre;
    if(flags.x>0) {
        o.diffuse.rgb=saturate(saturate(pre.rgb)*ambient+saturate(emissive)*0.5);
        o.diffuse.a*=material.a;
    }
    o.env.x=flags.y;
    return o;
}
Output VehicleVS(float4 pos:POSITION,float3 normal:NORMAL,float2 uv:TEXCOORD0,float4 pre:COLOR0) {
    Output o=Transform(pos,uv);
    float3 n=mul(normal,normals);
    float3 c=flags.z*pre.rgb;
    if(flags.x>0) {
        c+=ambientLight*surface.x;
        [loop] for(int i=0;i<lightCount.x;i++) {
            int index=i+(int)firstLight;
            c+=max(0,dot(n,-lights[index].direction.xyz))*lights[index].color.rgb*surface.z;
        }
    }
    o.diffuse=float4(saturate(c),flags.w>0 ? pre.a : 1);
    // Transform world normals directly into the level camera basis.
    o.env=0.5-0.5*float2(dot(n,right.xyz),n.z);
    return o;
}
sampler2D baseTexture : register(s0);
sampler2D envTexture : register(s1);
float3 fogColor : register(c0);
float4 factor : register(c4);
float4 WorldPS(Output i):COLOR {
    float4 c=i.diffuse;
    if(i.env.x>0) c=saturate(c*tex2D(baseTexture,i.uv.xy)*float4(2,2,2,1));
    return float4(lerp(fogColor,c.rgb,i.uv.z),c.a);
}
float4 VehiclePS(Output i):COLOR {
    float4 c=i.diffuse*tex2D(baseTexture,i.uv.xy)*factor;
    return float4(lerp(fogColor,c.rgb,i.uv.z),c.a);
}
float4 ReflectionPS(Output i):COLOR {
    float4 c=tex2D(envTexture,i.env);
    return float4(c.rgb,c.a*factor.a);
}
