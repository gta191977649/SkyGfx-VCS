SkyGfx v0.8.1 for GTA Vice City Stories 20th Anniversary Edition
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

4. Start the game. Enable Trails below Motion Blur in Options > Graphics
   Setup or press F9 during gameplay. Choose PSP, PS2 or PC independently.

Settings and troubleshooting

The first launch creates plugins\SkyGfx.cfg from scripts\SkyGfx.ini if
available. An existing CFG always takes priority. Edit it with the game
closed. Enabled controls the patch. Trails controls smear and history.
Windowed=2 follows the game's preference. Use 1 for windowed or 0 for
fullscreen. PS2 enables Leeds world lighting, two-pass vehicle reflections,
radiosity and colour filtering. PSP and PC keep their native colours
and the v0.7 Trails overlay. All styles support Sun and SunScale.

Optional PS2 settings in [SkyGfx] (defaults apply to existing files)
WorldPipeline=1
VehiclePipeline=1
EnvironmentMapping=1
LeedsEnvMult=0.4
RadiosityFilterPasses=4
RadiosityRenderPasses=2
History=32

RadiosityRenderPasses=2 applies one full PS2 composite. Keep Intensity=100
to use the game's interpolated timecycle strength.

History uses a fixed 32/255 contribution per PS2 frame by default.
Native Motion Blur suppresses the extra history pass.

Check plugins\loader.log for VCSPLUGIN_Init and plugins\SkyGfx.log for
"Graphics patch ready". An unknown build or unexpected instructions will
disable the patch. Installing a game update can overwrite the loader.
Check both audio DLLs again after updating the game.

To uninstall, close the game and remove plugins\SkyGfx.dll. Keep the
loader if other plugins use it. Otherwise restore the original backed-up
libmpg123-0.dll and remove the matching libmpg123-0-orig.dll.

Credits

Plugin loader and SDK by 0xcds4r, v0.5.16. See LICENSE-PluginLoader.txt.
https://github.com/0xcds4r/gtavcs20-plugin-loader/releases/tag/v0.5.16
The Full package includes the upstream release's unmodified mpg123 audio
library as libmpg123-0-orig.dll. See LICENSE-mpg123.txt (LGPL 2.1).
mpg123 project and source archives: https://www.mpg123.de/download/
Rendering references include MTA-VCS, VCSPC, reVC and aap's SkyGfx.
https://github.com/aap/skygfx_vc
