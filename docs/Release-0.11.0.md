# SkyGfx VCS v0.11.0

Select **Options → Graphics Setup → Visual Style → SKYGFX-PS2** and turn **Trails ON** for the full effect. **F9** toggles Trails. Clouds, rain, tree coverage and water also work with Trails off.

## Sky and weather

- Added low clouds and a second layer of clouds with separate top and bottom colours from the timecycle. Wind, fog, cloud cover and extra sunshine control their motion and visibility.
- Added sunlit cloud edges and cloud occlusion. Clouds fade the halo while the sun core stays visible. Each cloud now uses its own highlight position and strength.
- Fixed stationary-camera cloud flicker and stale sun masking after camera, interior and style changes. Cloud motion now follows elapsed game time across frame rates.
- Corrected the projected size of cloud sprites, the sun core and its halo. Adjusted rain streak direction, shape and colour, plus screen droplet size and spawn timing.

## Particles and fire

- Corrected particle sprite scaling and raised ground impacts by their radius.
- Restored the yellow Molotov impact colour, the expanding ring pattern and the PS2 particle count. The ground fire and damage logic remain under game control.
- Added optional support for a verified 90-system particle profile, including corrected texture bindings for helicopter droplets, balloon bursts and camera flashes. Switching away restores the native definitions.

## Materials and transparency

- Enabled **dual-pass tree alpha testing** by default to reduce bright fringes between overlapping leaves. Set `TreeDualPass=0` for the single-pass PS2 test.
- Revised alpha testing and depth writes for world geometry, transparent objects, characters and vehicles. Texture, vertex and material alpha now combine once on the corrected paths.
- Corrected RGB texture modulation on world, skin and rigid vehicle shaders. Untextured surfaces skip the texture product.
- Adjusted fading materials on characters, objects and vehicles to prevent white flashes. Vehicle reflections fade with material opacity. Untextured glass retains its existing blend correction.
- Restored the blue mission arrow’s wider glow using its current animated size and the PS2 corona opacity.
- Adjusted near and distant water transparency using timecycle alpha, camera height and the PS2 fixed blend weight.

## Installation

Choose **Full** for a fresh install or **Plugin** if you already use gtavcs20-plugin-loader API v2. Both packages support the original and fast_fix2 x64 builds. Close the game, back up files you plan to replace and extract one ZIP next to `gta_vcs.exe`.

The ZIPs use your existing game textures and settings. They contain no game executable, replacement TXD, local light colours or optional particle profile.

## Before and after

Both versions use the same scripted views on fast_fix2 with **SKYGFX-PS2**, **Trails ON**, `RadiosityMode=GS` and the original Anniversary Edition textures. The Molotov shots show the same point in the burst. Camera shake and flame placement vary between runs.

| Scene | v0.10.0 | v0.11.0 |
| --- | :---: | :---: |
| **19:30 · Molotov impact** | [![Ground fire and the rising burst in v0.10.0](../screenshots/v0.11.0/molotov-before.png)](../screenshots/v0.11.0/molotov-before.png) | [![Ground fire and the rising burst in v0.11.0](../screenshots/v0.11.0/molotov-after.png)](../screenshots/v0.11.0/molotov-after.png) |
| **06:00 · Storm clouds** | [![Storm clouds above the fence in v0.10.0](../screenshots/v0.11.0/clouds-before.png)](../screenshots/v0.11.0/clouds-before.png) | [![Storm clouds above the fence in v0.11.0](../screenshots/v0.11.0/clouds-after.png)](../screenshots/v0.11.0/clouds-after.png) |
| **08:23 · Sun through clouds** | [![Backlit palms and the skyline in v0.10.0](../screenshots/v0.11.0/sun-before.png)](../screenshots/v0.11.0/sun-before.png) | [![Backlit palms and the skyline in v0.11.0](../screenshots/v0.11.0/sun-after.png)](../screenshots/v0.11.0/sun-after.png) |
| **06:09 · Tree alpha test** | [![Overlapping palm leaves against the sky in v0.10.0](../screenshots/v0.11.0/palm-before.png)](../screenshots/v0.11.0/palm-before.png) | [![Overlapping palm leaves against the sky in v0.11.0](../screenshots/v0.11.0/palm-after.png)](../screenshots/v0.11.0/palm-after.png) |
| **19:30 · Marker glow** | [![Blue mission arrow at sunset in v0.10.0](../screenshots/v0.11.0/arrow-before.png)](../screenshots/v0.11.0/arrow-before.png) | [![Blue mission arrow at sunset in v0.11.0](../screenshots/v0.11.0/arrow-after.png)](../screenshots/v0.11.0/arrow-after.png) |
