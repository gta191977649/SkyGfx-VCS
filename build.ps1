param([string]$TextDirectory)

$ErrorActionPreference = 'Stop'
if ($TextDirectory) { $TextDirectory = (Resolve-Path -LiteralPath $TextDirectory).Path }
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force -Path build,dist | Out-Null
    if ((g++ -dumpmachine) -ne 'x86_64-w64-mingw32') { throw 'Use 64-bit MinGW-w64.' }
    g++ -std=c++17 -O2 -static src/CompileShaders.cpp -ld3dcompiler_47 -o build/CompileShaders.exe
    if ($LASTEXITCODE) { throw 'Shader compiler build failed' }
    & ./build/CompileShaders.exe | Set-Content build/Shaders.h -Encoding ASCII
    if ($LASTEXITCODE) { throw 'HLSL compilation failed' }
    g++ -std=c++17 -Ibuild -Wall -Wextra -O2 -shared -static -s src/SkyGfx.cpp -lbcrypt -o dist/SkyGfx.asi
    if ($LASTEXITCODE) { throw 'ASI build failed' }
    Copy-Item -LiteralPath SkyGfx.ini -Destination dist
    if ($TextDirectory) {
        g++ -std=c++17 -Ibuild -Wall -Wextra -O2 -static qa/Check.cpp -lbcrypt -o build/Check.exe
        if ($LASTEXITCODE) { throw 'Test build failed' }
        & ./build/Check.exe $TextDirectory
        if ($LASTEXITCODE) { throw 'Menu tests failed' }
    }
} finally { Pop-Location }
