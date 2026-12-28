SkyGfx v0.12.0 for GTA Vice City Stories 20th Anniversary Edition
Windows x64 | Direct3D 9 | Original and fast_fix2
Author: nurupo
Contact: episodes27@gmail.com

How to install

1. Close the game. Back up any files you plan to replace.
2. If upgrading from an ASI release, move scripts\SkyGfx.asi outside the
   game folder. Leave scripts\SkyGfx.ini in place for the first launch.
   Only remove dinput8.dll if it came with SkyGfx and no other mods use it.
3. Choose one package and extract it next to gta_vcs.exe.

   Plugin  For an existing gtavcs20-plugin-loader API v2 installation.
           Place SkyGfx.dll in plugins. Keep your existing loader.
   Full    For a fresh install. Back up the original libmpg123-0.dll first.
           Install both audio DLLs and the plugins folder from the archive.
           If you already have a custom audio proxy, use Plugin instead
           after setting up a compatible loader.

4. Open Options > Graphics Setup and set both options.

   Visual Style: SKYGFX-PS2
   Trails: ON

   Optional: Turn on PS2 Color Correction below Trails to soften bright
   whites and deepen sunset and neon colours. It defaults to OFF.

   Press F9 to toggle Trails without changing Visual Style.

Settings and troubleshooting

The first launch creates plugins\SkyGfx.cfg from scripts\SkyGfx.ini if
available. An existing CFG always takes priority. Edit it with the game
closed. Enabled controls the patch. Trails controls smear and history.
Windowed=2 follows the game's preference. Use 1 for windowed or 0 for
fullscreen.

SKYGFX-PS2 keeps clouds, rain, tree transparency, water and building
lighting active with Trails off. Turn Trails on
for the full post-processing effects. TreeDualPass=1 reduces fringes
between leaves. Set it to 0 for the single-pass PS2 alpha test.
No additional textures or particle profile are required.
PS2 Color Correction in Graphics Setup defaults to OFF on every visual style.
It applies 16-235 luma and 1.23x chroma to gameplay and the HUD with Trails on or off. Menus keep their original colours.
The brightness slider adjusts gameplay without changing menu brightness.
The original PSP, PS2 and PC styles remain available.

Optional settings in [SkyGfx] (defaults apply to missing keys)
YCbCrCorrection=0
RadiosityMode=SkyGfx
MaterialPipeline=VCSPC
EnvMapSize=256
WorldPipeline=1
TreeDualPass=1
VehiclePipeline=1
EnvironmentMapping=1
LeedsEnvMult=0.4
RadiosityFilterPasses=4
RadiosityRenderPasses=2
History=32

The VCSPC shaders use the lighting and blur values supplied by the game.
No additional data files are needed. Choose MaterialPipeline=Leeds for
the previous materials. LeedsEnvMult only affects Leeds. VCSPC supports
reflection sizes of 128, 256, 512 or 1024.

RadiosityMode=SkyGfx uses the classic glow. Set RadiosityMode=GS to use
the console filter in SKYGFX-PS2. Keep Intensity=100 for the game's
interpolated timecycle strength.

History uses a fixed 32/255 contribution per PS2 frame by default.
Native Motion Blur suppresses the extra history pass.

Check plugins\loader.log for VCSPLUGIN_Init and plugins\SkyGfx.log for
"SkyGfx 0.12.0 x64. Graphics patch ready". An unknown game build or
unexpected instructions will disable the patch. A game update can overwrite
the loader. Check both audio DLLs again after updating the game.

To uninstall, close the game and remove plugins\SkyGfx.dll. Keep the
loader if other plugins use it. Otherwise restore the original backed-up
libmpg123-0.dll and remove the matching libmpg123-0-orig.dll.

Credits

Plugin loader and SDK by 0xcds4r, v0.5.16. See LICENSE-PluginLoader.txt.
https://github.com/0xcds4r/gtavcs20-plugin-loader/releases/tag/v0.5.16
The Full package includes the upstream release's unmodified mpg123 audio
library as libmpg123-0-orig.dll. See LICENSE-mpg123.txt (LGPL 2.1).
mpg123 project and source archives: https://www.mpg123.de/download/
Materials and post processing follow VCSPC by the VCSPC Team. See LICENSE-VCSPC.txt.
https://github.com/GTAmodding/VCSPC
Other rendering references include MTA-VCS, reVC and aap's SkyGfx.
https://github.com/aap/skygfx_vc
