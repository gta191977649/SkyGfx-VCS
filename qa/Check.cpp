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
void CheckConfig() {
    const std::string defaults(reinterpret_cast<const char*>(defaultConfig),sizeof defaultConfig);
    assert(defaults.find("\nYCbCrCorrection=0")!=std::string::npos);
    assert(defaults.find("\nStudioRange=")==std::string::npos);
    char dir[MAX_PATH]{};
    assert(GetTempPathA(MAX_PATH,dir));
    assert(GetTempFileNameA(dir,"sgx",0,files.cfg_path));
    auto set=[](const char* key,const char* value){
        assert(WritePrivateProfileStringA("SkyGfx",key,value,files.cfg_path));
    };
    assert(defaults.find("\nTreeDualPass=1")!=std::string::npos);
    auto checkTree=[&](const char* value,bool expected) {
        set("TreeDualPass",value);
        Transparency::LoadSettings();
        assert(Transparency::treeDualPass==expected);
    };
    checkTree("0",false);
    checkTree(nullptr,true);
    checkTree("1",true);
    puts("Tree dual pass default and overrides OK");
    assert(!ReadYCbCrCorrection());
    set("StudioRange","1");
    set("YCbCrCorrectio","1");
    assert(!ReadYCbCrCorrection());
    set("YCbCrCorrection","1");
    assert(ReadYCbCrCorrection());
    set("YCbCrCorrectio","0");
    assert(ReadYCbCrCorrection());
    set("YCbCrCorrection","0");
    set("YCbCrCorrectio","1");
    assert(!ReadYCbCrCorrection());
    for(int state:{1,0}) {
        ChangeColourCorrection(1-state,state);
        assert(bool(yCbCrCorrection)==bool(state) && ReadYCbCrCorrection()==bool(state));
    }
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
static void CheckClouds() {
    using namespace Clouds;
    Weather clear{},overcast{0,1,0},fog{1,0,0},extra{0,0,1},transition{.25f,.5f,.75f};
    assert(clear.Valid() && clear.LowCloudIntensity()==1 && clear.FluffyCloudAlpha()==160);
    assert(!fog.FluffyCloudAlpha() && !extra.FluffyCloudAlpha());
    assert(overcast.FluffyCloudAlpha()==160 && overcast.LowCloudIntensity()==0);
    assert(transition.FluffyCloudAlpha()==40 && transition.LowCloudIntensity()==.25f);
    assert(!GetSunLight(extra,0,0,0).blocked && !GetSunLight(fog,0,0,0).blocked);
    auto cloudy=GetSunLight(overcast,0,0,0);
    assert(cloudy.blocked && !cloudy.red && cloudy.intensity==0);
    assert(GetSunLight(clear,63.99f,0,0).blocked && !GetSunLight(clear,0,64,0).blocked);
    assert(GetSunLight(clear,212,0,0).red && !GetSunLight(clear,213,0,0).red);
    assert(GetSunLight(clear,479,0,0).intensity>0 && GetSunLight(clear,0,480,0).intensity==0);
    // Match the focal lengths measured from the reference matrix and
    // preserve the mask for the same view ray at different output sizes.
    for(float aspect:{1.25f,4.f/3.f,16.f/9.f}) {
        float plane=std::tan(28.f*3.14159265f/180.f)*aspect/(4.f/3.f);
        float adjusted=std::atan(plane)*360.f/3.14159265f;
        auto scale=Projection::ScreenScale(1280,720,aspect,56,adjusted,56);
        // Adjacent representable FOV values must not switch cloud size
        // or the sun mask. Test both sides of the native base lens.
        for(float field:{std::nextafter(56.f,0.f),56.f,std::nextafter(56.f,90.f)}) {
            auto sky=Projection::CloudScale(1280,720,aspect,field,adjusted,56,false);
            assert(std::abs(sky.x-scale.x)<1.e-6f && std::abs(sky.y-scale.y)<1.e-6f);
            assert(GetSunLight(clear,63.f*sky.x/scale.x,0,0).blocked);
            auto scripted=Projection::CloudScale(1280,720,aspect,field,field,56,true);
            assert(scripted.x==.5f);
        }
        auto extent=scale.SpriteScale(1.f/150);
        for(float size:{30.f,40.f,55.f,107.f,202.f,320.f}) {
            assert(std::abs(extent.x*size*scale.x-size*480/150)<.001f);
            assert(std::abs(extent.y*size*scale.y-size*448/150)<.001f);
        }
        float x=scale.x*640/plane,y=scale.y*360*aspect/plane;
        assert(std::abs(x-457.01f)<.01f && std::abs(y-426.54f)<.01f);
        assert(GetSunLight(clear,x*.08311f,-y*.07495f,0).blocked);
    }
    auto sun=GetSunLight(clear,0,0,0);
    auto rim=GetSunLight(clear,0,120,.1f);
    assert(sun.red==200 && rim.red==150 && std::abs(rim.angle-.2292037f)<.00001f);
    assert(GetSunLight(transition,0,240,0).intensity==.25f);
    Colour base{100,50,0};
    auto warm=base.Illuminate(sun.intensity);
    assert(warm.r==255 && warm.g==190 && warm.b==190);
    assert(base.Scale(.25f).g==12 && base.Illuminate(.5f).b==95);
    assert(GetRotation(65536,.5f)==.5f && GetRotation(32768,0)==3.14f);
    for(float wind:{0.f,.25f,.5f,.7f,1.f,2.f}) {
        for(unsigned hz:{24u,30u,60u,90u,120u,144u,165u,240u,0u}) {
            Rotation spin;
            Drift drift;
            float angle=1.5f;
            unsigned turn=0;
            for(unsigned n=0;n<10*(hz ? hz : 60u);++n) {
                const float ticks=30.f/(hz ? hz : (n%2 ? 40u : 120u));
                angle=drift.Advance(angle,wind*.001f*ticks);
                turn=spin.Advance(turn,wind,ticks);
                assert(spin.Advance(turn,wind,0)==turn && drift.Advance(angle,0)==angle);
            }
            assert(std::abs(angle-(1.5f+wind*.3f))<.000001f);
            assert(turn==300*unsigned(18.f+50.f*wind));
        }
    }
    // Exercise an abrupt weather change and a camera turn at the same
    // game times. Keep the fractional state across both boundaries.
    for(unsigned hz:{30u,60u,120u,144u}) {
        Rotation spin;
        Drift drift;
        float angle=1.5f;
        uint32_t turn=0;
        for(unsigned frame=0;frame<10*hz;frame++) {
            const auto second=frame/hz;
            const float wind=second<3 ? .25f : second<6 ? 2.f : .7f;
            const float ticks=30.f/hz;
            const float heading=second<6 ? 1.7f : -1.f;
            angle=drift.Advance(angle,wind*std::sin(heading-.85f)*.001f*ticks);
            turn=spin.Advance(turn,wind,ticks);
        }
        const float expected=1.5f+.001f*(90*2.25f*std::sin(.85f)-120*.7f*std::sin(1.85f));
        assert(std::abs(angle-expected)<.000001f);
        assert(turn==90*(30+118)+120*53);
    }
    puts("Cloud visibility, halo, tint, highlights and rotation OK");
}
int main(int argc,char** argv) {
    CheckClouds();
    for(int hz:{30,60,120,144}) {
        Rain::Emission emission;
        int count=0;
        for(int i=0;i<hz*10;++i) count+=emission.Advance(30.f/hz);
        assert(count==300 && emission.Advance(0)==0);
    }
    for(unsigned a=0;a<256;a++) {
        Rain::Vertex v[5]{};
        v[2].position={3,4,10};
        v[2].colour=0xff000000u|a;
        v[3].v=4;
        Rain::SetStreak(v,{0,0,0});
        auto b=std::min(255,int(a*3.5f));
        assert(v[2].colour==(0xff000000u|unsigned(b)|(b*170/256)*0x10100u));
        assert(std::abs(v[0].position.z-10-11/std::sqrt(1.01f))<.0001f);
        assert(std::abs(v[1].position.x-10.2f)<.0001f && v[3].v==4);
        Rain::SetStreak(v,{3,4,0});
        assert(std::isfinite(v[0].position.x) && v[3].position.y==13);
    }
    puts("Rain streak colour and orientation OK");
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
    float right[3]{};
    VehicleLighting::GetCameraRight(0,0,right);
    assert(right[0]==1 && right[1]==0 && right[2]==0);
    VehicleLighting::GetCameraRight(3,4,right);
    assert(right[0]==.8f && right[1]==-.6f && right[2]==0);
    assert(VehicleLighting::ReflectionAlpha(NAN)==0);
    assert(VehicleLighting::ReflectionAlpha(-1.f)==0);
    assert(VehicleLighting::ReflectionAlpha(1.f)==63.f/128);
    assert(VehicleLighting::ReflectionAlpha(.3f)==19.f/128);
    assert(VehicleLighting::ReflectionAlpha(3.f)==127.f/128);
    puts("Sun path, camera basis and GS FIX checks OK");
    CheckConfig();
    const char* languages[]={"american","french","german","italian","spanish",nullptr,
        "russian","ukrainian","czech",nullptr,nullptr,"chinese","persian","portuguese"};
    for(int i=0;i<14;i++) if(languages[i]) CheckText(argv[1],i,languages[i]);
    for(int id:{-1,5,9,10,14,999}) {
        assert(!wcscmp(MenuText(id,"SGX_YCC",nullptr),L"PS2 COLOR CORRECTION"));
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
