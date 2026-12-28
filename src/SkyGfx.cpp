#include "Game.h"
#include "PostEffects.h"
#include "BuildingPipeline.h"
#include "VisualStyle.h"
#include "Brightness.h"
#include "Water.h"
#include "LightEffects.h"
#include "ColourCorrection.h"
#include "Radar.h"
#include "Sun.h"
#include "Clouds.h"
#include "Rain.h"
#include "PedPipeline.h"
#include "VehicleLighting.h"
#include <cmath>
#include <algorithm>
#include <vector>
#include "Shaders.h"
#include "Defaults.h"

namespace {
bool enabled, sun, bloom, trails, colour;
int key,filterPasses,renderPasses;
float sunScale, intensity, history;
// Never replace a player's config, including one created by another instance.
bool PrepareConfig() {
    if(GetFileAttributesA(files.cfg_path)!=INVALID_FILE_ATTRIBUTES) return true;
    if(GetLastError()!=ERROR_FILE_NOT_FOUND) return false;
    char legacy[MAX_PATH]{};
    if(!vcs_plugin_path_join(legacy,sizeof legacy,files.dir,"..\\scripts\\SkyGfx.ini")) return false;
    if(CopyFileA(legacy,files.cfg_path,TRUE)) {
        Log("Imported scripts/SkyGfx.ini into SkyGfx.cfg.");
        return true;
    }
    const DWORD error=GetLastError();
    if(error==ERROR_FILE_EXISTS) return true;
    if(error!=ERROR_FILE_NOT_FOUND && error!=ERROR_PATH_NOT_FOUND) return false;
    HANDLE f=CreateFileA(files.cfg_path,GENERIC_WRITE,FILE_SHARE_READ,nullptr,
                         CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE) return GetLastError()==ERROR_FILE_EXISTS;
    DWORD written=0;
    bool ok=WriteFile(f,defaultConfig,sizeof defaultConfig,&written,nullptr) &&
            written==sizeof defaultConfig;
    CloseHandle(f);
    if(!ok) DeleteFileA(files.cfg_path);
    return ok;
}
int Option(const char* name,int fallback,int max=1) {
    return vcs_cfg_get_int(files.cfg_path,"SkyGfx",name,fallback,0,max);
}
bool ReadYCbCrCorrection() {
    // The old YCbCrCorrectio and StudioRange flags selected a different transform.
    return Option("YCbCrCorrection",0)!=0;
}
CVisualStyle visualStyle;
CBrightness brightness;
CLightEffects lightEffects;
CPedPipeline pedestrians;
CColourCorrection display;
int8_t yCbCrCorrection=0;
bool IsMenuActive() {
    // The last frontend page number persists after the menu closes.
    return Read<BYTE>(0x19b5f34)!=0;
}
bool SelectedForOutput() {
    return yCbCrCorrection!=0 && !IsMenuActive();
}
int DrawRadarSection(int count) {
    auto vertices=reinterpret_cast<CRadar::Vertex*(*)()>(game+0x3ae33d)();
    return CRadar::DrawRadarSection(vertices,count,visualStyle.Selected(),
        reinterpret_cast<CRadar::SetState>(game+0x3b18e4),
        reinterpret_cast<CRadar::Draw>(game+0x3a9365));
}
// Hook the actual device call, leaving the earlier WindowTools capture point alone.
HRESULT Present(Device*,const RECT* src,const RECT* dst,HWND window,const RGNDATA* dirty) {
    auto device=Read<Device*>(0x2561368);
    // Keep menu colours native even while editing the saved display option.
    if(SelectedForOutput()) {
        static ULONGLONG retry=0;
        if(GetTickCount64()>=retry) {
            using Output=CColourCorrection::Output;
            if(!display.DrawFinalEffects(device,Output::Corrected)) {
                display.Close();
                retry=GetTickCount64()+5000;
                Log("Display pass unavailable. Passing through native output.");
            } else {
                static bool logged=false;
                if(!logged) Log("Display correction active before Present.");
                logged=true;
            }
        }
    }
    return device->Present(src,dst,window,dirty);
}
CPostEffects post;
using RadiosityMode=CPostEffects::RadiosityMode;
RadiosityMode selectedRadiosity=RadiosityMode::SkyGfx;
CTimeCycle GetCurrentColours(bool calibrated=false) {
    CTimeCycle values{};
    values.limit=std::clamp(Read<int>(0x252e510),0,255);
    values.strength=std::clamp(Read<int>(0x252e50c),0,255);
    values.sunSize=Read<float>(0x252e4ec);
    values.blur=Read<float>(0x252e564);
    values.offset=Read<float>(0x252e568);
    // Use the engine's interpolation weights for the current frame,
    // including both sides of an interior fade. Never edit its tables.
    if(calibrated && Read<float>(0x252e578)>0.f) {
        values.ApplyWeatherBlur(Read<BYTE>(0x19a7c7c),Read<short>(0x2546e64),Read<short>(0x2546e68),
            reinterpret_cast<const float*>(game+0x2538fc0),
            *reinterpret_cast<const CTimeCycle::Table*>(game+0x252de80),
            *reinterpret_cast<const CTimeCycle::Table*>(game+0x252e180));
    }
    for(int i=0;i<3;i++) values.tint[i]=Read<float>(0x252e53c+i*4);
    return values;
}
bool RenderEffects(Device* d,int style,bool calibrated) {
    const CTimeCycle values=style==1 ? GetCurrentColours(calibrated) : CTimeCycle{};
    // Style controls the sector and overlay math. The bloom filter is independent.
    const auto mode=calibrated ? selectedRadiosity : RadiosityMode::SkyGfx;
    const CPostEffects::Settings settings{calibrated,enabled && bloom,enabled && trails,colour,filterPasses,renderPasses,
                                          intensity,history,mode};
    return post.Render(d,style,values,settings,Read<BYTE>(0x1bf1021)!=0,Log);
}

// Use the active language at draw time. The game uses its own character
// indices for accented and Cyrillic glyphs. Chinese and Persian use Unicode.
struct MenuLabels {
    const wchar_t* window;
    const wchar_t* trails;
};
constexpr MenuLabels english{L"WINDOWED MODE",L"TRAILS"};
constexpr MenuLabels labels[]={
    english,
    {L"MODE FEN\210TR\207",L"R\207MANENCE"},        // French
    {L"FENSTERMODUS",L"NACHZIEHEFFEKT"},           // German
    {L"MODALIT\200 FINESTRA",L"TRACCE"},           // Italian
    {L"MODO VENTANA",L"RASTROS"},                 // Spanish
    english,                                      // Polish placeholder
    {L"OKO\255\255\221\206 PE\204\205\226",L"\216\207E\206\201\221"}, // Russian
    {L"\213iko\256\256\234\235 pe\233\234\257",L"\216\236e\235\230\234"}, // Ukrainian
    {L"RE\216IM V OKN\214",L"STOPY"},              // Czech
    english,                                      // Slovak placeholder
    english,                                      // Japanese not shipped
    {L"窗口化模式",L"经典拖影（Trails）"},             // Simplified Chinese
    {L"حالت پنجره‌ای",L"ردها"},                       // Persian
    {L"MODO JANELA",L"RASTROS"}                   // Portuguese
};
const wchar_t* MenuText(int language,const char* key,const wchar_t* original) {
    if(!strcmp(key,"SGX_PS2")) return L"SKYGFX-PS2";
    if(!strcmp(key,"SGX_YCC")) return L"PS2 COLOR CORRECTION";
    const auto& names=unsigned(language)<sizeof labels/sizeof *labels ? labels[language] : english;
    if(!strcmp(key,"FEM_SCF")) return names.window;
    if(!strcmp(key,"FED_TRA")) return names.trails;
    if(!original || !original[wcsspn(original,L" \t\r\n")]) {
        if(!strcmp(key,"FED_FLS")) return L"FULLSCREEN";
        if(!strcmp(key,"FED_WND")) return L"WINDOWED";
        if(!strcmp(key,"FEM_ON")) return L"ON";
        if(!strcmp(key,"FEM_OFF")) return L"OFF";
    }
    return original;
}
// RDX carries the menu key at the original CText::Get call sites.
// Use the same lookup for rendering and calculating the selection width.
const wchar_t* GetMenuText(void*,const char* key) {
    if(!strcmp(key,"SGX_PS2")) return L"SKYGFX-PS2";
    if(!strcmp(key,"SGX_YCC")) return L"PS2 COLOR CORRECTION";
    using Get=const wchar_t*(*)(void*,const char*);
    auto get=reinterpret_cast<Get>(game+0x3a95b8);
    const auto* original=get(game+0x254b2e0,key);
    if(Read<int>(0x19b5ef0+0x1a4)!=41) return original;
    return MenuText(Read<int>(0x19b5f4c),key,original);
}

// Native CMenuScreenCustom / CCFOSelect layouts in the supported x64 build.
struct CMenuEntry {
    int32_t action;
    char label[8];
    CCFOSelect* option;
    int32_t slot,target;
    uint16_t x,y;
    uint8_t alignment;
};
static_assert(sizeof(CCFOSelect)==0x38 && offsetof(CCFOSelect,change)==0x28);
static_assert(sizeof(CMenuEntry)==0x28 && offsetof(CMenuEntry,option)==0x10);
CCFOSelect* selectTrails=nullptr;
int8_t toggleValue;
void SetTrails(bool on,bool save) {
    enabled=on;
    toggleValue=on?1:0;
    if(selectTrails) selectTrails->displayed=selectTrails->saved=toggleValue;
    post.last=0;
    if(save) {
        if(!WritePrivateProfileStringA("SkyGfx","Enabled",on?"1":"0",files.cfg_path))
            Log("Could not save Enabled (%lu)",GetLastError());
    }
    Log("TRAILS %s (style %d)",on?"ON":"OFF",Read<int8_t>(0x19b6654));
}
void ChangeTrails(int8_t,int8_t newValue) {
    SetTrails(newValue!=0,true);
}
void ChangeColourCorrection(int8_t,int8_t next) {
    yCbCrCorrection=next!=0;
    if(!yCbCrCorrection) display.Close();
    if(!WritePrivateProfileStringA("SkyGfx","YCbCrCorrection",yCbCrCorrection?"1":"0",files.cfg_path))
        Log("Could not save YCbCrCorrection (%lu)",GetLastError());
    Log("PS2 Color Correction %s",yCbCrCorrection?"ON":"OFF");
}
void ChangeVisualStyle(int8_t,int8_t next) {
    visualStyle.Change(next);
    pedestrians.Close();
    display.Close();
    post.Close();
    if(!WritePrivateProfileStringA("SkyGfx","SkyGfxPS2",visualStyle.Selected()?"1":"0",files.cfg_path))
        Log("Could not save visual style (%lu)",GetLastError());
    Log("Visual Style %d (renderer %d)",next,Read<int>(0xcaf9f0));
}
void RegisterGraphicsOptions() {
    if(selectTrails) return;
    auto* entries=reinterpret_cast<CMenuEntry*>(game+0xcaa6b0);
    auto& motion=entries[8];
    int count=0;
    while(count<18 && entries[count].action) {
        if(!memcmp(entries[count].label,"FED_TRA",8) || !memcmp(entries[count].label,"SGX_YCC",8)) return;
        ++count;
    }
    if(memcmp(game+0xcaa690,"FET_GFX",8) ||
       memcmp(entries[7].label,"FED_VIS",8) || entries[7].action!=-2 ||
       memcmp(motion.label,"FED_MBL",8) || motion.action!=-2 ||
       count<11 || count>=16 || memcmp(entries[count-2].label,"FET_DEF",8) ||
       memcmp(entries[count-1].label,"FEDS_TB",8) || !motion.option || motion.option->count!=2 ||
       !entries[7].option) {
        Log("Unexpected GRAPHICS SETUP layout. Menu left unchanged.");
        return;
    }
    if(visualStyle.Attach(*entries[7].option,Option("SkyGfxPS2",0)!=0,ChangeVisualStyle)) {
        if(visualStyle.Selected()) *reinterpret_cast<int*>(game+0xcaf9f0)=1;
        Log("GRAPHICS SETUP: SKYGFX-PS2 registered, selected=%d",visualStyle.Selected());
    } else Log("Unknown Visual Style layout. Keeping native styles.");
    SetTrails(enabled,false);
    // Use the same registration API as the game's optional Neo Road Gloss row.
    using Cursor = void(*)(int,int8_t,bool);
    using Add = void(*)(const char*,uint16_t,uint16_t,uint8_t,const char* const*,int8_t,
                        int8_t*,bool,ChangeFunc,const char*,const char*,bool);
    auto FrontendOptionSetCursor=reinterpret_cast<Cursor>(game+0x3ab1fb);
    auto FrontendOptionAddSelect=reinterpret_cast<Add>(game+0x3ad43d);
    int screen=Read<int>(0x1bf1008), cursor=Read<int>(0xcaf9e8);
    bool overwrite=Read<BYTE>(0x1bf100c)!=0;
    FrontendOptionSetCursor(0x29,9,false);
    FrontendOptionAddSelect("FED_TRA",0,0,1,motion.option->texts,2,&toggleValue,false,
                            ChangeTrails,nullptr,nullptr,false);
    FrontendOptionSetCursor(0x29,10,false);
    FrontendOptionAddSelect("SGX_YCC",0,0,1,motion.option->texts,2,&yCbCrCorrection,false,
                            ChangeColourCorrection,nullptr,nullptr,false);
    FrontendOptionSetCursor(screen,int8_t(cursor),overwrite);
    selectTrails=entries[9].option;
    Log("GRAPHICS SETUP: Trails and PS2 Color Correction registered, correction=%d",yCbCrCorrection);
}
void LoadSettings() {
    using Load = void (*)(void*);
    reinterpret_cast<Load>(game+0x3afbb1)(game+0x19b5ef0);
    // Supply startup preferences before the native video mode enumeration.
    int mode=Option("Windowed",2,2);
    if(mode!=2) *reinterpret_cast<int*>(game+0x19b6640)=mode;
    if(mode==1) {
        int width=std::max(800,Option("Width",1280,7680));
        int height=std::max(600,Option("Height",800,4320));
        *reinterpret_cast<int*>(game+0x19b6634)=width;
        *reinterpret_cast<int*>(game+0x19b6638)=height;
        *reinterpret_cast<int*>(game+0x19b663c)=32;
        Log("Windowed startup requested %dx%d",width,height);
    }
    RegisterGraphicsOptions();
}

#include "Pipelines.h"
#include "Effects.h"
#include "CloudHooks.h"
#include "ParticleSystem.h"
CParticleSystemMgr particleSystems;
class CParticle {
public:
    static bool CalcScreenCoors(BYTE* frame) {
        // CParticle::Render, EE 0x1ead88. Keep the live particle in place.
        auto* particle=Field<BYTE*>(frame,0xa8);
        auto position=Field<TimeCycle::Direction>(particle,0);
        const int type=Field<int>(frame,0x44);
        bool reference=visualStyle.Selected() && Read<int>(0xcaf9f0)==1 &&
                       !pipeline.reflecting && unsigned(type)<90;
        if(reference && type==89) position.z+=Field<float>(particle,0x3c); // FLOOR_HIT
        auto& screen=Field<TimeCycle::Direction>(frame,0x268);
        auto& width=Field<float>(frame,0x294);
        auto& height=Field<float>(frame,0x2b4);
        if(!Call<bool>(0x3ac9fc,&position,&screen,&width,&height,true)) return false;
        Clouds::Projection lens;
        if(reference && screen.z>0 && CClouds::GetProjection(lens)) {
            const auto extent=lens.SpriteScale(1.f/screen.z);
            width=extent.x;
            height=extent.y;
        }
        return true;
    }
};
void Close() { pedestrians.Close(); display.Close(); post.Close(); pipeline.Close(); }
bool Render() {
    static bool pressed=false;
    static ULONGLONG retry=0;
    if(key) {
        DWORD pid=0;
        GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        bool down=pid==GetCurrentProcessId() && (GetAsyncKeyState(key)&0x8000);
        if(down && !pressed) {
            SetTrails(!enabled,true);
        }
        pressed=down;
    }
    const int style=Read<int>(0xcaf9f0);
    const bool calibrated=visualStyle.Selected() && style==1;
    particleSystems.Update(calibrated);
    // The style owns colour correction even when temporal effects are off.
    if((!enabled && !calibrated) || (style!=1 && !trails) || GetTickCount64()<retry) return false;
    Device* d=Read<Device*>(0x2561368);
    if(!d || !RenderEffects(d,style,calibrated)) {
        post.Close();
        retry=GetTickCount64()+5000;
        Log("Post effects unavailable, returning to native rendering.");
        return false;
    }
    return true;
}
void UpdateSunDirection() {
    // Reacquire the same entry the caller saved before the displaced MOV.
    auto direction=Call<TimeCycle::Direction*>(0x3a954f);
    const bool calibrated=visualStyle.Selected() && Read<int>(0xcaf9f0)==1;
    // The halo update consumes the last outdoor draw. Drop a stale mask
    // when changing styles or when the game skips the sky indoors.
    if(game[0x1da6b64] && (!calibrated || !Call<bool>(0x3abd36))) game[0x1da6b64]=0;
    if(calibrated)
        *direction=TimeCycle::SunDirection(Read<BYTE>(0x19a7c7c),Read<BYTE>(0x19a7c7d),
                                         Read<int16_t>(0x19a7c80));
    Call(0x3a6813,direction);
}
float GetSunSize(float size) {
    if(sun && enabled && size>=0 && size<=32) {
        // RegisterCorona at 0x27e040 multiplies both solar radii by SpriteSize.
        const float sprite=Read<float>(0x252e4f0);
        if(visualStyle.Selected() && Read<int>(0xcaf9f0)==1 && sprite>=0 && std::isfinite(sprite))
            return size*sunScale*sprite;
        return size*sunScale;
    }
    return std::min(size/10.f,7.f);
}

void RenderPed(BYTE* frame) {
    pipeline.CaptureEnvironment();
    auto header=Field<BYTE*>(frame,0x188),mesh=Field<BYTE*>(frame,0x48);
    auto atomic=Field<BYTE*>(frame,0x180);
    auto pipe=Read<void*>(0x1b5f828);
    if(!visualStyle.Selected() || Read<int>(0xcaf9f0)!=1 || !pipe ||
       !atomic || Field<void*>(atomic,0x68)!=pipe) return CRenderer::Draw(header,mesh);
    auto d=Read<Device*>(0x2561368);
    IDirect3DVertexShader9* source=nullptr;
    if(!d || FAILED(d->GetVertexShader(&source)) || !source) return CRenderer::Draw(header,mesh);
    const int slot=source==Read<void*>(0x2561408) ? 0 : source==Read<void*>(0x2561410) ? 1 :
                   source==Read<void*>(0x2561400) ? 2 : -1;
    static const DWORD* const shaders[]={PedDirectionalVS,PedMixedVS,PedAmbientVS};
    auto geometry=Field<BYTE*>(atomic,0x28);
    Shader* pixel=nullptr;
    const bool lit=slot>=0 && geometry && CPedPipeline::IsLit(Field<unsigned>(geometry,0x10)) &&
        SUCCEEDED(d->GetPixelShader(&pixel)) && pixel && pixel==Read<void*>(0x2561390) &&
        pedestrians.BindLighting(d,slot,source,pixel,shaders[slot],PedPS);
    auto shader=slot<0 || lit ? nullptr : pedestrians.GetShader(d,source,slot);
    const bool changed=lit || (shader && SUCCEEDED(d->SetVertexShader(shader)));
    if(slot>=0) {
        static bool seen[3][2]{};
        if(!seen[slot][lit]) Log("Ped lighting %d, GS material=%d, first-bone normal=%d",slot,int(lit),int(changed && slot!=2));
        seen[slot][lit]=true;
    }
    Transparency::DrawObject(header,mesh,lit);
    if(lit) d->SetPixelShader(pixel);
    if(changed) d->SetVertexShader(source);
    Release(pixel);
    Release(source);
}

// These two call sites already pass the constant index, data and count in
// the x64 argument registers. Re-read the device displaced by the hook.
HRESULT SetColourCorrection(void*,UINT reg,const float* input,UINT count) {
    const bool neutral=visualStyle.Selected() && pipeline.world && Read<int>(0xcaf9f0)==1 &&
                       pipeline.device && !pipeline.failed;
    return CPostEffects::SetColourCorrection(Read<Device*>(0x2561368),reg,input,count,neutral);
}

#include "BrightnessHooks.h"
#include "WaterHooks.h"

#include "RainHooks.h"

bool Install() {
    if(build==GameBuild::Unknown) return false;
    Site sites[]={
        SelectSite({0x6c33d8,"0fb60516c65e0085c074260fb6450485c0740c488b8d20010000e8e105ceff"},
                   {0x6c3428,"0fb605c6c55e0085c074260fb6450485c0740c488b8d20010000e89105ceff"},uintptr_t(Render)),
        // CPostFX::Close and librw's resource release immediately before Reset.
        SelectSite({0x6c1b3f,"488d0ddfe2ed01e849f8ceff"},
                   {0x6c1b8f,"488d0d8fe2ed01e8f9f7ceff"},uintptr_t(Close)),
        SelectSite({0x96957f,"488d0dfeacc301e8097ea4ff"},
                   {0x9695df,"488d0d9eacc301e8a97da4ff"},uintptr_t(Close)),
        // Correct the shared timecycle vector. Keep host occlusion and sprite rendering.
        SelectSite({0x856eac,"488b8dc8000000e85bf9b4ff"},
                   {0x856f0c,"488b8dc8000000e8fbf8b4ff"},uintptr_t(UpdateSunDirection)),
        SelectSite({0x974721,"488b5548488b8d88010000e84a63a3ff"},
                   {0x974781,"488b5548488b8d88010000e8ea62a3ff"},uintptr_t(RenderPed)),
        SelectSite({0x7c16ea,"f30f5e05d24a3600f30f100d3aa837000f2fc87617e87eb9befff30f5e05b84a3600"},
                   {0x7c173a,"f30f5e05824a3600f30f100deaa737000f2fc87617e82eb9befff30f5e05684a3600"},uintptr_t(GetSunSize)),
        SelectSite({0x7c17ff,"f30f5e05bd493600f30f100d25a737000f2fc87617e869b8befff30f5e05a3493600"},
                   {0x7c184f,"f30f5e056d493600f30f100dd5a637000f2fc87617e819b8befff30f5e0553493600"},uintptr_t(GetSunSize)),
        // Intercept the single startup CMenuManager::LoadSettings call.
        SelectSite({0x88cc0e,"488d0ddb921201e8972fb2ff"},
                   {0x88cc6e,"488d0d7b921201e8372fb2ff"},uintptr_t(LoadSettings)),
        // Graphics labels, selected option width and select values.
        SelectSite({0x60f0da,"488d0dffc1f301e8d2a4d9ff"},
                   {0x60f10a,"488d0dcfc1f301e8a2a4d9ff"},uintptr_t(GetMenuText)),
        SelectSite({0x6102a8,"488d0d31b0f301e80493d9ff"},
                   {0x6102d8,"488d0d01b0f301e8d492d9ff"},uintptr_t(GetMenuText)),
        SelectSite({0x610146,"488d0d93b1f301e86694d9ff"},
                   {0x610176,"488d0d63b1f301e83694d9ff"},uintptr_t(GetMenuText)),
        // The two other styles finish their native passes here. Both have
        // the same frame-dirty assignment and motion blur tail as PS2.
        SelectSite({0x6c33a5,"c64504010fb60571dc520185c0741f0fb60565dc5201"},
                   {0x6c33f5,"c64504010fb60521dc520185c0741f0fb60515dc5201"},uintptr_t(Render)),
        SelectSite({0x6c34b1,"c64504010fb60565db520185c0741f0fb60559db5201"},
                   {0x6c3501,"c64504010fb60515db520185c0741f0fb60509db5201"},uintptr_t(Render)),
        SelectSite({0x69af17,"e84308d1ffe8a3c1d0ffe8027bd1ff"},
                   {0x69af67,"e8f307d1ffe853c1d0ffe8b27ad1ff"},uintptr_t(RenderScene)),
        SelectSite({0x6c048b,"488b95a8000000488b8d18020000e8dda5ceff"},
                   {0x6c04db,"488b95a8000000488b8d18020000e88da5ceff"},uintptr_t(RenderVehicle)),
        SelectSite({0x6c0aaf,"488b5568488b8d88020000e8bc9fceff"},
                   {0x6c0aff,"488b5568488b8d88020000e86c9fceff"},uintptr_t(RenderBuilding)),
        SelectSite({0x6c4906,"488b0d5bcae901ff9068030000"},
                   {0x6c4956,"488b0d0bcae901ff9068030000"},uintptr_t(SetColourCorrection)),
        SelectSite({0x6c492c,"488b0d35cae901ff9068030000"},
                   {0x6c497c,"488b0de5c9e901ff9068030000"},uintptr_t(SetColourCorrection)),
        SelectSite({0x9656a1,"488b0dc0bcbf01ff9088000000"},
                   {0x965701,"488b0d60bcbf01ff9088000000"},uintptr_t(Present)),
        SelectSite({0x653098,"e8a0b2d5ff448b8504020000488bd0b905000000e8b462d5ff"},
                   {0x6530c8,"e870b2d5ff448b8504020000488bd0b905000000e88462d5ff"},uintptr_t(DrawRadarSection)),
        SelectSite({0x600b2c,"6b852801000020488b8d20010000034124488b8d20010000894124"},
                   {0x600b5c,"6b852801000020488b8d20010000034124488b8d20010000894124"},uintptr_t(BrightnessHooks::Adjust)),
        SelectSite({0x6118fd,"488b8500100000f30f2a4824f30f5e0d53425500f30f118d8c0f0000"},
                   {0x61192d,"488b8500100000f30f2a4824f30f5e0d23425500f30f118d8c0f0000"},uintptr_t(BrightnessHooks::Position)),
        SelectSite({0x63145c,"c605bde6660001c705a74a380100010000"},
                   {0x63148c,"c6058de6660001c705774a380100010000"},uintptr_t(BrightnessHooks::RestoreDefaults)),
        SelectSite({0x69ad65,"488b0d54774701e895ead0ff"},
                   {0x69adb5,"488b0d04774701e845ead0ff"},uintptr_t(BrightnessHooks::SetLightsWithTimeOfDayColour)),
        SelectSite({0x81a227,"488b0d92822f01e8cb94b8ff"},
                   {0x81a287,"488b0d32822f01e86b94b8ff"},uintptr_t(AddAnExtraDirectionalLight)),
        SelectSite({0x7c1eb6,"e835adbeff8b5504488bc8e84948beff"},
                   {0x7c1f06,"e8e5acbeff8b5504488bc8e8f947beff"},uintptr_t(Get2dEffect)),
        SelectSite({0x7c34c6,"e82597beff8b5504488bc8e83932beff"},
                   {0x7c3516,"e8d596beff8b5504488bc8e8e931beff"},uintptr_t(Get2dEffect)),
        SelectSite({0x7c26ca,"4c8d8570060000488d954006000033c9e88b9ebeff"},
                   {0x7c271a,"4c8d8570060000488d954006000033c9e83b9ebeff"},uintptr_t(AddLight<0x640>)),
        SelectSite({0x7c2b20,"4c8d4d68488b45484c8b4038b2028bcfe8caa0beff"},
                   {0x7c2b70,"4c8d4d68488b45484c8b4038b2028bcfe87aa0beff"},uintptr_t(StoreStaticShadow)),
        SelectSite({0x7c3d25,"4c8d8510060000488d95e005000033c9e83088beff"},
                   {0x7c3d75,"4c8d8510060000488d95e005000033c9e8e087beff"},uintptr_t(AddLight<0x5e0>)),
        SelectSite({0x699fbe,"0fb605734b710185c07510813d41bf3101000100000f8d59020000"},
                   {0x69a00e,"0fb605234b710185c07510813df1be3101000100000f8d59020000"},uintptr_t(BrightnessHooks::DrawFade)),
        SelectSite({0x69a185,"488d5548488d0df0bd3001e80f9ad0ff488d5524488d4d48e8a442d1ff"},
                   {0x69a1d5,"488d5548488d0da0bd3001e8bf99d0ff488d5524488d4d48e85442d1ff"},uintptr_t(BrightnessHooks::DrawFadeRectangle)),
        SelectSite({0x808e4b,"813dbfd01a01ff0000007e118b05b7d01a0183e85a"},
                   {0x808eab,"813d5fd01a01ff0000007e118b0557d01a0183e85a"},uintptr_t(BrightnessHooks::Overlay)),
        SelectSite({0x7c0c96,"f30f100dc25a5e01f30f58c80f28c1f30f1105b35a5e01"},
                   {0x7c0ce6,"f30f100d725a5e01f30f58c80f28c1f30f1105635a5e01"},uintptr_t(CClouds::UpdatePosition)),
        SelectSite({0x7c0cf9,"8b05655a5e01f3480f2ac8f30f58c80f28c1f3480f2cc089054e5a5e01"},
                   {0x7c0d49,"8b05155a5e01f3480f2ac8f30f58c80f28c1f3480f2cc08905fe595e01"},uintptr_t(CClouds::Update)),
        SelectSite({0x7bf9f8,"33d2b90c000000e8e01ebfff"},
                   {0x7bfa48,"33d2b90c000000e8901ebfff"},uintptr_t(CClouds::Render)),
        SelectSite({0x7c5413,"488d9588000000488bc8e8da75beff"},
                   {0x7c5463,"488d9588000000488bc8e88a75beff"},uintptr_t(CClouds::ProjectCorona)),
        SelectSite({0x87224f,"8b1593cfc701488d0d9407c801e8fd40b3ff"},
                   {0x8722af,"8b1533cfc701488d0d3407c801e89d40b3ff"},uintptr_t(RainHooks::TransformRainStreaks)),
        SelectSite({0x86fdd4,"4c8d8598000000488d5568b955000000e8fda5b3ff"},
                   {0x86fe34,"4c8d8598000000488d5568b955000000e89da5b3ff"},uintptr_t(RainHooks::AddRain<0>)),
        SelectSite({0x86fed8,"4c8d8598000000488d5568b955000000e8f9a4b3ff"},
                   {0x86ff38,"4c8d8598000000488d5568b955000000e899a4b3ff"},uintptr_t(RainHooks::AddRain<1>)),
        SelectSite({0x86ff9f,"4c8d8598000000488d5568b955000000e832a4b3ff"},
                   {0x86ffff,"4c8d8598000000488d5568b955000000e8d2a3b3ff"},uintptr_t(RainHooks::AddRain<2>)),
        SelectSite({0x813c36,"488b85a8000000f30f1000e8b93fb9ff"},
                   {0x813c96,"488b85a8000000f30f1000e8593fb9ff"},uintptr_t(RainHooks::RenderParticle)),
        SelectSite({0x813c82,"488d9568020000488bc8e86b8db9ff"},
                   {0x813ce2,"488d9568020000488bc8e80b8db9ff"},uintptr_t(CParticle::CalcScreenCoors)),
        WaterHooks::SiteForBuild(),
        SelectSite({0x84054f,"440fb64c0a6e488b85e0000000460fb644006d430fb654136c8bcbe8e63eb6ff"},
                   {0x8405af,"440fb64c0a6e488b85e0000000460fb644006d430fb654136c8bcbe8863eb6ff"},uintptr_t(C3dMarkers::RegisterCorona)),
        SelectSite({0x923a30,"e877f9a7ff0fb7c0f30f2ac0f30f5e0530622200f30f5905a4f42400"},
                   {0x923a90,"e817f9a7ff0fb7c0f30f2ac0f30f5e05d0612200f30f590544f42400"},uintptr_t(CExplosion::GetFlameAngle)),
        SelectSite({0x923b78,"488d95e8010000b90d000000e83676a8ff"},
                   {0x923bd8,"488d95e8010000b90d000000e8d675a8ff"},uintptr_t(CExplosion::AddFlame<true>)),
        SelectSite({0x923cd3,"488d9518020000b90d000000e8db74a8ff"},
                   {0x923d33,"488d9518020000b90d000000e87b74a8ff"},uintptr_t(CExplosion::AddFlame<false>)),
        SelectSite({0x6a4a6c,"488b85e0000000488b4858e8a5a5d0ff"},
                   {0x6a4abc,"488b85e0000000488b4858e855a5d0ff"},uintptr_t(Transparency::RenderAtomic)),
        SelectSite({0x87dc67,"488b4508f30f104808488b4548488b4858e8c830b3ff"},
                   {0x87dcc7,"488b4508f30f104808488b4548488b4858e86830b3ff"},uintptr_t(Transparency::RenderFadingAtomic)),
    };
    for(auto& s:sites) if(!s.Prepare()) {
        Log("Unexpected instructions at +%zx. Patch disabled.",s.rva);
        return false;
    }
    // Success continues 0x53 bytes past the PS2 site after both native passes. On failure the
    // stock flag selects the regular radiosity call or just the colour pass.
    // The preceding frame-dirty local is always zero on entry to this case.
    BYTE tail[]={0x84,0xc0,0x75,0x43,0x80,0x3d,0,0,0,0,0,0x74,0x18};
    const int32_t ps2=int32_t(sites[0].rva);
    const int32_t resume=ps2+0x53;
    int32_t rel=0xcaf9f5-(ps2+23);
    memcpy(tail+6,&rel,4);
    memcpy(sites[0].replacement+12,tail,sizeof tail);
    // Resume at the shared equivalent of the displaced instructions
    // regardless of whether the optional overlay ran.
    for(auto& site:sites) {
        BrightnessHooks::Prepare(site);
        WaterHooks::Prepare(site);
        if(site.function==uintptr_t(StoreStaticShadow)) {
            // Keep arguments 5-17 on the existing call stack. RCX = frame, EDX = ID.
            memmove(site.replacement+5,site.replacement,12);
            memcpy(site.replacement,"\x48\x89\xe9\x89\xfa",5);
        }
        if(site.function==uintptr_t(CClouds::ProjectCorona)) {
            memmove(site.replacement+3,site.replacement,12);
            memcpy(site.replacement,"\x48\x89\xea",3); // RDX = native frame
        }
        if(site.function==uintptr_t(Get2dEffect)) {
            memmove(site.replacement+3,site.replacement,12);
            memcpy(site.replacement,"\x8b\x55\x04",3); // EDX = effect index
        }
        if(site.function==uintptr_t(DrawRadarSection)) {
            // Pass the displaced tile vertex count in ECX instead of R8D.
            memmove(site.replacement+6,site.replacement,12);
            memcpy(site.replacement,"\x8b\x8d\x04\x02\x00\x00",6);
        }
        if(site.function==uintptr_t(CParticle::CalcScreenCoors) ||
           site.function==uintptr_t(C3dMarkers::RegisterCorona) ||
           site.function==uintptr_t(CExplosion::AddFlame<true>) ||
           site.function==uintptr_t(CExplosion::AddFlame<false>) ||
           site.function==uintptr_t(RainHooks::RenderParticle) ||
           site.function==uintptr_t(RainHooks::AddRain<0>) ||
           site.function==uintptr_t(RainHooks::AddRain<1>) ||
           site.function==uintptr_t(RainHooks::AddRain<2>) ||
           site.function==uintptr_t(Transparency::RenderAtomic) ||
           site.function==uintptr_t(Transparency::RenderFadingAtomic) ||
           site.function==uintptr_t(RenderVehicle) || site.function==uintptr_t(RenderBuilding) ||
           site.function==uintptr_t(RenderPed) || site.function==uintptr_t(AddLight<0x640>) ||
           site.function==uintptr_t(AddLight<0x5e0>)) {
            // Pass the native callback frame (mov rcx, rbp) before the call.
            memmove(site.replacement+3,site.replacement,12);
            memcpy(site.replacement,"\x48\x89\xe9",3);
        }
        if(site.function!=uintptr_t(Render) || &site==&sites[0]) continue;
        site.replacement[12]=0xe9;
        int32_t jump=resume-int32_t(site.rva+17);
        memcpy(site.replacement+13,&jump,sizeof jump);
    }
    for(size_t i=0;i<sizeof sites/sizeof *sites;i++) {
        if(!sites[i].Write(sites[i].replacement)) {
            while(i) { --i; sites[i].Write(sites[i].original); }
            return false;
        }
    }
    return true;
}
}
extern "C" __declspec(dllexport) void VCSPLUGIN_Init(const VCSPLUGIN_Context* ctx) {
    static bool initialized=false;
    if(initialized) return;
    if(!vcs_plugin_files_init(&files,(const void*)&VCSPLUGIN_Init,"SkyGfx") || !Supported(ctx)) return;
    if(!PrepareConfig()) {
        Log("Cannot create or import SkyGfx.cfg. Check permissions. Patch disabled.");
        return;
    }
    initialized=true;
    brightness=CBrightness(Option("Brightness",CBrightness::Default,CBrightness::Maximum));
    lightEffects.Load();
    particleSystems.Initialise();
    Log("SKYGFX-PS2 brightness %d",brightness.Value());
    yCbCrCorrection=ReadYCbCrCorrection();
    Transparency::LoadSettings();
    interiors.Load();
    Log("SKYGFX-PS2 tree alpha: %s",Transparency::treeDualPass ? "librw dual pass" : "GS KEEP");
    enabled=Option("Enabled",1);
    key=Option("ToggleKey",VK_F9,255);
    char mode[32];
    GetPrivateProfileStringA("SkyGfx","MaterialPipeline","VCSPC",mode,sizeof mode,files.cfg_path);
    pipeline.useReferenceMaterials=!_stricmp(mode,"VCSPC");
    if(!pipeline.useReferenceMaterials && _stricmp(mode,"Leeds"))
        Log("Unknown MaterialPipeline. Using Leeds.");
    int size=GetPrivateProfileIntA("SkyGfx","EnvMapSize",256,files.cfg_path);
    pipeline.mapSize=(size==128 || size==256 || size==512 || size==1024) ? size : 256;
    Log("MaterialPipeline=%s EnvMapSize=%d Lighting=Native",
        pipeline.useReferenceMaterials?"VCSPC":"Leeds",pipeline.useReferenceMaterials?pipeline.mapSize:128);
    pipeline.world=Option("WorldPipeline",1);
    pipeline.vehicle=Option("VehiclePipeline",1);
    pipeline.environment=Option("EnvironmentMapping",1);
    char multiplier[32]{};
    GetPrivateProfileStringA("SkyGfx","LeedsEnvMult","0.4",multiplier,sizeof multiplier,files.cfg_path);
    float value=std::strtof(multiplier,nullptr);
    if(std::isfinite(value)) pipeline.envMult=std::clamp(value,0.f,4.f);
    filterPasses=Option("RadiosityFilterPasses",4,12);
    renderPasses=Option("RadiosityRenderPasses",2,8);
    bloom=Option("Radiosity",1);
    GetPrivateProfileStringA("SkyGfx","RadiosityMode","SkyGfx",mode,sizeof mode,files.cfg_path);
    selectedRadiosity=!_stricmp(mode,"GS") ? RadiosityMode::GS : RadiosityMode::SkyGfx;
    if(selectedRadiosity==RadiosityMode::SkyGfx && _stricmp(mode,"SkyGfx"))
        Log("Unknown RadiosityMode. Using SkyGfx.");
    trails=Option("Trails",1);
    sun=Option("Sun",1);
    colour=Option("ColourFilter",1);
    intensity=Option("Intensity",100,200)*.01f;
    sunScale=Option("SunScale",100,200)*.01f;
    history=Option("History",32,128)/255.f;
    Log("SkyGfx 0.12.0 x64. Graphics patch %s", Install()?"ready":"disabled");
}
