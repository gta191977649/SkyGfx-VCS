// Included by SkyGfx.cpp after the anniversary renderer bindings.
// Native modes continue to use the original preference and save path.
namespace BrightnessHooks {
constexpr size_t Preference=0x19b5f14;
constexpr size_t FadeAlpha=0x1daeb38;

void Save(CBrightness next) {
    if(next.Value()==brightness.Value()) return;
    brightness=next;
    char value[16];
    snprintf(value,sizeof value,"%d",brightness.Value());
    if(!WritePrivateProfileStringA("SkyGfx","Brightness",value,files.cfg_path))
        Log("Could not save SKYGFX-PS2 brightness.");
}
void Adjust(int direction) {
    if(visualStyle.Selected()) return Save(brightness.Adjust(direction));
    auto& b=Field<int>(game,Preference);
    b=std::clamp(b+32*direction,0,384);
}
float Position() {
    return visualStyle.Selected() ? brightness.Position() : Read<int>(Preference)/384.f;
}
void RestoreDefaults() {
    game[0xc9fb20]=1;
    Field<int>(game,Preference)=256;
    if(visualStyle.Selected()) Save(CBrightness());
}
void SetLightsWithTimeOfDayColour() {
    auto world=Read<void*>(0x1b124c0);
    Call(0x3a9806,world);
    if(!visualStyle.Selected() || !world || !Read<void*>(0x2547528)) return;
    // These are rebuilt every frame. SetAmbientColours and
    // SetAmbientColoursForPedsCars read the same two cached colours.
    CBrightness::SetLightsWithTimeOfDayColour(brightness.Value(),
        reinterpret_cast<float*>(game+0x2547570),reinterpret_cast<float*>(game+0x2547580),
        reinterpret_cast<float*>(game+0x2547590));
}
bool DrawFade() {
    if(Read<BYTE>(FadeAlpha)) return true;
    return visualStyle.Selected() ? !Read<BYTE>(0x19b5f34) && brightness.Value()<256
                                  : Read<int>(Preference)<256;
}
void DrawFadeRectangle(BYTE* frame) {
    auto rect=frame+0x48;
    auto& colour=Field<CBrightness::Colour>(frame,0x24);
    Call(0x3a3ba4,game+0x19a5f80,rect);
    if(visualStyle.Selected() && !Read<BYTE>(0x19b5f34)) {
        const auto fade=Read<CBrightness::Colour>(FadeAlpha+1);
        colour=CBrightness::Fade(brightness.Value(),{fade.r,fade.g,fade.b,Read<BYTE>(FadeAlpha)},
                                 Read<BYTE>(0x19a5ffd)!=0);
    }
    Call(0x3ae446,rect,&colour);
}
int Overlay() {
    const int b=visualStyle.Selected() ? brightness.Value() : Read<int>(Preference);
    // The next block in the host applies the same 16..200 clamp.
    return CBrightness::Overlay(b);
}

void Prepare(Site& site) {
    auto p=site.replacement;
    if(site.function==uintptr_t(Adjust)) {
        // Direction in [rbp+128h]. Rejoin the original settings writer.
        memmove(p+6,p,12);
        memcpy(p,"\x8b\x8d\x28\x01\x00\x00",6);
        p[18]=0xe9;
        const int32_t delta=0x601127-0x600b2c-23;
        memcpy(p+19,&delta,4);
    } else if(site.function==uintptr_t(Position)) {
        // Return the fraction in XMM0 to the shared frontend slider.
        memcpy(p+12,"\xf3\x0f\x11\x85\x8c\x0f\x00\x00",8);
    } else if(site.function==uintptr_t(DrawFade)) {
        memcpy(p+12,"\x84\xc0\x0f\x84",4);
        const int32_t delta=0x69a232 - 0x699fbe - 20;
        memcpy(p+16,&delta,4);
    } else if(site.function==uintptr_t(DrawFadeRectangle)) {
        memmove(p+3,p,12);
        memcpy(p,"\x48\x89\xe9",3);
    }
}
}
