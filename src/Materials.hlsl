// librw supplies row vectors, material properties, fog, and the light list.
// c60 through c63 are private to the duration of a mesh draw.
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
float3 ambient : register(c42); // building multiplier
float4 carParams : register(c42); // native vehicle callback, separate draw
float4 flags : register(c60); // light, textured, prelit, sector lighting (vehicle: vertex alpha)
float4 right : register(c61);

#include "BuildingLighting.hlsl"
#include "ObjectLighting.hlsl"
#include "TextureModulation.hlsl"

struct Output {
    float4 position : POSITION;
    float3 uv : TEXCOORD0;
    float4 diffuse : COLOR0;
    float3 env : TEXCOORD1; // UV and per-material reflection weight
    float2 textureMode : TEXCOORD2; // texture present, calibrated world draw
};
Output Transform(float4 pos,float2 uv) {
    Output o;
    o.position=mul(pos,combined);
    o.uv=float3(uv,min(1,max(fog.w,(o.position.w-fog.y)*fog.z)));
    o.env=0;
    o.textureMode=flags.yw;
    o.diffuse=1;
    return o;
}
Output WorldVS(float4 pos:POSITION,float2 uv:TEXCOORD0,float4 pre:COLOR0) {
    Output o=Transform(pos,uv);
    o.diffuse=pre;
    if(flags.x>0) {
        o.diffuse.rgb=saturate(saturate(pre.rgb)*ambient+saturate(emissive)*0.5);
        if(flags.w>0 && flags.z>0) o.diffuse.rgb=LightSector(pre.rgb,o.diffuse.rgb);
    }
    if(flags.x>0 || flags.w>0) o.diffuse.a*=material.a;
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
    o.env=float3(0.5-0.5*float2(dot(n,right.xyz),n.z),right.w);
    return o;
}
// CarPipe::DiffusePass. The host supplies object ambient in 255ths.
// Both x64 builds upload the interpolated vehicle specColor alpha to c42.y.
float4 matCol : register(c62);
float4 texU : register(c62);
float4 texV : register(c63);
// Rigid VU1 program at 0x2f13d0. The host expands normals before the
// vertex fetch. The first light is coloured just like the local lights.
Output RigidVS(float4 pos:POSITION,float3 normal:NORMAL,float2 uv:TEXCOORD0) {
    Output o=Transform(pos,uv);
    float3 n=normalize(mul(normal,normals));
    float3 direct=0;
    [loop] for(int j=0;j<lightCount.x;j++) {
        int k=j+(int)firstLight;
        if(j<4 && k<8) direct+=max(0.0,dot(n,-lights[k].direction.xyz))*floor(saturate(lights[k].color.rgb)*255.0);
    }
    o.diffuse=float4(LightObject(direct,ambientLight,matCol.rgb),matCol.a);
    o.env=float3(0.5-0.5*float2(dot(n,right.xyz),n.z),right.w);
    return o;
}
Output DiffuseVS(float4 pos:POSITION,float3 normal:NORMAL,float2 uv:TEXCOORD0) {
    Output o=Transform(pos,uv);
    float3 n=normalize(mul(normal,normals));
    float3 c=saturate(ambientLight*(255.0/128.0))*carParams.y*surface.x;
    [loop] for(int j=0;j<lightCount.x;j++) {
        int k=j+(int)firstLight;
        if(j<7 && k<8) {
            float3 col=j==0 ? float3(1,1,1) : lights[k].color.rgb*carParams.y;
            c+=saturate(dot(n,-lights[k].direction.xyz))*surface.z*col;
        }
    }
    o.diffuse=float4(saturate(c),1)*matCol;
    o.env=float3(0.5-0.5*float2(dot(n,right.xyz),n.z),right.w);
    return o;
}
Output BuildingVS(float4 pos:POSITION,float2 uv:TEXCOORD0,float4 pre:COLOR0) {
    float4 st=float4(uv,0,1);
    Output o=Transform(pos,float2(dot(texU,st),dot(texV,st)));
    o.diffuse=pre*right;
    o.diffuse.rgb=o.diffuse.rgb*ambient+emissive*surface.x*(128.0/255.0);
    // Preserve explicitly tinted materials and non-unit surface properties.
    if(flags.w>0 && flags.x>0 && all(right.rgb==1) && surface.x==1)
        o.diffuse.rgb=LightSector(pre.rgb,o.diffuse.rgb);
    return o;
}
sampler2D baseTexture : register(s0);
sampler2D envTexture : register(s1);
float3 fogColor : register(c0);
float4 factor : register(c4);
float4 ApplyFog(Output i,float4 c) {
    return float4(lerp(fogColor,c.rgb,i.uv.z),c.a);
}
// A whole flat panel may sample a single point. Widen that footprint
// to a small neighbourhood on the 128-square map. Keep curved surfaces
// sharp where the UV already changes by at least a texel per pixel.
float3 SampleEnvironment(float2 uv,float2 span) {
    float3 value=tex2Dlod(envTexture,float4(uv,0,0)).rgb;
    float footprint=max(span.x,span.y);
    [branch] if(footprint<1.0) {
        float stepUV=(1.5/128.0)*(1.0-footprint);
        [unroll] for(int y=-1;y<=1;y++)
            [unroll] for(int x=-1;x<=1;x++)
                if(x || y) value+=tex2Dlod(envTexture,float4(uv+float2(x,y)*stepUV,0,0)).rgb;
        value/=9.0;
    }
    return value;
}
// Mix the scene into the paint before fog. Glass coverage and the
// depth split depend only on the base material, never on the scene alpha.
float4 FinishVehicle(Output i,float4 c) {
    float2 span=fwidth(i.env.xy)*128.0;
    [branch] if(i.env.z>0)
        c.rgb=lerp(c.rgb,SampleEnvironment(i.env.xy,span),i.env.z);
    return ApplyFog(i,c);
}
// The texture enable bit belongs to the draw. A white fallback sampler
// would almost double the untextured vertex colour under GS MODULATE.
float4 ModulateSurface(Output i) {
    float4 c=i.diffuse;
    if(i.textureMode.x>0) {
        float4 texel=tex2D(baseTexture,i.uv.xy);
        c.rgb=ModulateRGB(c.rgb,texel.rgb);
        c.a*=texel.a; // Host alpha already spans the full UNORM range.
    }
    return c;
}
float4 WorldPS(Output i):COLOR {
    if(i.textureMode.y>0) return ApplyFog(i,ModulateSurface(i));
    float4 c=i.diffuse;
    if(i.textureMode.x>0) c=saturate(c*tex2D(baseTexture,i.uv.xy)*float4(2,2,2,1));
    return ApplyFog(i,c);
}
float4 BuildingPS(Output i):COLOR {
    if(i.textureMode.y>0) return ApplyFog(i,ModulateSurface(i));
    float4 texel=1;
    if(i.textureMode.x>0) texel=tex2D(baseTexture,i.uv.xy);
    float4 c=saturate(i.diffuse*texel*(255.0/128.0));
    return ApplyFog(i,c);
}
float4 VehiclePS(Output i):COLOR {
    float4 texel=tex2D(baseTexture,i.uv.xy);
    return FinishVehicle(i,i.diffuse*texel*factor);
}
float4 RigidPS(Output i):COLOR {
    return FinishVehicle(i,ModulateSurface(i));
}
float4 RigidPremultipliedPS(Output i):COLOR {
    float4 c=RigidPS(i);
    return float4(c.rgb*c.a,c.a);
}
float4 VehiclePremultipliedPS(Output i):COLOR {
    float4 c=VehiclePS(i);
    // Fog is part of the source colour and must respect coverage too.
    return float4(c.rgb*c.a,c.a);
}
float4 ReflectionPS(Output i):COLOR {
    float4 c=tex2D(envTexture,i.env.xy);
    // A GS FIX blend takes its weight from the material alone.
    return float4(c.rgb,lerp(1.0,c.a,factor.r)*factor.a);
}
