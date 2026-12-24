#include "../src/Game.h"
#include "../src/Water.h"
#include <array>
#include <cassert>
#include <cmath>
#include <limits>
#include <vector>

namespace {
// Substitute the two channel getters. Never call into a game executable.
struct Style {
    bool custom=false;
    bool Selected() const { return custom; }
} visualStyle;
int reads;
template<class T> T Call(size_t thunk) {
    assert(thunk==(reads==0 ? 0x3a5030u : 0x3a4220u));
    return T(++reads==1 ? 37 : 120);
}
#include "../src/WaterHooks.h"

void CheckCurve() {
    using Water=CWaterLevel;
    for(int a=0;a<256;++a) {
        const int base=a<200 ? 200 : a;
        int previous=0;
        for(int step=-1;step<=321;++step) {
            const float z=15.f+step/16.f;
            const int actual=Water::GetWaterAlpha(BYTE(a),z);
            assert(actual>=previous);
            previous=actual;
            if(step<=0) assert(actual==base);
            if(step>=320) assert(actual==255);
            // At quarter intervals the fraction is exact in binary.
            if(step>=0 && step<=320 && step%80==0)
                assert(actual==base+((255-base)*(step/80))/4);
            const int encoded=Water::GetBlendAlpha(BYTE(actual));
            assert(std::abs(encoded/255.0-(actual/2)/128.0)<=0.5/255.0);
        }
        for(int step=321;step>=-1;--step) {
            const int current=Water::GetWaterAlpha(BYTE(a),15.f+step/16.f);
            assert(current<=previous);
            previous=current;
        }
    }
    assert(Water::GetWaterAlpha(110,std::nextafter(15.f,0.f))==200);
    assert(Water::GetWaterAlpha(200,std::nextafter(15.f,35.f))==200);
    assert(Water::GetWaterAlpha(110,25.f)==227);
    assert(Water::GetWaterAlpha(110,std::nextafter(35.f,15.f))==254);
    assert(Water::GetWaterAlpha(110,std::nextafter(35.f,50.f))==255);
    assert(Water::GetBlendAlpha(200)==199);
    assert(Water::GetBlendAlpha(227)==225);
    assert(Water::GetBlendAlpha(255)==253);
}

void CheckFrame(int style,bool selected,float z,int expected) {
    visualStyle.custom=selected;
    memcpy(game+0xcaf9f0,&style,sizeof style);
    memcpy(game+0x19a5fb8,&z,sizeof z);
    std::array<BYTE,0x180> frame{};
    frame.fill(91);
    frame[0x127]=255;
    auto wanted=frame;
    wanted[0x146]=37;
    wanted[0x147]=120;
    if(expected>=0) wanted[0x127]=wanted[0x147]=BYTE(expected);
    reads=0;
    WaterHooks::SetWaterColour(frame.data());
    assert(frame==wanted && reads==2);
}

void CheckSite(const char* file) {
    // The installed site's bytes are also checked by the shared CheckBuild.
    HANDLE input=CreateFileA(file,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    assert(input!=INVALID_HANDLE_VALUE);
    HANDLE mapping=CreateFileMappingW(input,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);
    assert(mapping);
    auto image=static_cast<const BYTE*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,0));
    assert(image);
    int matches=0;
    for(auto version:{GameBuild::Original,GameBuild::FastFix2}) {
        build=version;
        Site site=WaterHooks::SiteForBuild();
        memcpy(game+site.rva,image+site.rva,sizeof site.original);
        if(!site.Prepare()) continue;
        ++matches;
        assert(site.length==22);
        WaterHooks::Prepare(site);
        assert(!memcmp(site.replacement,"\x48\x89\xe9\x48\xb8",5));
        uintptr_t hook=0;
        memcpy(&hook,site.replacement+5,sizeof hook);
        assert(hook==uintptr_t(WaterHooks::SetWaterColour));
        assert(site.replacement[13]==0xff && site.replacement[14]==0xd0);
        for(size_t i=15;i<site.length;++i) assert(site.replacement[i]==0x90);
        for(size_t i=0;i<site.length;++i) {
            game[site.rva+i]^=1;
            assert(!site.Prepare());
            game[site.rva+i]^=1;
        }
    }
    assert(matches==1);
    UnmapViewOfFile(image);
    CloseHandle(mapping);
    CloseHandle(input);
}
}

int main(int argc,char** argv) {
    CheckCurve();
    std::vector<BYTE> memory(0x19a6000);
    game=memory.data();
    for(int style=0;style<3;++style) {
        CheckFrame(style,false,25.f,-1);
        CheckFrame(style,true,25.f,style==1 ? 225 : -1);
    }
    CheckFrame(1,true,15.f,199);
    CheckFrame(1,true,35.f,253);
    CheckFrame(1,true,std::numeric_limits<float>::quiet_NaN(),-1);
    CheckFrame(1,true,std::numeric_limits<float>::infinity(),-1);
    assert(!WaterHooks::SiteForBuild().Prepare());
    for(int i=1;i<argc;++i) CheckSite(argv[i]);
    std::printf("Water curve, blend encoding and style selection passed. Checked %d executables.\n",argc-1);
}
