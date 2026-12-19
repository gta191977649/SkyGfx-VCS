#pragma once
#include "RenderTypes.h"

// Final display pass, independent of the scene snapshot and trails history.
class CColourCorrection {
public:
    enum class Output { Native, FullRange, StudioRange };
    bool DrawFinalEffects(Device*,Output);
    void Close();
private:
    bool Open(Device*,const D3DSURFACE_DESC&);
    Device* device=nullptr;
    Raster copy;
    Shader* shader=nullptr;
    UINT width=0,height=0;
    D3DFORMAT format=D3DFMT_UNKNOWN;
};
