# SkyGfx VCS v0.11.1

Choose **Options → Graphics Setup → Visual Style → SKYGFX-PS2**. Turn **Trails ON** for the look in the screenshots. Both fixes also apply with Trails off.

## Shop shadows

The floor now draws before the display shadows in paired shop interiors. This keeps the tile pattern visible through the shadows around freezers and shelves. The plugin uses the game's swap groups and restores the draw order after the scene. The alpha test, models and textures are unchanged.

## Outdoor lighting

Static 2DFX lamps now cast a brighter pool of light on the ground. The calculation includes the PS2 intensity scale, vertex colour packing, texture modulation and 40-unit draw distance. The lamp position, pedestrian lighting, vehicle reflections and model normals are unchanged.

## Before and after

Both scenes use **SKYGFX-PS2**, **Trails ON** and `RadiosityMode=GS` on Fast Fix 2. Each pair uses the same camera. Click a frame for the full image.

| Scene | v0.11.0 | v0.11.1 |
| --- | :---: | :---: |
| **19:06 · Fidl** | [![Dark blocks cover the tiles around the freezer](../screenshots/v0.11.1/freezer-before.png)](../screenshots/v0.11.1/freezer-before.png) | [![Tile joints remain visible under the freezer shadow](../screenshots/v0.11.1/freezer-after.png)](../screenshots/v0.11.1/freezer-after.png) |
| **00:56 · Little Havana** | [![Dim ground beside the trailer steps](../screenshots/v0.11.1/lamp-before.png)](../screenshots/v0.11.1/lamp-before.png) | [![Warm pool of light under the awning](../screenshots/v0.11.1/lamp-after.png)](../screenshots/v0.11.1/lamp-after.png) |

## Verification

- Tested Fidl with Trails on and off on Fast Fix 2. The stock PS2 style produced identical frames before and after the change. The shop test used staged freezer props.
- Compared the Little Havana trailer lamp with PCSX2 at 00:56. The ground light is closer to the reference, though it remains slightly dimmer near the lamp.
- Checked both supported x64 executables and ran the Direct3D 9 rendering tests.

## Installation

Choose **Full** for a fresh install or **Plugin** if you already use gtavcs20-plugin-loader API v2. Both packages support the original and fast_fix2 x64 builds. Close the game, back up files you plan to replace and extract one ZIP next to `gta_vcs.exe`.

The Full and Plugin ZIPs use your existing game textures and settings. They contain no game executable, replacement TXD, local light colours or optional particle profile.

## Optional game update

[Download Fast Fix 2 for GTA VCS x64](https://github.com/gta191977649/SkyGfx-VCS/releases/download/v0.11.1/x64_fast_fix2.zip). This is the same update published with v0.11.0. Skip it if you already have Fast Fix 2 or prefer the original x64 executable. SkyGfx supports both.

1. Close the game and back up `gta_vcs.exe`, `libmpg123-0.dll`, `Mss32.dll` and `OpenAL32.dll`.
2. Extract `x64_fast_fix2.zip` into the game folder **before installing SkyGfx**.
3. The update replaces `libmpg123-0.dll`. Install **Full** afterwards, or reinstall your existing API v2 plugin loader before using **Plugin**.

A previous Windows Defender alert involved a local test copy of `gta_vcs.exe`. If your antivirus flags this optional update, skip it and use the original x64 build.
