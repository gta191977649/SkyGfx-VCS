#pragma once

namespace WaterHooks {
void SetWaterColour(BYTE* frame) {
    // Replay the two displaced channel reads. The host already populated
    // RGB in the far colour and RG in the near colour.
    frame[0x146]=Call<BYTE>(0x3a5030);
    frame[0x147]=Call<BYTE>(0x3a4220);
    if(!visualStyle.Selected() || Read<int>(0xcaf9f0)!=1) return;
    const float cameraZ=Read<float>(0x19a5fb8);
    if(!std::isfinite(cameraZ)) return;

    // The PS2 near, intermediate and distant tile batches receive the same
    // alpha. Matching both endpoints also keeps the host's distance blend
    // from introducing a second opacity change between those batches.
    const BYTE alpha=CWaterLevel::GetWaterAlpha(frame[0x147],cameraZ);
    frame[0x127]=frame[0x147]=CWaterLevel::GetBlendAlpha(alpha);
}

Site SiteForBuild() {
    return SelectSite({0x86951f,"e80cbbb3ff888546010000e8f1acb3ff888547010000"},
                      {0x86957f,"e8acbab3ff888546010000e891acb3ff888547010000"},
                      uintptr_t(SetWaterColour));
}

void Prepare(Site& site) {
    if(site.function!=uintptr_t(SetWaterColour)) return;
    memmove(site.replacement+3,site.replacement,12);
    memcpy(site.replacement,"\x48\x89\xe9",3); // mov rcx, rbp
}
}
