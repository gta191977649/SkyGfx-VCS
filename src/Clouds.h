#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// SLUS_215.90 CClouds::Render (0x18ce80). Distances are measured on the
// 640 x 448 drawing surface, before the display aspect ratio is applied.
namespace Clouds {
struct Colour {
    uint8_t r,g,b;
    Colour Scale(float k) const {
        return {uint8_t(r*k),uint8_t(g*k),uint8_t(b*k)};
    }
    Colour Illuminate(float h) const {
        float k=1.f-h;
        return {uint8_t(r*k+255.f*h),uint8_t(g*k+190.f*h),uint8_t(b*k+190.f*h)};
    }
};

struct Weather {
    float fog,coverage,extraSun;
    float LowCloudIntensity() const { return 1.f-std::max({fog,coverage,extraSun}); }
    uint8_t FluffyCloudAlpha() const { return uint8_t(160.f-160.f*std::max(fog,extraSun)); }
    bool Valid() const {
        return fog>=0 && fog<=1 && coverage>=0 && coverage<=1 && extraSun>=0 && extraSun<=1;
    }
};

// 0x2f9e70 projects through the EE matrix at 0x520a00. The normal
// camera in SLUS_215.90 uses a 70 degree horizontal field (0x487484)
// and 4:3 aspect (0x487488). Only remap the corresponding stock lens.
// Scripted lenses retain their own field before host widescreen adjustment.
struct Projection {
    float x,y;
    // The gameplay camera can move by one float around its base field.
    // Keep its reference focal-length ratio through zoom and speed changes.
    // A scripted camera bypasses the host widescreen conversion.
    static Projection CloudScale(float width,float height,float aspect,
                                 float field,float adjusted,float stock,bool scripted) {
        constexpr float halfDegrees=3.14159265f/360.f;
        float ratio=std::tan(adjusted*halfDegrees)/std::tan(field*halfDegrees);
        if(!scripted) ratio*=std::tan(stock*halfDegrees)/std::tan(70.f*halfDegrees);
        return {640.f*ratio/width,448.f*ratio*(4.f/3.f)/(height*aspect)};
    }
    // EE 0x39fc48 uses 640 / (4:3) and 448 per unit of reciprocal
    // depth. Map those extents through the same lens as centre deltas.
    Projection SpriteScale(float reciprocal) const {
        return {480.f*reciprocal/x,448.f*reciprocal/y};
    }
    static Projection ScreenScale(float width,float height,float aspect,
                                  float field,float adjusted,float stock) {
        constexpr float halfDegrees=3.14159265f/360.f;
        float reference=field==stock ? 70.f : field;
        float ratio=std::tan(adjusted*halfDegrees)/std::tan(reference*halfDegrees);
        return {640.f*ratio/width,448.f*ratio*(4.f/3.f)/(height*aspect)};
    }
};

struct SunLight {
    float intensity,angle;
    bool blocked;
    uint8_t red;
};

inline SunLight GetSunLight(Weather weather,float dx,float dy,float roll) {
    if(!weather.FluffyCloudAlpha()) return {};
    float distance=std::sqrt(dx*dx+dy*dy);
    if(!(distance<480.f)) return {};
    float h=(1.f-distance*(1.f/480.f))*(1.f-std::max(weather.fog,weather.coverage));
    SunLight light{h,0,distance<64.f,0};
    if(distance<213.f && h>0) {
        float angle=std::atan2(dy,dx);
        if(angle<0) angle+=6.2831855f;
        light.angle=1.7f-angle+roll;
        light.red=uint8_t(h*200.f);
    }
    return light;
}

// Retain the sub-ULP part of each normalized displacement. The game
// exposes a float angle, so summing directly into it loses more motion
// at high refresh rates, particularly after long sessions.
struct Drift {
    double remainder=0;
    float Advance(float angle,float increment) {
        const double next=angle+(remainder+increment);
        const float stored=float(next);
        remainder=next-stored;
        return stored;
    }
};

// Quantize the rate once in the reference time domain (0x18cd88,
// 0x30c984), then integrate it in game time. Carry sub-unit motion so
// a fractional tick advances even when no whole tick has elapsed.
struct Rotation {
    double remainder=0;
    uint32_t Advance(uint32_t current,float wind,float ticks) {
        if(!(ticks>0)) return current;
        constexpr float step=50.f/30.f; // CTimer time units per reference update
        const auto rate=uint32_t((step*wind*.5f+.3f)*60.f);
        const double delta=remainder+double(rate)*ticks;
        const double units=std::floor(delta+.5);
        remainder=delta-units;
        return current+uint32_t(units);
    }
};

inline float GetRotation(uint32_t individual,float roll) {
    // 0x18da5c..0x18dacc, immediate 0x38c8f5c3.
    return float(individual & 0xffff)*(6.28f/65536.f)+roll;
}
}
