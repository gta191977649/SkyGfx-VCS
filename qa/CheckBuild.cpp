#include "../src/SkyGfx.cpp"
#include <cassert>

// Test the shipped instruction bytes in a private copy without running the game.
void CheckExecutable(const wchar_t* file) {
    const auto detected=IdentifyBuild(file);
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
    const size_t last=0x6c34b1+shift;
    game[last]^=1;
    assert(!Install());
    game[last]^=1;
    assert(!memcmp(game+text,image+text,end-text));
    assert(Install());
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
    assert(argc>1);
    GetFullPathNameW(L"build\\test-build.log",MAX_PATH,logPath,nullptr);
    assert(IdentifyBuild(argv[0])==GameBuild::Unknown);
    for(int i=1;i<argc;i++) CheckExecutable(argv[i]);
    return 0;
}
