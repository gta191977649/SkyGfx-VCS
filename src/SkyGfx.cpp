#include "Game.h"
#include <cmath>
#include <algorithm>
#include "Shaders.h"
#include "Defaults.h"

namespace {
using Device = IDirect3DDevice9;
using Surface = IDirect3DSurface9;
using Texture = IDirect3DTexture9;
using Shader = IDirect3DPixelShader9;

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
struct Raster {
    Texture* tex=nullptr;
    Surface* surface=nullptr;
    bool Create(Device* dev, UINT w, UINT h, D3DFORMAT format) {
        return SUCCEEDED(dev->CreateTexture(w,h,1,D3DUSAGE_RENDERTARGET,format,D3DPOOL_DEFAULT,&tex,nullptr))
            && SUCCEEDED(tex->GetSurfaceLevel(0,&surface));
    }
    void Close() { Release(surface); Release(tex); }
};
struct SavedState {
    Device* dev;
    IDirect3DStateBlock9* state=nullptr;
    Surface *target=nullptr, *depth=nullptr;
    D3DVIEWPORT9 viewport{};
    explicit SavedState(Device* d):dev(d){}
    bool Save() {
        if (FAILED(dev->GetRenderTarget(0,&target)) || FAILED(dev->GetViewport(&viewport))) return false;
        HRESULT hr=dev->GetDepthStencilSurface(&depth);
        if (FAILED(hr) && hr!=D3DERR_NOTFOUND) return false;
        return SUCCEEDED(dev->CreateStateBlock(D3DSBT_ALL,&state));
    }
    ~SavedState() {
        if(state) {
            dev->SetRenderTarget(0,target);
            dev->SetDepthStencilSurface(depth);
            state->Apply();
            dev->SetViewport(&viewport);
        }
        Release(state); Release(depth); Release(target);
    }
};
struct CPostEffects {
    Device* device=nullptr;
    Raster scene, blur[2], frames[2];
    enum Pass { Overlay, Blit, PassCount };
    static constexpr UINT blurWidth=256, blurHeight=128;
    Shader* shaders[PassCount]{};
    UINT width=0,height=0;
    D3DFORMAT format=D3DFMT_UNKNOWN;
    int current=0;
    int lastStyle=-1;
    ULONGLONG last=0;
    bool ready=false;
    void Close() {
        for(auto& s:shaders) Release(s);
        scene.Close();
        for(auto& r:blur) r.Close();
        for(auto& r:frames) r.Close();
        device=nullptr;
        last=0;
        ready=false;
    }
    bool Open(Device* dev,const D3DSURFACE_DESC& desc) {
        if(ready && device==dev && width==desc.Width && height==desc.Height && format==desc.Format) return true;
        Close();
        device=dev; width=desc.Width; height=desc.Height; format=desc.Format;
        const DWORD* code[]={Compose,Copy};
        static_assert(sizeof(code)/sizeof(*code)==PassCount);
        for(int i=0;i<PassCount;i++)
            if(FAILED(dev->CreatePixelShader(code[i],&shaders[i]))) return false;
        if(!scene.Create(dev,width,height,format)) return false;
        for(auto& r:blur) if(!r.Create(dev,blurWidth,blurHeight,D3DFMT_A8R8G8B8)) return false;
        for(auto& r:frames) if(!r.Create(dev,width,height,format)) return false;
        ready=true;
        Log("CPostEffects opened %lux%lu, MSAA %d",width,height,int(desc.MultiSampleType));
        return true;
    }
    bool Draw(Surface* target,UINT w,UINT h,Pass pass,Texture* src,Texture* prior=nullptr) {
        struct Vertex {float x,y,z,rhw,u,v;};
        const float x=w-.5f,y=h-.5f;
        Vertex vertices[]={{-.5f,-.5f,0,1,0,0},{x,-.5f,0,1,1,0},{-.5f,y,0,1,0,1},{x,y,0,1,1,1}};
        for(int i=0;i<3;i++) device->SetTexture(i,nullptr);
        return SUCCEEDED(device->SetRenderTarget(0,target))
            && SUCCEEDED(device->SetTexture(0,src))
            && SUCCEEDED(device->SetTexture(2,prior))
            && SUCCEEDED(device->SetPixelShader(shaders[pass]))
            && SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,vertices,sizeof(Vertex)));
    }
#include "Blur.h"
    bool Render(Device* d,int style) {
        SavedState saved(d);
        D3DSURFACE_DESC desc{};
        if(!saved.Save() || FAILED(saved.target->GetDesc(&desc)) || !Open(d,desc)) return false;
        if(style!=1 && FAILED(d->StretchRect(saved.target,nullptr,scene.surface,nullptr,D3DTEXF_NONE))) return false;
        if(FAILED(d->SetDepthStencilSurface(nullptr)) || FAILED(d->SetVertexShader(nullptr)) ||
           FAILED(d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1))) return false;
        for(auto state:{D3DRS_ZENABLE,D3DRS_ZWRITEENABLE,D3DRS_ALPHATESTENABLE,D3DRS_ALPHABLENDENABLE,
                        D3DRS_SCISSORTESTENABLE,D3DRS_STENCILENABLE,D3DRS_FOGENABLE,D3DRS_SRGBWRITEENABLE,
                        D3DRS_LIGHTING,D3DRS_CLIPPLANEENABLE})
            d->SetRenderState(state,0);
        d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
        d->SetRenderState(D3DRS_COLORWRITEENABLE,15);
        for(int i=0;i<3;i++) {
            d->SetSamplerState(i,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);
            d->SetSamplerState(i,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);
            d->SetSamplerState(i,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);
            d->SetSamplerState(i,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);
            d->SetSamplerState(i,D3DSAMP_MIPFILTER,D3DTEXF_NONE);
            d->SetSamplerState(i,D3DSAMP_SRGBTEXTURE,FALSE);
        }
        const auto now=GetTickCount64();
        // Only the PS2 branch replaces the native colour and radiosity passes.
        // Other styles already rendered their own colours. The PSP timecycle
        // lacks the extra blur columns, so use a fixed two-pixel overlay.
        const bool replacePasses=style==1;
        const int limit=replacePasses ? std::clamp(Read<int>(0x252e510),0,255) : 0;
        const int strength=replacePasses ? std::clamp(Read<int>(0x252e50c),0,255) : 0;
        const float alpha=replacePasses ? Read<float>(0x252e564) : 40.f;
        const float offset=replacePasses ? Read<float>(0x252e568) : 2.f;
        if(!(alpha>=0 && alpha<=255 && offset>=0 && offset<=32)) return false;
        const bool useHistory=trails && lastStyle==style && !Read<BYTE>(0x1bf1021) && last && now-last<180;
        float mix=useHistory ? history : 0;
        if(replacePasses) {
            // VCSPC CTimeCycle exposes integer getters even for interpolated floats.
            auto channel=[](int i) { return int(std::clamp(Read<float>(0x252e53c+i*4),0.f,255.f)); };
            if(!BlurOverlay(saved.target,limit,strength,int(alpha),int(offset),mix,
                D3DCOLOR_XRGB(channel(0),channel(1),channel(2)))) return false;
        } else {
            float age=std::clamp(float(now-last)*.03f,0.35f,3.f);
            if(useHistory) mix=std::pow(history,age);
            float constants[12]={0,0,32.f/255,mix,0,0,0,0,2.f/width,2.f/height,0,0};
            if(FAILED(d->SetPixelShaderConstantF(0,constants,3)) ||
               !Draw(frames[current].surface,width,height,Overlay,scene.tex,
                     useHistory?frames[1-current].tex:scene.tex) ||
               !Draw(saved.target,width,height,Blit,frames[current].tex)) return false;
        }
        static unsigned count=0;
        if(lastStyle!=style || !last) count=0;
        lastStyle=style;
        ++count;
        if(count==1 || count==60 || count==300 || count==900)
            Log("Frame %u style=%d limit=%d intensity=%d blur=%.2f offset=%.2f sun=%.2f history=%.3f",count,style,limit,
                strength,alpha,offset,Read<float>(0x252e4ec),mix);
        current=1-current;
        last=now;
        return true;
    }
} post;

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
    using Get=const wchar_t*(*)(void*,const char*);
    auto get=reinterpret_cast<Get>(game+0x3a95b8);
    const auto* original=get(game+0x254b2e0,key);
    if(Read<int>(0x19b5ef0+0x1a4)!=41) return original;
    return MenuText(Read<int>(0x19b5f4c),key,original);
}

// Native CMenuScreenCustom / CCFOSelect layouts in the supported x64 build.
using ChangeFunc = void (*)(int8_t,int8_t);
struct CCFOSelect {
    int8_t* value;
    const char *category,*name;
    const char* const* texts;
    int8_t count,applyOnEnter,displayed,saved;
    ChangeFunc change;
    bool disableInGame;
};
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
void RegisterGraphicsOptions() {
    if(selectTrails) return;
    auto* entries=reinterpret_cast<CMenuEntry*>(game+0xcaa6b0);
    auto& motion=entries[8];
    int count=0;
    while(count<18 && entries[count].action) {
        if(!memcmp(entries[count].label,"FED_TRA",8)) return;
        ++count;
    }
    if(memcmp(game+0xcaa690,"FET_GFX",8) ||
       memcmp(entries[7].label,"FED_VIS",8) || entries[7].action!=-2 ||
       memcmp(motion.label,"FED_MBL",8) || motion.action!=-2 ||
       count<11 || count>=17 || memcmp(entries[count-2].label,"FET_DEF",8) ||
       memcmp(entries[count-1].label,"FEDS_TB",8) || !motion.option || motion.option->count!=2 ||
       !entries[7].option) {
        Log("Unexpected GRAPHICS SETUP layout. Menu left unchanged.");
        return;
    }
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
    FrontendOptionSetCursor(screen,int8_t(cursor),overwrite);
    selectTrails=entries[9].option;
    Log("GRAPHICS SETUP: registered FED_TRA after FED_MBL");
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
void Close() { post.Close(); pipeline.Close(); }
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
    if(!enabled || (style!=1 && !trails) || GetTickCount64()<retry) return false;
    Device* d=Read<Device*>(0x2561368);
    if(!d || !post.Render(d,style)) {
        post.Close();
        retry=GetTickCount64()+5000;
        Log("Post effects unavailable, returning to native rendering.");
        return false;
    }
    return true;
}
float GetSunSize(float size) {
    if(sun && enabled && size>=0 && size<=32)
        return size*sunScale;
    return std::min(size/10.f,7.f);
}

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
        // Preserve CCoronas::DoSunAndMoon direction, occlusion and native sprite rendering.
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
                   {0x6c0aff,"488b5568488b8d88020000e86c9fceff"},uintptr_t(RenderBuilding))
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
        if(site.function==uintptr_t(RenderVehicle) || site.function==uintptr_t(RenderBuilding)) {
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
    trails=Option("Trails",1);
    sun=Option("Sun",1);
    colour=Option("ColourFilter",1);
    intensity=Option("Intensity",100,200)*.01f;
    sunScale=Option("SunScale",100,200)*.01f;
    history=Option("History",32,128)/255.f;
    Log("SkyGfx 0.9-native x64. Graphics patch %s", Install()?"ready":"disabled");
}
