#include "../src/SkyGfx.cpp"
#include <cassert>

// Test the shipped instruction bytes in a private copy without running the game.
void CheckExecutable(const wchar_t* file) {
    FILE* input=_wfopen(file,L"rb");
    assert(input);
    uint64_t hash=14695981039346656037ULL;
    for(int ch;(ch=fgetc(input))!=EOF;) hash=(hash^uint64_t(ch))*1099511628211ULL;
    assert(!ferror(input));
    fclose(input);
    const auto detected=IdentifyBuild(hash);
    assert(detected!=GameBuild::Unknown);
    HANDLE exe=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    assert(exe!=INVALID_HANDLE_VALUE);
    HANDLE mapping=CreateFileMappingW(exe,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);
    assert(mapping);
    auto image=static_cast<const BYTE*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,0));
    assert(image);
    constexpr size_t text=0x3a3000, end=0xb1c000;
    game=static_cast<BYTE*>(VirtualAlloc(nullptr,end,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    assert(game);
    memcpy(game+text,image+text,end-text);
    build=GameBuild::Unknown;
    assert(!Install());
    const bool fix=detected==GameBuild::FastFix2;
    build=fix ? GameBuild::Original : GameBuild::FastFix2;
    assert(!Install() && !memcmp(game+text,image+text,end-text));
    build=detected;
    const size_t shift=fix ? 0x50 : 0;
    const size_t sunUpdate=fix ? 0x856f0c : 0x856eac;
    const size_t skin=fix ? 0x974781 : 0x974721;
    const size_t adjust=fix ? 0x600b5c : 0x600b2c;
    const size_t lamp=fix ? 0x81a287 : 0x81a227;
    const size_t projection=0x7c2b20+shift;
    const size_t fade=0x699fbe + shift;
    const size_t atomic=fix ? 0x6a4abc : 0x6a4a6c;
    const size_t fading=fix ? 0x87dcc7 : 0x87dc67;
    const size_t water=fix ? 0x86957f : 0x86951f;
    const size_t clouds=0x7bf9f8+shift;
    const size_t spin=0x7c0cf9+shift;
    const size_t corona=0x7c5413+shift;
    const size_t rain=fix ? 0x8722af : 0x87224f;
    const size_t delta=fix ? 0x60 : 0;
    const size_t drift=0x7c0c96+shift;
    for(auto site:{skin,drift,spin,clouds,corona,rain,0x813c82+delta,0x813c36+delta,0x86fdd4+delta,0x86fed8+delta,0x86ff9f+delta,
                   0x84054f+delta,0x923a30+delta,0x923b78+delta,0x923cd3+delta,sunUpdate,adjust,lamp,projection,fade,atomic,fading,water}) {
        game[site]^=1;
        assert(!Install());
        game[site]^=1;
        assert(!memcmp(game+text,image+text,end-text));
    }
    using Skin=CPedPipeline;
    assert(Skin::Program::Hash(image+0xbc3ac0,Skin::ambientBytes)==Skin::ambientHash);
    assert(Skin::Program::Hash(image+0xbc1c90,Skin::textureBytes)==Skin::textureHash);
    for(int j=0;j<2;j++) {
        DWORD tokens[0xb14/4]{};
        const auto& program=CPedPipeline::programs[j];
        memcpy(tokens,image+(j ? 0xbc4730 : 0xbc3ee0),program.bytes);
        tokens[1]^=1;
        assert(!program.FirstBone(tokens,program.bytes));
        tokens[1]^=1;
        assert(program.FirstBone(tokens,program.bytes));
    }
    // DiffuseVS reads the host specColor alpha from c42.y. Verify both
    // the local assignment and the register upload before the mesh draw.
    assert(!memcmp(game+0x6c0276+shift,"\xf3\x0f\x10\x40\x0c\xf3\x0f\x11\x44\x0d\x78",11));
    assert(!memcmp(game+0x6c0414+shift,"\x4c\x8d\x45\x78\xba\x2a\x00\x00\x00",9));
    const size_t last=0x6c34b1+shift;
    game[last]^=1;
    assert(!Install());
    game[last]^=1;
    assert(!memcmp(game+text,image+text,end-text));
    for(size_t site:{0x69af17+shift,0x6c048b+shift,0x6c0aaf+shift,0x6c4906+shift,0x6c492c+shift}) {
        game[site]^=1;
        assert(!Install());
        game[site]^=1;
        assert(!memcmp(game+text,image+text,end-text));
    }
    assert(Install());
    assert(Read<uintptr_t>(adjust+8)==uintptr_t(BrightnessHooks::Adjust));
    assert(adjust+23+Read<int32_t>(adjust+19)==(fix ? 0x601157 : 0x601127));
    assert(fade+20+Read<int32_t>(fade+16)==0x69a232+shift);
    assert(Read<uintptr_t>(lamp+2)==uintptr_t(AddAnExtraDirectionalLight));
    assert(!memcmp(game+projection,"\x48\x89\xe9\x89\xfa\x48\xb8",7));
    assert(Read<uintptr_t>(projection+7)==uintptr_t(StoreStaticShadow));
    assert(!memcmp(game+corona,"\x48\x89\xea",3));
    assert(Read<uintptr_t>(corona+5)==uintptr_t(CClouds::ProjectCorona));
    assert(Read<uintptr_t>(rain+2)==uintptr_t(RainHooks::TransformRainStreaks));
    assert(Read<uintptr_t>(0x813c82+delta+5)==uintptr_t(CParticle::CalcScreenCoors));
    assert(Read<uintptr_t>(0x813c36+delta+5)==uintptr_t(RainHooks::RenderParticle));
    assert(Read<uintptr_t>(0x86fdd4+delta+5)==uintptr_t(RainHooks::AddRain<0>));
    assert(Read<uintptr_t>(0x86fed8+delta+5)==uintptr_t(RainHooks::AddRain<1>));
    assert(Read<uintptr_t>(0x86ff9f+delta+5)==uintptr_t(RainHooks::AddRain<2>));
    assert(Read<uintptr_t>(drift+2)==uintptr_t(CClouds::UpdatePosition));
    assert(Read<uintptr_t>(spin+2)==uintptr_t(CClouds::Update));
    assert(Read<uintptr_t>(clouds+2)==uintptr_t(CClouds::Render));
    assert(Read<uintptr_t>(sunUpdate+2)==uintptr_t(UpdateSunDirection));
    assert(Read<uintptr_t>(skin+5)==uintptr_t(RenderPed));
    for(size_t site:{0x6c048b+shift,0x6c0aaf+shift}) {
        assert(!memcmp(game+site,"\x48\x89\xe9\x48\xb8",5));
        assert(Read<uintptr_t>(site+5)==(site==0x6c048b+shift ?
            uintptr_t(RenderVehicle):uintptr_t(RenderBuilding)));
    }
    for(size_t site:{0x6c4906+shift,0x6c492c+shift}) {
        assert(Read<uintptr_t>(site+2)==uintptr_t(SetColourCorrection));
    }
    const size_t present=fix?0x965701:0x9656a1;
    const size_t radar=fix?0x6530c8:0x653098;
    assert(Read<uintptr_t>(present+2)==uintptr_t(Present));
    assert(Read<uintptr_t>(radar+8)==uintptr_t(DrawRadarSection));
    const size_t ps2=0x6c33d8+shift, resume=0x6c342b+shift;
    assert(ps2+16+Read<int8_t>(ps2+15)==resume);
    assert(ps2+23+Read<int32_t>(ps2+18)==0xcaf9f5);
    for(size_t site:{0x6c33a5+shift,last}) {
        assert(game[site+12]==0xe9);
        assert(site+17+Read<int32_t>(site+13)==resume);
    }
    VirtualFree(game,0,MEM_RELEASE);
    game=nullptr;
    UnmapViewOfFile(image);
    CloseHandle(mapping);
    CloseHandle(exe);
    printf("%s instruction checks, rejection and render branches OK\n",fix?"fast_fix2":"original");
}
int wmain(int argc,wchar_t** argv) {
    int count=0;
    for(int step=1;step<10;++step) count+=CExplosion::GetFlameCount(step*.55f);
    assert(count==600);
    assert(argc>1);
    GetFullPathNameA("build\\test-build.log",MAX_PATH,files.log_path,nullptr);
    VCSPLUGIN_Context ctx{};
    assert(!Supported(nullptr) && !Supported(&ctx));
    ctx.api_version=2;
    ctx.module=GetModuleHandleW(nullptr);
    ctx.base=uintptr_t(ctx.module);
    ctx.image_size=0x2609000;
    ctx.binary_hash=0x4c051b2262126954ULL;
    assert(!Supported(&ctx));
    ctx.struct_size=sizeof ctx;
    assert(Supported(&ctx) && build==GameBuild::FastFix2);
    ctx.api_version=1;
    assert(!Supported(&ctx));
    ctx.api_version=2;
    ctx.binary_hash=0;
    assert(!Supported(&ctx));
    ctx.binary_hash=0xadb46b9476471303ULL;
    assert(Supported(&ctx) && build==GameBuild::Original);
    ctx.image_size=1;
    assert(!Supported(&ctx));
    for(int i=1;i<argc;i++) CheckExecutable(argv[i]);
    return 0;
}
