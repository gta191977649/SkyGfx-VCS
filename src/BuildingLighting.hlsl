// SLUS_215.90, sector lighting setup at 0x23ee10. c42 and c41 contain
// the anniversary engine's interpolated primary and additive ambient RGB.
float3 LightSector(float3 pre, float3 fallback, out float sector) {
    sector = 0;
    // Only invert a lossless RGB555 expansion. Other colours may belong
    // to full precision atomics. Keep their original lighting path.
    float3 packed = floor(pre * 31.0 + 0.5);
    float3 bytes = floor(pre * 255.0 + 0.5);
    if (any(floor(packed * (255.0 / 31.0)) != bytes)) return fallback;

    sector = 1;
    float3 primary = floor(saturate(ambient) * 255.0);
    float3 offset = floor(saturate(emissive) * 255.0);
    // 0x1cece8, 0x1ced88, then VU1 0x25e938..0x25e978.
    // VIF expands five bits to the high five bits of each byte.
    float3 scale = (primary * (1.0 / 255.0)) * (255.0 / 248.0);
    float3 color = packed * 8.0 * scale + offset * 0.5;
    return floor(min(color, 255.0)) / 255.0;
}

// The VU result is a byte colour. Preserve the seven fractional bits of
// GS MODULATE until the texture product is shifted. Alpha belongs to the
// host material and must keep its existing coverage and blend convention.
float3 ModulateSector(float3 colour, float3 texel) {
    float3 vertex = floor(saturate(colour) * 255.0 + 0.5);
    float3 textureByte = floor(saturate(texel) * 255.0 + 0.5);
    return min(255.0, floor(vertex * textureByte / 128.0)) / 255.0;
}
