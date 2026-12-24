param([string]$TextDirectory, [string[]]$Executables = @(), [switch]$TestRender)

$ErrorActionPreference = 'Stop'
if ($TextDirectory) { $TextDirectory = (Resolve-Path -LiteralPath $TextDirectory).Path }
$Executables = @($Executables | ForEach-Object { (Resolve-Path -LiteralPath $_).Path })
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force -Path build,dist | Out-Null
    if ((g++ -dumpmachine) -ne 'x86_64-w64-mingw32') { throw 'Use 64-bit MinGW-w64.' }
    g++ -std=c++17 -O2 -static src/CompileShaders.cpp -ld3dcompiler_47 -o build/CompileShaders.exe
    if ($LASTEXITCODE) { throw 'Shader compiler build failed' }
    & ./build/CompileShaders.exe | Set-Content build/Shaders.h -Encoding ASCII
    if ($LASTEXITCODE) { throw 'HLSL compilation failed' }
    $defaults = [IO.File]::ReadAllBytes("$PSScriptRoot\SkyGfx.cfg")
    "constexpr unsigned char defaultConfig[] = {$($defaults -join ',')};" | Set-Content build/Defaults.h -Encoding ASCII
    $modules = @("src/VisualStyle.cpp","src/BuildingPipeline.cpp","src/PostEffects.cpp","src/ColourCorrection.cpp")
    g++ -std=c++17 -Ibuild -Wall -Wextra -O2 -shared -static -s src/SkyGfx.cpp @modules -o dist/SkyGfx.dll
    if ($LASTEXITCODE) { throw 'Plugin build failed' }
    if ($TestRender) {
        g++ -std=c++17 -Wall -Wextra -O2 -static qa/CheckWater.cpp -o build/CheckWater.exe
        if ($LASTEXITCODE) { throw 'Water test build failed' }
        & ./build/CheckWater.exe @Executables
        if ($LASTEXITCODE) { throw 'Water tests failed' }
        g++ -std=c++17 -Wall -Wextra -O2 -static qa/CheckWaterRender.cpp -ld3d9 -o build/CheckWaterRender.exe
        if ($LASTEXITCODE) { throw 'Water render test build failed' }
        & ./build/CheckWaterRender.exe
        if ($LASTEXITCODE) { throw 'Water render tests failed' }
        g++ -std=c++17 -Ibuild -Wall -Wextra -O2 -static qa/CheckRender.cpp @modules -ld3d9 -o build/CheckRender.exe
        if ($LASTEXITCODE) { throw 'D3D9 test build failed' }
        & ./build/CheckRender.exe
        if ($LASTEXITCODE) { throw 'D3D9 tests failed' }
    }
    if ($TextDirectory) {
        g++ -std=c++17 -Ibuild -Wall -Wextra -O2 -static qa/Check.cpp @modules -o build/Check.exe
        if ($LASTEXITCODE) { throw 'Test build failed' }
        & ./build/Check.exe $TextDirectory
        if ($LASTEXITCODE) { throw 'Menu tests failed' }
    }
    if ($Executables) {
        g++ -std=c++17 -Ibuild -Wall -Wextra -O2 -static -municode qa/CheckBuild.cpp @modules -o build/CheckBuild.exe
        if ($LASTEXITCODE) { throw 'Build verification tool failed to compile' }
        & ./build/CheckBuild.exe @Executables
        if ($LASTEXITCODE) { throw 'Executable compatibility tests failed' }
    }
} finally { Pop-Location }
