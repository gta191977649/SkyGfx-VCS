#pragma once
#include <algorithm>
#include <cmath>

// SLUS_215.90 0x35ca90 and 0x39ea58. Positions in the 128-square map.
// Quantize the camera phase and MatFX FIX before scaling to the PC target.
namespace VehicleLighting {
// 0x1a6b80 stores the truncated peak component for each of the three
// additional directional lights. Equal peaks retain the first lights.
inline int FindLight(int count,const int* peaks,float r,float g,float b) {
    if(count<3) return count;
    int weakest=int(std::max({r,g,b})),slot=-1;
    for(int i=0;i<3;i++) if(peaks[i]<weakest) {
        slot=i;
        weakest=peaks[i];
    }
    return slot;
}
inline int ReflectionPhase(float x,float y) {
    const float a=(x==0 && y==0) ? 0.f : std::atan2(-x,y);
    return int((a*0.15915494f+.5f)*128);
}
inline float ReflectionAlpha(float coefficient) {
    return (int(std::clamp(coefficient*.5f,0.f,1.f)*255)>>1)/128.f;
}
}
