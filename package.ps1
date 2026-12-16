param([Parameter(Mandatory)][string]$Loader)

$ErrorActionPreference = 'Stop'
$Loader = (Resolve-Path -LiteralPath $Loader).Path
if ((Get-FileHash -LiteralPath $Loader -Algorithm SHA256).Hash -ne 'DC3AB60EFF4486DA8E5BCCA72D0303BD8F204A1E960AF61FEF6130401FBD17C5') {
    throw 'Expected dinput8.dll from Ultimate ASI Loader v10.1.3 x64.'
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$files = [ordered]@{
    'scripts/SkyGfx.asi' = "$PSScriptRoot\dist\SkyGfx.asi"
    'scripts/SkyGfx.ini' = "$PSScriptRoot\SkyGfx.ini"
    'dinput8.dll' = $Loader
    'SkyGfx-README.txt' = "$PSScriptRoot\packaging\SkyGfx-README.txt"
    'Ultimate-ASI-Loader-LICENSE.txt' = "$PSScriptRoot\packaging\Ultimate-ASI-Loader-LICENSE.txt"
}
foreach ($file in $files.Values) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing file $file" }
}
$path = "$PSScriptRoot\dist\SkyGfx-VCS-20th-v0.5-x64.zip"
$zip = [IO.Compression.ZipFile]::Open($path, 'Create')
try {
    foreach ($item in $files.GetEnumerator()) {
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $item.Value, $item.Key) | Out-Null
    }
} finally { $zip.Dispose() }
Get-FileHash -LiteralPath $path -Algorithm SHA256
