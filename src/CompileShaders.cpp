#include <windows.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <initializer_list>
int main() {
    for (auto entry : {"GradeDisplay","Compose","Copy","FilterLight","AddLight","CopyColour","ApplyColour","WorldVS","VehicleVS","WorldPS","VehiclePS","VehiclePremultipliedPS","ReflectionPS","BuildingVS","BuildingPS","DiffuseVS",
                       "RigidVS","RigidPS","RigidPremultipliedPS","PedAmbientVS","PedDirectionalVS","PedMixedVS","PedPS"}) {
        ID3DBlob *shader=nullptr, *errors=nullptr;
        bool vs=strstr(entry,"VS")!=nullptr;
        auto file=vs || strstr(entry,"PS") ? L"src/Materials.hlsl" : L"src/PostFX.hlsl";
        if(!strncmp(entry,"Ped",3)) file=L"src/PedLighting.hlsl";
        HRESULT hr = D3DCompileFromFile(file,nullptr,D3D_COMPILE_STANDARD_FILE_INCLUDE,entry,vs?"vs_3_0":"ps_3_0",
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
