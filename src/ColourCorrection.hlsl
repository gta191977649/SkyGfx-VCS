// CPostEffects::DrawFinalEffects matrix convention. Both PCSX2 targets
// preserve full-range RGB. No video pedestal, boosted chroma or extra gamma.
float4 GradeDisplay(float2 uv : TEXCOORD0) : COLOR {
    float4 pixel=tex2D(scene,uv);
    float y=dot(pixel.rgb,float3(.299,.587,.114));
    float cb=dot(pixel.rgb,float3(-.168736,-.331264,.5));
    float cr=dot(pixel.rgb,float3(.5,-.418688,-.081312));
    float3 residual=float3(1.402*cr,-.344136*cb-.714136*cr,1.772*cb);
    // The old unexpanded preview remains available for comparison tests.
    float3 studio=(16.0+219.0*y+224.0*residual)/255.0;
    float3 display=lerp(y+residual,studio,weights.x);
    return float4(display,pixel.a);
}
