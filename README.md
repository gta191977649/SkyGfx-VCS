# SkyGfx VCS

An unofficial Windows x64 Direct3D 9 graphics patch for **GTA Vice City Stories 20th Anniversary Edition**. It uses the game's timecycle data for PS2-style radiosity, colour filtering, trails and sun size. The aim is to approximate the original look. This is an independent adaptation.

## Install v0.5

1. Download the [player ZIP](https://github.com/gta191977649/SkyGfx-VCS/releases/download/v0.5/SkyGfx-VCS-20th-v0.5-x64.zip). Close the game and back up any existing `scripts/SkyGfx.ini`.
2. Copy the ZIP's `scripts` folder next to `gta_vcs.exe`. If you already have a compatible x64 ASI loader, keep it. Otherwise copy the included `dinput8.dll` next to the game executable. Check any existing DLL before replacing it.
3. Open **Options → Graphics Setup → Trails** below Motion Blur. Trails works independently of Visual Style. Choose PSP, PS2 or PC in any order. Switching styles preserves the Trails setting.

Only the x64 build with this SHA-256 is supported. On other builds the plugin logs the mismatch and exits.

```text
E57637D0914479B396B4B8F1F67ED905DA516C89A8FBC63409709556F95B8318
```

Check the hash with `Get-FileHash .\gta_vcs.exe` in PowerShell. See [the installation guide](packaging/SkyGfx-README.txt) for troubleshooting and removal.

## How the styles differ

PS2 uses the custom timecycle-driven radiosity and colour passes. PSP and PC keep their native rendering and add a two-pixel smear and frame blending. This avoids applying a second colour filter. The sun size correction applies to all three styles. Turning Trails off returns to native rendering without switching styles.

## Settings

The menu follows the active game language, with English fallback. The Simplified Chinese labels are **经典拖影（Trails）** and **窗口化模式**.

| Control | Effect |
| --- | --- |
| Trails or F9 during gameplay | Toggles the patch and saves `Enabled` in `scripts/SkyGfx.ini`. |
| `Radiosity`, `Intensity`, `ColourFilter` | Configure the PS2 glow and colour pass. Intensity is a percentage of the current timecycle value. |
| `Trails`, `History` in the INI | Control smear and frame blending within the patch. Set `History=0` to remove ghosting. Native Motion Blur takes priority over frame history. |
| `Sun`, `SunScale` | Enable the sun size correction and set its scale in percent. |
| `Windowed` | Use `2` to follow the saved game preference, `1` to request a window bounded by Width and Height, or `0` for fullscreen. |

## Build and test

Use Windows x64, PowerShell, MinGW-w64 g++ targeting `x86_64-w64-mingw32` (tested with 13.2.0), and D3DCompiler 47 with its import library. From a checkout, run

```powershell
.\build.ps1
```

The script compiles the HLSL shaders and writes `dist/SkyGfx.asi` and `dist/SkyGfx.ini`. To run the menu tests, supply the TEXT directory of your own installation. The tests check the 11 language files, English fallback, menu state, history reset and INI persistence.

```powershell
.\build.ps1 -TextDirectory 'C:\Games\VCS\TEXT'
```

To create a fresh player ZIP after building, extract the x64 [Ultimate ASI Loader v10.1.3](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/tag/v10.1.3) and run the following command. The script verifies the DLL's SHA-256 and requires a new output filename.

```powershell
.\package.ps1 -Loader '.\loader\dinput8.dll'
```

## Credits

Rendering references include MTA-VCS, VCSPC, reVC and [aap's SkyGfx](https://github.com/aap/skygfx_vc). The player ZIP includes ThirteenAG's Ultimate ASI Loader under its [MIT license](packaging/Ultimate-ASI-Loader-LICENSE.txt). No game files are distributed.
