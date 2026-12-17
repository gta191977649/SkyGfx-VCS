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
int main(int argc,char** argv) {
    assert(argc==2);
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
            assert(FullPipeline()==(style==1 && state));
            assert(!post.last && enabled==state && toggleValue==state &&
                   selectTrails->displayed==state && selectTrails->saved==state &&
                   Option("Enabled",1-state)==state);
            assert(game[0x19b6654]==style && Read<int>(0xcaf9f0)==style);
        }
    }
    puts("Independent styles, ON/OFF menu state, history reset, CFG persistence OK");
}
