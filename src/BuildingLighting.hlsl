// SLUS_215.90, sector lighting setup at 0x23ee10. c42 and c41 contain
// the anniversary engine's interpolated primary and additive ambient RGB.
float3 LightSector(float3 pre, float3 fallback) {
    // Only invert a lossless RGB555 expansion. Other colours may belong
    // to full precision atomics. Keep their original lighting path.
    float3 packed = floor(pre * 31.0 + 0.5);
    float3 bytes = floor(pre * 255.0 + 0.5);
    if (any(floor(packed * (255.0 / 31.0)) != bytes)) return fallback;

    float3 primary = floor(saturate(ambient) * 255.0);
    float3 offset = floor(saturate(emissive) * 255.0);
    // 0x1cece8, 0x1ced88, then VU1 0x25e938..0x25e978.
    // VIF expands five bits to the high five bits of each byte.
    float3 scale = (primary * (1.0 / 255.0)) * (255.0 / 248.0);
    float3 color = packed * 8.0 * scale + offset * 0.5;
    return floor(min(color, 255.0)) / 255.0;
}
