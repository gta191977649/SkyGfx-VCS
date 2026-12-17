# SkyGfx v0.8.1 rendering notes

Reference revision [aap/skygfx_vc bfc5ab4](https://github.com/aap/skygfx_vc/tree/bfc5ab4). Scope is the VCS path in the supplied x64 anniversary builds. The port targets Direct3D 9 and librw. It does not claim pixel identity with a PS2 or with the reference mod running on Vice City assets.

## Material and frame passes

| Reference | Port | Integration decisions |
| --- | --- | --- |
| src/leeds.cpp and shaders/vs/leedsWorldVS.hlsl | src/Materials.hlsl, WorldVS and WorldPS | Read the game's prelight, timecycle ambient and current ambient light. Use unity prelight scale, zero bias and half saturated emissive for lit geometry. Apply material alpha, 2x textured RGB, ordinary alpha modulation and native fog. Unlit geometry uses its prelight. Preserve the subsequent native Road Gloss pass. |
| src/leedsCarpipe.cpp, leedsCarRenderCallback | VehicleVS, VehiclePS and CRenderer::DrawReflection | Express the fixed function stages as shaders using the host light list, normal matrix, surface, geometry and material flags. Use the native mesh draw for the base pass. Sample the actual MatFX coefficient for the second pass. Blend by source alpha against inverse source alpha with depth writes and fog off. The coefficient is truncated after multiplication by 0.4 and 128, then bounded to one byte. |
| src/pipeswitch.cpp and LeedsCarPipe::RenderEnvTex | src/Pipelines.h | After RenderScene, reuse the engine-owned 128×128 reflection camera and its 0.1 to 250 clip range. Copy the view and orientation, render background, clouds and visible building entities including the reverse alpha list, then four additive moving coronas. Restore view, matrix and primary camera. Reflection UV uses level camera right and world up to remove pitch. |
| SLUS_215.90, 0x32D880 | src/Blur.h and src/PostFX.hlsl | Read the live intensity and limit, extract highlights at 256×256, alternate axis and diagonal taps twice, then add the result once. See below for the change from the PC reference. |
| src/postfx.cpp, OverlayRender_leeds | src/Blur.h | Cache the brightened image, draw three point-sampled shifted copies with fractional geometry and truncated 0.8 alpha multiplier. Add the tint from the cache and optionally blend the last completed frame with a fixed 32/255 weight. The first frame after a change has no history. |

The anniversary version supplies its own timecycle, mesh assignments, alpha split, light selection, cloud projection, fog and texture data. It may differ from the original engine in those inputs and in raster precision. The native Motion Blur option takes priority over plugin history. The independent sun-size correction remains optional and is outside the reference rendering path. PSP and PC keep native materials and post processing with the v0.7 time-adjusted overlay. Disabling Trails restores native rendering for every style.

## Radiosity and bright surfaces

v0.8 followed the PC reference strip layout. Its three connecting spans covered the whole buffer, giving seven contributions per pass. This amplified bright paint, glass, headlights and scenery. v0.8.1 uses the US PS2 rendering routine for this stage. Material lighting and reflection coefficients are unchanged.

* At 0x1ACE68 the game passes the interpolated intensity and limit into 0x32D880. The original timecycle stores intensity first. The supported anniversary builds expose the same fields at image offsets 0x252E50C and 0x252E510. All 192 pairs matched the stock US PS2 data after accounting for the swapped columns in the anniversary text file.
* At 0x32DD98 the GS subtracts white with ALPHA 0x62 and FIX equal to the integer limit divided by four, bounded to 0..128. For each channel the result is max(0, input + floor(-255 × FIX / 128)).
* At 0x32DE4C the game alternates two 256×256 targets. Each axis pass reads the four immediate horizontal and vertical neighbors. Each diagonal pass reads the four corners. The loop runs twice. The strip routine at 0x32D480 uses RGB 0x13 and additive blending. Each tap contributes floor(sample × 19 / 128) before summation. The shader computes four contributions in one draw per target.
* At 0x32E068 the GS adds floor(filtered × FIX / 128) using ALPHA 0x68. FIX is four times the live intensity, clamped to a byte. Intensity=100 preserves that value. RadiosityRenderPasses retains the old configuration units, where 2 means one full GS composite and 0 disables it.

The Direct3D port uses native bilinear sampling for resizing and an 8-bit intermediate render target. It does not emulate GS subpixel interpolation or VRAM layout. The change applies to all PS2 highlights with Trails enabled. No vehicle, weather or hour selects a different formula.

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
