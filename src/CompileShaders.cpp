#include <windows.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <initializer_list>
int main() {
    for (auto entry : {"Compose","Copy","WorldVS","VehicleVS","WorldPS","VehiclePS","VehiclePremultipliedPS","ReflectionPS","BuildingVS","BuildingPS","DiffuseVS"}) {
        ID3DBlob *shader=nullptr, *errors=nullptr;
        bool vs=strstr(entry,"VS")!=nullptr;
        auto file=vs || strstr(entry,"PS") ? L"src/Materials.hlsl" : L"src/PostFX.hlsl";
        HRESULT hr = D3DCompileFromFile(file,nullptr,nullptr,entry,vs?"vs_3_0":"ps_3_0",
                                      D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&shader,&errors);
        if(errors) {
            fprintf(stderr,"%s",(char*)errors->GetBufferPointer());
            errors->Release();
        }
        if(FAILED(hr)) return 1;
        printf("static const DWORD %s[] = {", entry);
        auto data = (DWORD*)shader->GetBufferPointer();
        for(size_t i=0;i<shader->GetBufferSize()/4;i++) printf("0x%08lx,",data[i]);
        puts("};");
        shader->Release();
    }
}
