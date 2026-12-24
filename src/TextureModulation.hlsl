// The VU result is a byte colour. Preserve the seven fractional bits of
// GS MODULATE until the texture product is shifted. Alpha belongs to the
// host material and must keep its existing coverage and blend convention.
float3 ModulateRGB(float3 colour, float3 texel) {
    float3 vertex = floor(saturate(colour) * 255.0 + 0.5);
    float3 textureByte = floor(saturate(texel) * 255.0 + 0.5);
    return min(255.0, floor(vertex * textureByte / 128.0)) / 255.0;
}
