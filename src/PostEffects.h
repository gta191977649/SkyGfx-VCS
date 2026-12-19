#pragma once
#include "RenderTypes.h"

struct CTimeCycle {
    int limit=0, strength=0;
    float sunSize=0, blur=40, offset=2, tint[3]{};
    using Table=float[24][8];
    bool ApplyWeatherBlur(int hour,int oldWeather,int newWeather,const float* weights,
                          const Table& strengthTable,const Table& offsetTable);
};

struct CPostEffects {
    Device* device=nullptr;
    Raster scene, blur[2], frames[2], colourCopy;
    enum Pass { Overlay, Blit, Filter, Add, Snapshot, Colour, PassCount };
    enum class RadiosityMode { SkyGfx, GS };
    static constexpr UINT blurWidth=256, blurHeight=256, skyGfxHeight=128;
    Shader* shaders[PassCount]{};
    UINT width=0,height=0;
    D3DFORMAT format=D3DFMT_UNKNOWN;
    int current=0;
    int lastStyle=-1;
    ULONGLONG last=0;
    bool ready=false;
    struct Settings {
        bool calibrated,bloom,trails,colour;
        int filterPasses,renderPasses;
        float intensity,history;
        RadiosityMode mode;
    };
    using Logger=void (*)(const char*,...);
    static HRESULT SetColourCorrection(Device*,UINT,const float*,UINT,bool);
    void Close();
    bool Render(Device*,int,const CTimeCycle&,const Settings&,bool,Logger);
private:
    bool Open(Device*,const D3DSURFACE_DESC&,RadiosityMode,Logger);
    RadiosityMode bufferMode=RadiosityMode::SkyGfx;
    bool RenderLightStrips(Raster&,int,int,const Settings&);
    bool Draw(Surface*,UINT,UINT,Pass,Texture*,Texture* prior=nullptr,Texture* copy=nullptr);
    bool Quad(float,float,float,float,DWORD,float x=0,float y=0);
    bool Bind(Raster&,Texture*);
    bool Blend(DWORD,DWORD,DWORD op=D3DBLENDOP_ADD);
    bool SetBlendFactor(int);
    bool Radiosity(Raster&,int,int,const Settings&);
    bool RenderColourFilter(Surface*,const CTimeCycle&,float,const Settings&);
    bool BlurOverlay(Surface*,const CTimeCycle&,float,const Settings&);
};
