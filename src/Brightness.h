#pragma once
#include <algorithm>
#include <cstdint>

// Display preferences (SLUS_215.90, 0x2ae8c8, 0x2abc88, 0x2af110).
// The console slider has eight intervals. Keep its units out of the
// anniversary settings file, which represents twelve intervals of 32.
class CBrightness {
public:
    static constexpr int Minimum=140, Maximum=436, Default=288, Step=37;
    static constexpr int Steps=(Maximum-Minimum)/Step;
    explicit constexpr CBrightness(int value=Default)
        : value(Minimum+Step*((std::clamp(value,Minimum,Maximum)-Minimum+Step/2)/Step)) {}
    constexpr int Value() const { return value; }
    constexpr float Position() const { return float(value-Minimum)/(Maximum-Minimum); }
    constexpr CBrightness Adjust(int direction) const {
        return CBrightness(value+Step*std::clamp(direction,-1,1));
    }

    // 0x1a6310. The active directional light is submitted before the
    // brightness adjustment. Only its cached colour uses the new ambient.
    static void SetLightsWithTimeOfDayColour(int level,float* world,float* objects,float* directional) {
        if(level<=256) return;
        const float x=level*(1.f/256.f)-1.f;
        const float objectGain=1.f+(x+x)*.6f;
        const float worldGain=1.f+x*1.8000001f;
        for(int i=0;i<3;++i) {
            world[i]=std::min(1.f,world[i]*worldGain);
            objects[i]=std::min(1.f,objects[i]*objectGain);
            directional[i]=std::min(1.f,world[i]*objectGain);
        }
    }

    // 0x21d068. Brightness and the camera fade share one rectangle.
    // A white camera flash is drawn separately by the original renderer.
    struct Colour { uint8_t r,g,b,a; };
    static constexpr Colour Fade(int level,Colour colour,bool white) {
        const int b=std::clamp(level,50,256);
        const int f=white ? 0 : colour.a;
        const int denominator=f+256-b;
        if(!denominator) return {};
        const int base=std::max(0,255-(((256-f)*b)>>8));
        return {uint8_t(colour.r*f/denominator),uint8_t(colour.g*f/denominator),
                uint8_t(colour.b*f/denominator),uint8_t(std::min(255,base+int(base*.234375f)))};
    }
    // 0x1ac5ec, the renderer's type 4 overlay.
    static constexpr int Overlay(int b) { return std::clamp(b-(b<256 ? 130 : 90),16,200); }
private:
    int value;
};
