// aap SkyGfx, ScreenFX::AVColourCorrection. Chroma is signed and centred on zero.
// Apply the video pedestal to luma only, then clamp at the RGB output.
float4 GradeDisplay(float2 uv : TEXCOORD0) : COLOR {
    float4 pixel=tex2D(scene,uv);
    float y=dot(pixel.rgb,float3(.299,.587,.114))*(219.0/255.0)+16.0/255.0;
    float cb=dot(pixel.rgb,float3(-.168736,-.331264,.5))*1.23;
    float cr=dot(pixel.rgb,float3(.5,-.418688,-.081312))*1.23;
    float3 residual=float3(1.402*cr,-.344136*cb-.714136*cr,1.772*cb);
    return float4(saturate(y+residual),pixel.a);
}
