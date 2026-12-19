#pragma once
#include "RenderTypes.h"

struct CBuildingPipeline {
    struct Material {
        bool reference,lit,prelit,textured,calibrated;
        BYTE color[4];
        float uv[8];
    };
    IDirect3DVertexShader9 *world,*building;
    Shader *base,*modulate;
    using DrawMesh=void (*)(BYTE*,BYTE*);
    static bool IsEnabled(int style,bool world,bool trailsEnabled,bool calibrated);
    bool Render(Device*,const Material&,BYTE*,BYTE*,DrawMesh) const;
};
