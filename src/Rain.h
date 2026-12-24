#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "Sun.h"

namespace Rain {
using Point=TimeCycle::Direction;
struct Emission {
    double remainder=0;
    int Advance(float ticks) {
        if(!(ticks>=0 && ticks<30)) { remainder=0; return 1; }
        remainder+=ticks;
        const int count=int(std::floor(remainder+.5));
        remainder-=count;
        return count;
    }
};
struct Vertex {
    Point position,normal;
    uint32_t colour;
    float u,v;
};
static_assert(sizeof(Vertex)==0x24);

// CWeather::RenderOneRainStreak, EE 0x3e4bd0. The camera supplies only
// its position. The strip stays upright as the player looks up or rolls.
inline void SetStreak(Vertex* v,Point camera) {
    const auto p=v[2].position;
    float x=p.x-camera.x,y=p.y-camera.y;
    const float length=std::sqrt(x*x+y*y);
    if(length>0) { x/=length; y/=length; }
    else { x=1; y=0; }
    const float z=11.f/std::sqrt(1.f+.01f*(x*x+y*y));
    v[0].position={p.x-.1f*x*z,p.y-.1f*y*z,p.z+z};
    v[1].position={p.x+9.f*y,p.y-9.f*x,p.z};
    v[3].position={p.x-9.f*y,p.y+9.f*x,p.z};
    v[4].position={p.x+.1f*x*z,p.y+.1f*y*z,p.z-z};
    // Host blue is the unscaled integer intensity. The EE saturates
    // the blue channel before multiplying red and green by 170/256.
    const uint32_t blue=std::min(255u,(v[2].colour&255u)*7/2);
    const uint32_t grey=blue*170/256;
    v[2].colour=0xff000000u|grey*0x10100u|blue;
}
}
