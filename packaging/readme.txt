SkyGfx 0.6 for GTA Vice City Stories 20th Anniversary Edition
Windows x64 | Direct3D 9 | Unofficial graphics patch
Author: nurupo
Contact: episodes27@gmail.com

This patch adds PS2-style radiosity, colour filtering, trails and a sun
size correction. The Graphics Setup menu includes Trails and Windowed Mode
in 11 languages, with English as the fallback.

How to install

1. Close the game. Open the folder containing gta_vcs.exe.
2. Copy the scripts folder there. If upgrading SkyGfx, replace only
   scripts\SkyGfx.asi to keep your existing configuration.
3. If you already use a compatible x64 ASI loader, skip dinput8.dll.
   Otherwise copy the included dinput8.dll next to gta_vcs.exe.
   Keep any existing dinput8.dll until you know which loader it belongs to.
4. Open Options > Graphics Setup and turn on Trails below Motion Blur.
   Choose any Visual Style. Trails and Visual Style are independent.

Expected layout

    gta_vcs.exe                 (your existing game)
    dinput8.dll                 (only if needed)
    scripts\SkyGfx.asi
    scripts\SkyGfx.ini

CONTROLS

Use Trails in the menu or press F9 during gameplay to toggle the patch.
The setting is saved as Enabled in scripts\SkyGfx.ini. Switching styles
preserves Trails. Turning Trails on or off preserves your visual style.

PS2 uses custom radiosity and colour filtering. PSP and PC retain their
native colours and add a two-pixel smear and frame blending. Native
Motion Blur takes priority over frame blending. Sun size correction
applies to all three styles.

The INI entry Trails controls smear and history within the enabled patch.
History=0 removes previous-frame ghosting. Windowed=2 follows the saved
game preference. Use Windowed=1 for the configured window size or
Windowed=0 for fullscreen. Edit the INI while the game is closed.

COMPATIBILITY

Supported x64 gta_vcs.exe builds (SHA-256)

fast_fix2
E8805D4FBB57817C6F020E9368E079344EAE70D9C0323878696F123D7B4F88B7

Original 20th Anniversary Edition
E57637D0914479B396B4B8F1F67ED905DA516C89A8FBC63409709556F95B8318

On a different build the plugin leaves the game unchanged. Check
scripts\SkyGfx.log if the menu entry is missing. No log may mean the
loader did not start the plugin or the folder is not writable.

UNINSTALL

Close the game. Remove scripts\SkyGfx.asi, scripts\SkyGfx.ini and the
generated scripts\SkyGfx.log. Remove dinput8.dll only if it came from
this archive and no other plugins need it.

CREDITS

Independent adaptation for the anniversary edition. Rendering references
include MTA-VCS, VCSPC, reVC and aap's SkyGfx.
https://github.com/aap/skygfx_vc

The included dinput8.dll is Ultimate ASI Loader v10.1.3 x64 by ThirteenAG.
See Ultimate-ASI-Loader-LICENSE.txt for the MIT license.
https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/tag/v10.1.3
