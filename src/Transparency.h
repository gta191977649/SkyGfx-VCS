#pragma once

// SLUS_215.90 TEST_1 selection. Classify the submission, never a raster
// name. Keep all state changes in librw's cache so the following material
// sees exactly the state it would have received from the game.
namespace Transparency {
enum class Pass { Native, Normal, Tree, TreeDual, Transparent, Material };
constexpr bool DefaultTreeDualPass=true;
bool treeDualPass=DefaultTreeDualPass;
void LoadSettings() {
    treeDualPass=Option("TreeDualPass",DefaultTreeDualPass)!=0;
}

enum State { SrcBlend=6, DestBlend=7, AlphaFunction=21, AlphaReference=22, DualPass=23, DualReference=24 };
constexpr int GreaterEqual=1;

constexpr bool SplitDepth(Pass pass) {
    return pass==Pass::TreeDual || pass==Pass::Transparent || pass==Pass::Material;
}

constexpr int Reference(Pass pass) {
    // storiesview uses librw's GS alpha emulation for Leeds meshes. Its
    // coverage split is a host byte, not the native GS KEEP cutoff.
    if(pass==Pass::TreeDual) return 128;
    // An untextured material without vertex alpha goes through 0x39E7F0.
    // (A + 1) >> 1 first reaches 120 at A = 239, including odd inputs.
    if(pass==Pass::Material) return 2*120-1;
    // For the captured KEEP paths, GREATER 8 starts at 9 GS units.
    const int first=pass==Pass::Tree ? 9 : pass==Pass::Normal ? 8 : 120;
    return (first*255+127)/128;
}

template<class States,class Submit>
void Draw(Pass pass,States& rw,Submit submit) {
    if(pass==Pass::Native || !rw.Blended()) return submit();
    if(SplitDepth(pass)) {
        // librw already implements FB_ONLY and respects a masked Z buffer.
        const int saved=rw.Get(DualReference);
        const int dual=rw.Get(DualPass);
        rw.Set(DualReference,Reference(pass));
        if(!dual) rw.Set(DualPass,1);
        submit();
        if(!dual) rw.Set(DualPass,dual);
        rw.Set(DualReference,saved);
        return;
    }
    const int dual=rw.Get(DualPass);
    const int func=rw.Get(AlphaFunction);
    const int ref=rw.Get(AlphaReference);
    rw.Set(DualPass,0);
    rw.Set(AlphaFunction,GreaterEqual);
    rw.Set(AlphaReference,Reference(pass));
    submit();
    rw.Set(AlphaReference,ref);
    rw.Set(AlphaFunction,func);
    rw.Set(DualPass,dual);
}

struct RenderStates {
    bool Blended() const {
        DWORD enabled=0;
        Call(0x3aa4b3,int(D3DRS_ALPHABLENDENABLE),&enabled);
        return enabled!=0;
    }
    int Get(State s) const { return Call<int>(0x3a419e,int(s)); }
    void Set(State s,int value) const { Call(0x3aab43,int(s),value); }
};

// SkyGfx material shaders return straight RGB, including fog. The host
// can request ONE / INVSRCALPHA while fading an atomic. Weight that RGB
// exactly once across both depth passes and leave additive effects alone.
template<class States,class Submit>
void DrawFadingMesh(States& rw,bool straight,BYTE opacity,Submit submit) {
    const bool change=straight && opacity<255 && rw.Get(SrcBlend)==D3DBLEND_ONE &&
                      rw.Get(DestBlend)==D3DBLEND_INVSRCALPHA;
    if(change) rw.Set(SrcBlend,D3DBLEND_SRCALPHA);
    submit();
    if(change) rw.Set(SrcBlend,D3DBLEND_ONE);
}

bool Active() { return visualStyle.Selected() && Read<int>(0xcaf9f0)==1; }
struct Submission {
    BYTE* atomic;
    Pass pass;
};
thread_local Submission current{};

Pass Classify(BYTE* entity) {
    const auto model=Call<short>(0x3a9cde,entity);
    if(model<0) return Pass::Native;
    if(Call<BYTE>(0x3ae04f,model)) return Pass::Tree; // IsTreeModel includes palms
    auto info=Call<BYTE*>(0x3acbf0,int(model));
    if(!info || Call<BYTE>(0x3a52bf,info)!=1) return Pass::Native;
    const auto flags=Field<unsigned short>(info,0x56);
    constexpr unsigned drawLast=1<<6,additive=1<<7;
    if(flags&additive) return Pass::Normal;
    return flags&drawLast ? Pass::Transparent : Pass::Normal;
}

// Use the owning entity while it is available. In particular, a vehicle
// atomic can have an integer ID in place of an atomic model pointer.
template<class Submit>
void Render(BYTE* entity,Submit submit) {
    auto atomic=Field<BYTE*>(entity,0x58);
    if(!Active()) return submit(atomic);
    const auto previous=current;
    current={atomic,Classify(entity)};
    submit(atomic);
    current=previous;
}
void RenderAtomic(BYTE* frame) {
    Render(Field<BYTE*>(frame,0xe0),[](BYTE* a){ Call(0x3af021,a); });
}
void RenderFadingAtomic(BYTE* frame) {
    const float distance=Field<float>(Field<BYTE*>(frame,8),8);
    Render(Field<BYTE*>(frame,0x48),[distance](BYTE* a){ Call(0x3b0d45,a,distance); });
}

template<Pass pass>
void DrawMesh(BYTE* header,BYTE* mesh) {
    RenderStates rw;
    Draw(pass,rw,[&]{ Call(0x3aaa7b,header,mesh); });
}
CBuildingPipeline::DrawMesh WorldDraw(BYTE* atomic) {
    if(current.atomic==atomic) switch(current.pass) {
    case Pass::Tree: return treeDualPass ? DrawMesh<Pass::TreeDual> : DrawMesh<Pass::Tree>;
    case Pass::Normal: return DrawMesh<Pass::Normal>;
    case Pass::Transparent: return DrawMesh<Pass::Transparent>;
    default: break;
    }
    return DrawMesh<Pass::Native>;
}
void DrawVehicle(BYTE* header,BYTE* mesh) {
    auto mat=Field<BYTE*>(mesh,8);
    if(!Field<void*>(mat,0) && !Field<int>(mesh,16))
        return DrawMesh<Pass::Material>(header,mesh);
    DrawMesh<Pass::Transparent>(header,mesh);
}
void DrawObject(BYTE* header,BYTE* mesh,bool straight) {
    RenderStates rw;
    DrawFadingMesh(rw,straight,Field<BYTE*>(mesh,8)[11],[&] {
        DrawMesh<Pass::Transparent>(header,mesh);
    });
}
}
