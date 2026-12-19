#include "../src/SkyGfx.cpp"
#include <vector>
#include <cassert>
#include <fstream>
#include <iterator>
#include <string>
void CheckText(const char* root,int language,const char* file) {
    std::ifstream f(std::string(root)+"/"+file+".gxt",std::ios::binary);
    assert(f);
    std::string raw{std::istreambuf_iterator<char>(f),{}};
    size_t start=raw.find("TKEY");
    assert(start!=std::string::npos);
    uint32_t keyBytes=0,textBytes=0;
    memcpy(&keyBytes,raw.data()+start+4,4);
    size_t data=start+8+keyBytes;
    assert(raw.substr(data,4)=="TDAT");
    memcpy(&textBytes,raw.data()+data+4,4);
    assert(data+8+textBytes<=raw.size());
    const auto unchanged=raw;
    int checked=0;
    for(size_t p=start+8;p<data;p+=12) {
        uint32_t offset=0;
        memcpy(&offset,raw.data()+p,4);
        assert(offset<textBytes && offset%2==0);
        char key[9]{};
        memcpy(key,raw.data()+p+4,8);
        auto value=reinterpret_cast<const wchar_t*>(raw.data()+data+8+offset);
        auto actual=MenuText(language,key,value);
        if(!strcmp(key,"FEM_SCF") || !strcmp(key,"FED_TRA")) {
            assert(actual && actual[0]);
            if(language) assert(wcscmp(actual,L"WINDOWED MODE") && wcscmp(actual,L"TRAILS"));
            ++checked;
        } else {
            assert(actual==value);
        }
    }
    assert(checked==2 && raw==unchanged);
    printf("%s label and option checks OK\n",file);
}
void CheckYCbCrConfig() {
    const std::string defaults(reinterpret_cast<const char*>(defaultConfig),sizeof defaultConfig);
    assert(defaults.find("\nYCbCrCorrectio=1")!=std::string::npos);
    assert(defaults.find("\nStudioRange=")==std::string::npos);
    char dir[MAX_PATH]{};
    assert(GetTempPathA(MAX_PATH,dir));
    assert(GetTempFileNameA(dir,"sgx",0,files.cfg_path));
    auto set=[](const char* key,const char* value){
        assert(WritePrivateProfileStringA("SkyGfx",key,value,files.cfg_path));
    };
    assert(ReadYCbCrCorrection());
    set("StudioRange","0");
    assert(!ReadYCbCrCorrection());
    set("YCbCrCorrection","1");
    assert(ReadYCbCrCorrection());
    set("YCbCrCorrectio","0");
    assert(!ReadYCbCrCorrection());
    set("YCbCrCorrection","0");
    set("YCbCrCorrectio","1");
    assert(ReadYCbCrCorrection());
    assert(DeleteFileA(files.cfg_path));
    puts("YCbCr default, overrides and legacy settings OK");
}
void CheckBrightness() {
    constexpr int alpha[]={141,96,50,4,0,0,0,0,0};
    CBrightness b;
    assert(b.Value()==288 && b.Position()==.5f);
    for(int i=0;i<5;i++) b=b.Adjust(-1);
    for(int i=0;i<=8;i++) {
        assert(b.Value()==140+i*37 && b.Position()==i/8.f);
        assert(CBrightness::Fade(b.Value(),{},false).a==alpha[i]);
        b=b.Adjust(1);
    }
    assert(b.Value()==436);
    auto fade=CBrightness::Fade(140,{240,120,60,140},false);
    assert(fade.r==131 && fade.g==65 && fade.b==32 && fade.a==237);
    assert(CBrightness::Fade(256,{255,255,255,255},true).a==0);
    assert(CBrightness::Fade(436,{0,0,0,255},false).a==255);
    assert(CBrightness::Overlay(251)==121 && CBrightness::Overlay(288)==198);
    float w[]={54/255.f,42/255.f,26/255.f},o[]={101/255.f,97/255.f,91/255.f},d[]={1,1,1};
    CBrightness::SetLightsWithTimeOfDayColour(256,w,o,d);
    assert(w[0]==54/255.f && o[0]==101/255.f && d[0]==1);
    CBrightness::SetLightsWithTimeOfDayColour(288,w,o,d);
    assert(int(w[0]*255)==66 && int(o[0]*255)==116 && int(d[0]*255)==76);
    CBrightness::SetLightsWithTimeOfDayColour(436,w,o,d);
    assert(int(w[0]*255)==149 && int(o[0]*255)==214 && d[0]==1.f);
    const int peaks[]={0,0,1};
    assert(VehicleLighting::FindLight(2,peaks,0,0,0)==2);
    assert(VehicleLighting::FindLight(3,peaks,.9f,.4f,.7f)==-1);
    assert(VehicleLighting::FindLight(3,peaks,.9f,1.f,.7f)==0);
    puts("Brightness steps, fade, ambient and local light selection OK");
}
int main(int argc,char** argv) {
    CheckBrightness();
    assert(argc==2);
    for(int hour=0;hour<24;hour++) {
        auto sun=TimeCycle::SunDirection(hour,0,0);
        auto mirror=TimeCycle::SunDirection(24-hour,0,0);
        assert(std::abs(sun.x+mirror.x)<0.00001f && std::abs(sun.z-mirror.z)<0.00001f);
    }
    auto sun=TimeCycle::SunDirection(8,23,0);
    const float length=std::sqrt(sun.x*sun.x+sun.y*sun.y+sun.z*sun.z);
    assert(std::abs(sun.x/length-.6177f)<.002f && std::abs(sun.z/length-.4482f)<.002f);
    assert(TimeCycle::SunDirection(5,0,0).z>0 && TimeCycle::SunDirection(19,0,0).z>0);
    assert(TimeCycle::SunDirection(4,0,0).z<0 && TimeCycle::SunDirection(20,0,0).z<0);
    assert(VehicleLighting::ReflectionPhase(0,0)==64);
    assert(VehicleLighting::ReflectionPhase(1,0)==32);
    assert(VehicleLighting::ReflectionPhase(-1,0)==96);
    assert(VehicleLighting::ReflectionAlpha(.3f)==19.f/128);
    assert(VehicleLighting::ReflectionAlpha(3.f)==127.f/128);
    puts("Sun path, reflection phase and GS FIX checks OK");
    CheckYCbCrConfig();
    const char* languages[]={"american","french","german","italian","spanish",nullptr,
        "russian","ukrainian","czech",nullptr,nullptr,"chinese","persian","portuguese"};
    for(int i=0;i<14;i++) if(languages[i]) CheckText(argv[1],i,languages[i]);
    for(int id:{-1,5,9,10,14,999}) {
        assert(!wcscmp(MenuText(id,"FED_TRA",nullptr),L"TRAILS"));
        assert(!wcscmp(MenuText(id,"FEM_SCF",L""),L"WINDOWED MODE"));
    }
    assert(!wcscmp(MenuText(11,"FEM_SCF",nullptr),L"窗口化模式"));
    assert(!wcscmp(MenuText(11,"FED_TRA",nullptr),L"经典拖影（Trails）"));
    assert(!wcscmp(MenuText(3,"FED_FLS",L""),L"FULLSCREEN"));
    assert(!wcscmp(MenuText(1,"FED_WND",L" "),L"WINDOWED"));
    assert(!wcscmp(MenuText(7,"FEM_ON",nullptr),L"ON"));
    assert(!wcscmp(MenuText(8,"FEM_OFF",L"  \t"),L"OFF"));
    puts("Missing translations and option fallbacks OK");
    std::vector<BYTE> data(0x19b6654+8);
    game=data.data();
    CCFOSelect trailsEntry{};
    selectTrails=&trailsEntry;
    GetFullPathNameA("build\\test-toggle.cfg",MAX_PATH,files.cfg_path,nullptr);
    GetFullPathNameA("build\\test-toggle.log",MAX_PATH,files.log_path,nullptr);
    for(int style:{0,1,2,0}){
        game[0x19b6654]=style;
        memcpy(game+0xcaf9f0,&style,sizeof style);
        for(int state:{0,1,0,1}){
            post.last=47;
            ChangeTrails(1-state,state);
            for(bool calibrated:{false,true}) {
                assert(CBuildingPipeline::IsEnabled(style,true,enabled,calibrated)==
                       (style==1 && (calibrated || state)));
                assert(!CBuildingPipeline::IsEnabled(style,false,enabled,calibrated));
            }
            assert(FullPipeline()==(style==1 && state));
            assert(!post.last && enabled==state && toggleValue==state &&
                   selectTrails->displayed==state && selectTrails->saved==state &&
                   Option("Enabled",1-state)==state);
            assert(game[0x19b6654]==style && Read<int>(0xcaf9f0)==style);
        }
    }
    // The fourth menu entry must never reach the host serializer.
    static unsigned calls=0;
    for(bool restore:{false,true}) {
        CVisualStyle custom;
        int8_t native=restore ? 2 : 1;
        const char* names[]={"FED_PSP","FED_PS2","FED_PC"};
        CCFOSelect option{};
        option.value=&native;
        option.texts=names;
        option.change=[](int8_t old,int8_t next) {
            assert(old>=0 && old<=2 && next>=0 && next<=2 && old!=next);
            ++calls;
        };
        option.count=2;
        assert(!custom.Attach(option,restore,ChangeVisualStyle));
        option.count=3;
        assert(custom.Attach(option,restore,ChangeVisualStyle));
        assert(custom.Selected()==restore && native==1 && option.count==4);
        assert(*option.value==(restore ? 3 : 1) && !strcmp(option.texts[3],"SGX_PS2"));
        calls=0;
        custom.Change(3);
        assert(custom.Selected() && native==1 && !calls);
        custom.Change(1);
        assert(!custom.Selected() && native==1 && !calls);
        custom.Change(0);
        custom.Change(2);
        custom.Change(3);
        assert(custom.Selected() && native==1 && calls==3);
    }
    puts("Independent styles, ON/OFF menu state, history reset, CFG persistence OK");
}
