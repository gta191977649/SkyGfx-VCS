#pragma once
#include <algorithm>
#include <cmath>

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
// Horizontal camera basis used by the scene reflection material.
inline void GetCameraRight(float x,float y,float* right) {
    const float length=std::hypot(x,y);
    right[0]=length>.0001f ? y/length : 1.f;
    right[1]=length>.0001f ? -x/length : 0.f;
    right[2]=0;
}
// SLUS_215.90 0x39ea58 quantizes the MatFX coefficient before the GS FIX shift.
inline float ReflectionAlpha(float coefficient) {
    if(!std::isfinite(coefficient)) return 0.f;
    return (int(std::clamp(coefficient*.5f,0.f,1.f)*255)>>1)/128.f;
}
}
