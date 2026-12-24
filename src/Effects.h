#pragma once

// SLUS_215.90 CExplosion::Update (0x2e23a0). Only intercept the two
// FLAME submissions in the Molotov branch. Keep collision and fire damage
// in the game, including the original step-seven upward velocities.
namespace CExplosion {
constexpr int GetFlameCount(float radius) { return int(radius)*30; }
float GetFlameAngle() {
    const auto random=Call<unsigned short>(0x3a33ac);
    return Transparency::Active() ? BYTE(random)*0.02453125f : random/256.f*6.28f;
}
template<bool ring>
void* AddFlame(BYTE* frame,void*,void* velocity,void* entity,float size,
               const void* colour,int spin,int angle,int sprite,int life) {
    constexpr uint32_t yellow=0x1e00ffff;
    if(Transparency::Active()) {
        // The host rounds after multiplying. Skip excess submissions
        // without replacing the host loop or its position calculations.
        if constexpr(ring) {
            if(Field<int>(frame,0x1a4)>=GetFlameCount(Field<float>(frame,0x184)))
                return nullptr;
        }
        colour=&yellow;
    }
    return Call<void*>(0x3ab1bf,13,frame+(ring ? 0x1e8 : 0x218),velocity,entity,
                       size,colour,spin,angle,sprite,life);
}
}

namespace C3dMarkers {
// The type-one branch of Render (0x16c020) reads the current pulsing
// radius each frame. Preserve the native ID, colour and visibility checks.
void RegisterCorona(BYTE* frame,uintptr_t,uintptr_t,uintptr_t,BYTE alpha,void* position,
                    float size,float range,BYTE texture,BYTE flare,BYTE reflection,
                    BYTE obstacles,BYTE streak,float angle,BYTE distant,float nearClip) {
    auto marker=Field<BYTE*>(frame,0xe0)+Field<int>(frame,4)*0x90;
    if(Transparency::Active()) {
        size=Field<float>(marker,0x80)*2.2f;
        alpha=132;
    }
    Call(0x3a4455,unsigned(uintptr_t(marker)),marker[0x6c],marker[0x6d],marker[0x6e],
         alpha,position,size,range,texture,flare,reflection,obstacles,streak,angle,distant,nearClip);
}
}
