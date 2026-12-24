// Skinned mesh registers supplied by the anniversary renderer.
row_major float4x4 combined : register(c0);
row_major float4x4 world : register(c4);
row_major float3x3 normalMat : register(c8);
float4 material : register(c12);
float4 fog : register(c14);
float3 ambient : register(c15);
float3 first : register(c16);
struct Light { float4 colour, position, direction; };
Light lights[8] : register(c17);
float4 bones[192] : register(c41);
int4 directionalCount : register(i0);
int4 pointCount : register(i1);
int4 spotCount : register(i2);

struct Skin {
    float4 position : POSITION;
    float2 uv : TEXCOORD0;
    float4 colour : COLOR0;
    float4 weights : BLENDWEIGHT;
    float4 indices : BLENDINDICES;
};
struct Vertex {
    float4 position : POSITION;
    float3 uv : TEXCOORD0;
    float4 colour : COLOR0;
};
float3 TransformBone(float4 p,int k) {
    return float3(dot(p,bones[k]),dot(p,bones[k+1]),dot(p,bones[k+2]));
}

#include "ObjectLighting.hlsl"
#include "TextureModulation.hlsl"

// Retain the host distance and cone attenuation for its local lights.
float3 LocalLight(Light l,float3 p,float3 n,bool spot) {
    float3 delta=p-l.position.xyz;
    float distance=length(delta);
    float3 dir=normalize(delta);
    float k=max(0.0,-dot(n,dir))*saturate(1.0-distance/l.colour.w);
    if(spot) {
        float cone=(dot(dir,l.direction.xyz)+l.position.w)/(1.0+l.position.w);
        k*=cone<0 ? 0 : max(cone,l.direction.w);
    }
    return k*floor(saturate(l.colour.rgb)*255.0);
}

Vertex ShadeSkin(Skin v,float3 normal,bool lit,bool mixed) {
    int4 k=int4(v.indices*3);
    float3 p=TransformBone(v.position,k.y)*v.weights.y;
    p+=TransformBone(v.position,k.x)*v.weights.x;
    p+=TransformBone(v.position,k.z)*v.weights.z;
    p+=TransformBone(v.position,k.w)*v.weights.w;
    float3 light=0;
    if(lit) {
        // VU1 uses only the first bone for normals, without normalization.
        float3 n=mul(TransformBone(float4(normal,0),k.x),normalMat);
        [loop] for(int j=0;j<directionalCount.x;j++) {
            Light l=lights[int(first.x)+j];
            if(j<4) light+=max(0.0,-dot(n,l.direction.xyz))*floor(saturate(l.colour.rgb)*255.0);
        }
        if(mixed) {
            float3 wp=mul(float4(p,1),world).xyz;
            [loop] for(int i=0;i<pointCount.x;i++)
                light+=LocalLight(lights[int(first.y)+i],wp,n,false);
            [loop] for(int s=0;s<spotCount.x;s++)
                light+=LocalLight(lights[int(first.z)+s],wp,n,true);
        }
    }
    Vertex o;
    o.position=mul(float4(p,1),combined);
    o.uv=float3(v.uv,min(1,max(fog.w,(o.position.w-fog.y)*fog.z)));
    // VU1 0x27f8..0x2b40. Keep GS vertex bytes until texture modulation.
    o.colour=float4(LightObject(light,ambient,material.rgb),v.colour.a*material.a);
    return o;
}
Vertex PedAmbientVS(Skin v) { return ShadeSkin(v,0,false,false); }
Vertex PedDirectionalVS(Skin v,float3 n:NORMAL) { return ShadeSkin(v,n,true,false); }
Vertex PedMixedVS(Skin v,float3 n:NORMAL) { return ShadeSkin(v,n,true,true); }

sampler2D baseTexture : register(s0);
float3 fogColour : register(c0);
float4 PedPS(float3 uv:TEXCOORD0,float4 colour:COLOR0) : COLOR {
    float4 texel=tex2D(baseTexture,uv.xy);
    float3 rgb=ModulateRGB(colour.rgb,texel.rgb);
    return float4(lerp(fogColour,rgb,uv.z),texel.a*colour.a);
}
