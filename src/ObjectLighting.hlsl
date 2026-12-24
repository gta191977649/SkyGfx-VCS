// Both skinned and rigid objects use the same light upload and GS texture
// product. Inputs already include brightness and distance attenuation.
float3 ObjectAmbient(float3 ambient) {
    return min(255.0,floor(1.6*floor(saturate(ambient)*255.0)));
}
float3 LightObject(float3 direct,float3 ambient,float3 material) {
    float3 scale=floor(material*255.0+0.5)*(1.0/510.0);
    return floor(min(255.0,direct*scale+ObjectAmbient(ambient)*scale))/255.0;
}
