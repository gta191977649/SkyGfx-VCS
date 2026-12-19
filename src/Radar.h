#pragma once
#include "RenderTypes.h"
#include <cstddef>

class CRadar {
public:
    // Anniversary Im2D vertices at the map tile submission (0x850880 in fast_fix2).
    struct Vertex { float xyzw[4]; DWORD colour; float uv[2]; };
    static_assert(sizeof(Vertex)==28 && offsetof(Vertex,colour)==16);
    using Draw=int (*)(int,Vertex*,int);
    using SetState=int (*)(int,uintptr_t);
    // SLUS_215.90: 0x31bd58 initializes the steady HUD alpha. 0x110eec
    // copies it to radar+0x1ad0 and 0x1171a8 passes it to both tile paths.
    static constexpr BYTE normalAlpha=0xd1;
    static int DrawRadarSection(Vertex* vertices,int count,bool selected,SetState state,Draw draw) {
        constexpr int triangleFan=5, vertexAlphaEnable=12;
        // The original caller disables vertex alpha and supplies space for eight vertices.
        if(!selected || !vertices || count<3 || count>8) return draw(triangleFan,vertices,count);
        Vertex tile[8];
        for(int i=0;i<count;i++) {
            if((vertices[i].colour>>24)!=255) return draw(triangleFan,vertices,count);
            tile[i]=vertices[i];
            tile[i].colour=(tile[i].colour&0xffffffu)|(DWORD(normalAlpha)<<24);
        }
        state(vertexAlphaEnable,1);
        int result=draw(triangleFan,tile,count);
        state(vertexAlphaEnable,0);
        return result;
    }
};
