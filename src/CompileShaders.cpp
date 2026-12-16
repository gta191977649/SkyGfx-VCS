#include <windows.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <initializer_list>
int main() {
    for (auto entry : {"Threshold","Cross","Diagonal","Compose","Copy"}) {
        ID3DBlob *shader=nullptr, *errors=nullptr;
        HRESULT hr = D3DCompileFromFile(L"src/PostFX.hlsl",nullptr,nullptr,entry,"ps_3_0",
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
