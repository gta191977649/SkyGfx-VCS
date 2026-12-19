#pragma once
#include <cmath>

// SLUS_215.90, CTimeCycle::Update at 0x1cd780..0x1cd8d8.
// Compute the shared vector before the game's normalization. The time
// remapping also affects directional lights, shadows and sun visibility.
namespace TimeCycle {
struct Direction { float x,y,z; };
inline Direction SunDirection(int hour,int minute,int second) {
    float t=hour*60.f+minute+second*(1.f/60.f);
    constexpr float degrees=0.017453294f; // 0x3c8efa36
    if(t>=360 && t<720)
        t=360+360*(1-std::cos((t-360)*.25f*degrees));
    else if(t>=720 && t<1080)
        t=720+360*std::sin((t-720)*.25f*degrees);
    const float angle=t*(.25f*degrees);
    return {std::sin(angle),1.f,.4f-std::cos(angle)};
}
}
