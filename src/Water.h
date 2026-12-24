#pragma once
#include <cstdint>

class CWaterLevel {
public:
    // SLUS_215.90 0x270830..0x270960. The input has already been
    // truncated to a byte. The height is camera world Z, not depth.
    static std::uint8_t GetWaterAlpha(std::uint8_t alpha,float cameraZ) {
        if(alpha<200) alpha=200;
        if(cameraZ>35.f) return 255;
        if(cameraZ>15.f) {
            const float amount=(cameraZ-15.f)/20.f;
            alpha=std::uint8_t(alpha+int((255-alpha)*amount));
        }
        return alpha;
    }

    // 0x2EC3C4 packs alpha >> 1 into GS ALPHA_1.FIX. The anniversary
    // renderer uses SRCALPHA, so encode FIX/128 in its 8-bit vertices.
    static constexpr std::uint8_t GetBlendAlpha(std::uint8_t alpha) {
        return std::uint8_t(((alpha>>1)*255+64)/128);
    }
};
