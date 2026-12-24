param([Parameter(Mandatory)][string]$LoaderDirectory)

$ErrorActionPreference = 'Stop'
$LoaderDirectory = (Resolve-Path -LiteralPath $LoaderDirectory).Path
# Use the two unmodified release assets from 0xcds4r/gtavcs20-plugin-loader v0.5.16.
$hashes = [ordered]@{
    'libmpg123-0.dll'      = 'd15ad9c8abf554625b9f87580ffa9dfef8dad7b10102a5e2508bd7b803bad514'
    'libmpg123-0-orig.dll' = '931db8aaa4f7060b8e66262f2bc6a4b3ec77c8ff8f175aa9aba44cbfe7cc063e'
}
foreach ($name in $hashes.Keys) {
    $file = Join-Path $LoaderDirectory $name
    if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $hashes[$name]) {
        throw "Expected $name from gtavcs20-plugin-loader v0.5.16."
    }
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
$files = [ordered]@{
    'plugins/SkyGfx.dll' = "$PSScriptRoot\dist\SkyGfx.dll"
    'readme.txt' = "$PSScriptRoot\packaging\readme.txt"
    'LICENSE-VCSPC.txt' = "$PSScriptRoot\packaging\LICENSE-VCSPC.txt"
    'LICENSE-PluginLoader.txt' = "$PSScriptRoot\third_party\gtavcs20-plugin-loader\LICENSE"
}
foreach ($variant in 'Plugin','Full') {
    if ($variant -eq 'Full') {
        $files['LICENSE-mpg123.txt'] = "$PSScriptRoot\packaging\LICENSE-mpg123.txt"
        foreach ($name in $hashes.Keys) { $files[$name] = Join-Path $LoaderDirectory $name }
    }
    $path = "$PSScriptRoot\dist\SkyGfx-VCS-v0.11.0-$variant-x64.zip"
    $temp = "$path.$([guid]::NewGuid()).tmp"
    try {
        $zip = [IO.Compression.ZipFile]::Open($temp, 'Create')
        try {
            foreach ($item in $files.GetEnumerator()) {
                [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $item.Value, $item.Key) | Out-Null
            }
        } finally { $zip.Dispose() }
        Move-Item -LiteralPath $temp -Destination $path -Force
    } finally {
        if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp }
    }
    Get-FileHash -LiteralPath $path -Algorithm SHA256
}
