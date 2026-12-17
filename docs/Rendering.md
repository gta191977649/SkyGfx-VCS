# SkyGfx v0.8 rendering notes

Reference revision [aap/skygfx_vc bfc5ab4](https://github.com/aap/skygfx_vc/tree/bfc5ab4). Scope is the VCS path in the supplied x64 anniversary builds. The port targets Direct3D 9 and librw. It does not claim pixel identity with a PS2 or with the reference mod running on Vice City assets.

## Material and frame passes

| Reference | Port | Integration decisions |
| --- | --- | --- |
| src/leeds.cpp and shaders/vs/leedsWorldVS.hlsl | src/Materials.hlsl, WorldVS and WorldPS | Read the game's prelight, timecycle ambient and current ambient light. Use unity prelight scale, zero bias and half saturated emissive for lit geometry. Apply material alpha, 2x textured RGB, ordinary alpha modulation and native fog. Unlit geometry uses its prelight. Preserve the subsequent native Road Gloss pass. |
| src/leedsCarpipe.cpp, leedsCarRenderCallback | VehicleVS, VehiclePS and CRenderer::DrawReflection | Express the fixed function stages as shaders using the host light list, normal matrix, surface, geometry and material flags. Use the native mesh draw for the base pass. Sample the actual MatFX coefficient for the second pass. Blend by source alpha against inverse source alpha with depth writes and fog off. The coefficient is truncated after multiplication by 0.4 and 128, then bounded to one byte. |
| src/pipeswitch.cpp and LeedsCarPipe::RenderEnvTex | src/Pipelines.h | After RenderScene, reuse the engine-owned 128×128 reflection camera and its 0.1 to 250 clip range. Copy the view and orientation, render background, clouds and visible building entities including the reverse alpha list, then four additive moving coronas. Restore view, matrix and primary camera. Reflection UV uses level camera right and world up to remove pitch. |
| src/postfx.cpp, RadiosityRender | src/Blur.h | Downsample to 256×128, reverse subtract half the integer limit, alternate four axis and diagonal passes. Each pass includes the three connecting strips and four offset quads, each weighted 36/255. Two additive draws use four times the timecycle intensity, clamped to byte range. |
| src/postfx.cpp, OverlayRender_leeds | src/Blur.h | Cache the brightened image, draw three point-sampled shifted copies with fractional geometry and truncated 0.8 alpha multiplier. Add the tint from the cache and optionally blend the last completed frame with a fixed 32/255 weight. The first frame after a change has no history. |

The anniversary version supplies its own timecycle, mesh assignments, alpha split, light selection, cloud projection, fog and texture data. It may differ from the original engine in those inputs and in raster precision. The native Motion Blur option takes priority over plugin history. The independent sun-size correction remains optional and is outside the reference rendering path. PSP and PC keep native materials and post processing with the v0.7 time-adjusted overlay. Disabling Trails restores native rendering for every style.

## Compatibility

The loader checks the API, image size and binary identity. The plugin verifies all 14 displaced instruction ranges before writing any. The three new call sites are shown as image offsets.

| Call | Original | fast_fix2 |
| --- | --- | --- |
| Scene and reflection | 0x69af17 | 0x69af67 |
| Vehicle mesh | 0x6c048b | 0x6c04db |
| Building mesh | 0x6c0aaf | 0x6c0aff |

Keep the offsets and native callback frame layouts tied to the supported builds. The device reset and post shutdown sites release private shaders, frames and render targets. The reflection raster remains owned by the game. Existing configuration files keep their values. See SkyGfx.cfg for optional keys. The camera size follows the native raster.

## Verification

Run ./build.ps1 -TestRender with x64 MinGW-w64 and Direct3D 9. Supply -TextDirectory and -Executables for local language and image tests. CheckRender creates a hidden device and exercises threshold, four-pass filtering, a bright line, gain, tint, fractional offsets, frame history, native motion blur, style changes and a resolution reset. The 30, 60 and 120 Hz cases vary the previous timestamp. They measure history weights independently of real-time throughput.

Run ./package.ps1 -LoaderDirectory PATH with the two unmodified v0.5.16 loader binaries. Neither package contains a game executable, user preferences or debug tools.
