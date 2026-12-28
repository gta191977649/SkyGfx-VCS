# SkyGfx v0.11.1 rendering notes

See [the release notes](Release-0.11.1.md), [clouds and rain](Clouds.md), [particle systems](Particles.md) and [transparency](Transparency.md).

For SKYGFX-PS2 see [the comparison report](Parity.md), [building lighting](BuildingLighting.md), [display colour](DisplayColour.md), [solar calculations](SunAudit.md), [character lighting](PedAudit.md) and [materials](MaterialAudit.md).

Leeds reference [aap/skygfx_vc bfc5ab4](https://github.com/aap/skygfx_vc/tree/bfc5ab4). Scope is the VCS path in the supplied x64 anniversary builds. The port targets Direct3D 9 and librw. It does not claim pixel identity with a PS2 or with the reference mod running on Vice City assets.

## VCSPC materials

The PS2 style with Trails enabled follows the default PIPE_VCS path in
[VCSPC eafa91e](https://github.com/GTAmodding/VCSPC/tree/eafa91e0088fa784b777a8a3f8af0c220a95a396/VCS%20PC).
MaterialPipeline=VCSPC selects the reference shaders with native lighting.
Both x64 vehicle callbacks write the interpolated specular alpha into c42.y
before the draw. Building draws reuse c42 for their material multiplier.
The plugin consumes these constants directly. PS2 smear uses the native
timecycle's interpolated strength and offset at 0x252E564 and 0x252E568.
No extra lighting table, importer or replacement game data is required.
Vehicle brightness can differ from VCSPC, particularly in fog.

* DiffuseVS normalizes transformed normals. The primary directional light
  contributes its cosine. Object ambient uses the 255/128 conversion and clamp
  from SetLightsWithTimeOfDayColour. Specular alpha scales ambient and up to
  six additional directional lights. Multiply the saturated result by paint.
* Both material pipelines premultiply the fogged RGB of untextured translucent
  vehicle materials when the host uses ONE and INVSRCALPHA. This fixes
  overexposed windows while preserving the original alpha.
* With VCSPC materials and SKYGFX-PS2, the renderer copies the scene to a
  128×128 map before the first pedestrian or vehicle draw. The vehicle shader uses normalized
  world normals and a level camera basis. It blends the reflection into
  paint by the material's GS FIX weight before applying fog. Glass and
  fading meshes retain their base alpha. A failed copy skips the reflection.
* Other VCSPC styles run EnvMapPass after the base meshes of an atomic.
  This uses half the floating-point MatFX coefficient or full strength for
  chrome cars. The reflection camera includes sky, horizon, buildings and
  four additive coronas.
  EnvMapSize defaults to 256 for that camera. The private target
  and depth buffer are released on reset. Allocation failure keeps the native
  resolution. The host owns mesh visibility and alpha grouping. The no-reflection mask
  0x6000 is tested via the host's CVisibilityPlugins::GetAtomicId accessor.
  The host may set different flags from VCSPC.
* BuildingVS uses the prelight, material colour, timecycle multiplier and
  surface ambient. The legacy BuildingPS scales RGBA by 255/128.
  SKYGFX-PS2 uses the RGB product below and preserves normalized alpha.
  The base UV transform is applied when present. Native texture decoding, fog, draw distance, water,
  Road Gloss and the independent sun correction stay in place. VCSPC-specific
  YCoCg texture assets and its flare definition file are outside this port.

## SKYGFX-PS2 modulation and blending

The two world paths, supported skinned meshes and the calibrated rigid
vehicle shader share `TextureModulation.hlsl`. Each RGB channel uses
`min(255, floor(vertexByte * textureByte / 128))`. The shader rounds its
normalized inputs to the nearest byte before multiplication. This gives
128 as the neutral input and saturates bright products. The RGB555 check
selects vertex lighting only. Previously, a fallback or a mixed triangle
could use a floating-point product or twice the normalized product.

An untextured world or calibrated rigid draw skips texture modulation.
In the PS2 glass capture, PRIM 0x6C has TME clear even though TEX0
retains a previously bound texture. Sampling a white placeholder would
multiply the lit RGB by 255/128. Vehicle glass still premultiplies
the fogged RGB once when the host uses ONE and INVSRCALPHA.

The converted alpha inputs already use the full normalized range. For
straight alpha, SRCALPHA and INVSRCALPHA interpolate the source and
destination. Treating coverage like a GS RGB byte would make half-covered
leaves nearly opaque. See [coverage and depth](Transparency.md) for the
dual-pass thresholds and KEEP exceptions. [Water](Water.md) uses FIX.
The GS radiosity path in VCS subtracts a threshold, filters light strips
and adds the result. The San Andreas double-destination subtraction
example does not describe these VCS draws.

The D3D9 tests cover the 65,536 vertex/texture byte combinations on each
world path and repeat with texturing disabled. A blue-over-green sweep
checks all 256 material alpha inputs across the tree split. The desktop
blend differed by at most one byte from the GS material packing and
signed shift in this probe. These checks do not establish identical
sampling, interpolation, sorting or framebuffer alpha on both machines.

## Optional Leeds materials and shared frame passes

| Reference | Port | Integration decisions |
| --- | --- | --- |
| src/leeds.cpp and shaders/vs/leedsWorldVS.hlsl | src/Materials.hlsl, WorldVS and WorldPS | Read the game's prelight, timecycle ambient and current ambient light. Use unity prelight scale, zero bias and half saturated emissive for lit geometry. Apply material alpha, 2x textured RGB, ordinary alpha modulation and native fog. Unlit geometry uses its prelight. Preserve the subsequent native Road Gloss pass. |
| src/leedsCarpipe.cpp, leedsCarRenderCallback | VehicleVS, VehiclePS and CRenderer::DrawReflection | Express the fixed function stages as shaders using the host light list, normal matrix, surface, geometry and material flags. Use the native mesh draw for the base pass. Sample the actual MatFX coefficient for the second pass. Blend by source alpha against inverse source alpha with depth writes and fog off. The coefficient is truncated after multiplication by 0.4 and 128, then bounded to one byte. |
| src/pipeswitch.cpp and LeedsCarPipe::RenderEnvTex | src/Pipelines.h | After RenderScene, reuse the engine-owned 128×128 reflection camera and its 0.1 to 250 clip range. Copy the view and orientation, render background, clouds and visible building entities including the reverse alpha list, then four additive moving coronas. Restore view, matrix and primary camera. Reflection UV uses level camera right and world up to remove pitch. |
| VCSPC CPostEffects::Radiosity | src/PostEffects.cpp | Downsample the live scene to 256×128. Subtract half the timecycle limit. Filter four times and add the result to the original frame twice. |
| VCSPC CPostEffects::BlurOverlay | src/PostEffects.cpp | Use the post-radiosity frame for three shifted draws and the additive tint. Blend in the previous completed frame last. |

The anniversary version supplies its own timecycle, mesh assignments, alpha split, light selection, cloud projection, fog and texture data. The native Motion Blur option takes priority over plugin history. The sun-size correction requires Trails. PSP and PC keep native materials and post processing with the v0.7 time-adjusted overlay. SKYGFX-PS2 retains its display, sector, normal and solar direction corrections when Trails is off.

## VCSPC post processing

The PS2 style with Trails enabled follows [VCSPC PostEffects.cpp](https://github.com/GTAmodding/VCSPC/blob/eafa91e0088fa784b777a8a3f8af0c220a95a396/VCS%20PC/PostEffects.cpp) and the integer accessors in [TimeCycle.h](https://github.com/GTAmodding/VCSPC/blob/eafa91e0088fa784b777a8a3f8af0c220a95a396/VCS%20PC/TimeCycle.h). The anniversary game supplies the interpolated radiosity and tint values. The plugin reads intensity at image offset 0x252E50C and limit at 0x252E510.

1. Scale the full frame with linear filtering. Reverse subtract white with an RGB blend factor of integer limit / 2.
2. Clear the destination each pass. Alternate axis and diagonal offsets, preserving all 14 triangles of the reference indexed draw. The three spans between the four quads contribute to the additive blend. Each contribution uses RGB 36/255, with clamped coordinates and an 8-bit render target.
3. At the defaults, add the filtered image twice with a blend factor of four times the timecycle intensity. Intensity=100 leaves this gain unchanged. This restores stronger highlights across the frame, including paint and glass.
4. Truncate the interpolated alpha and offset to integers before drawing. Blend three linear samples shifted right, diagonally and down with integer alpha × 0.8 truncated to a byte. Add the unshifted colour filter from the same snapshot. Blend in history at 32/255 after the first frame.

The port uses camera-sized snapshots and full-range UVs instead of padding the textures to powers of two. It preserves the plugin's master switch, separate colour and smear controls, history reset on style changes and native motion blur override. The sun multiplier is unchanged.

## Compatibility

The loader checks the API, image size and binary identity. The plugin verifies all displaced instruction ranges before writing any. Selected call sites are shown as image offsets.

| Call | Original | fast_fix2 |
| --- | --- | --- |
| Scene and reflection | 0x69af17 | 0x69af67 |
| Vehicle mesh | 0x6c048b | 0x6c04db |
| Building mesh | 0x6c0aaf | 0x6c0aff |
| Arrow corona | 0x84054f | 0x8405af |
| Molotov angle | 0x923a30 | 0x923a90 |
| Molotov ring | 0x923b78 | 0x923bd8 |
| Molotov centre | 0x923cd3 | 0x923d33 |

Keep the offsets and native callback frame layouts tied to the supported builds. The device reset and post shutdown sites release private shaders, frames and render targets. The reflection raster remains owned by the game. Existing configuration files keep their values. See SkyGfx.cfg for optional keys. Leeds follows the native raster size.

## Verification

Run ./build.ps1 -TestRender with x64 MinGW-w64 and Direct3D 9. Supply -TextDirectory and -Executables for local language and image tests. CheckBuild checks the vehicle constant upload in both supported images. CheckRender verifies four reflection sizes and target restoration. It creates a hidden device and exercises threshold, four-pass filtering, a bright line, gain, tint, integer conversion of fractional offsets, frame history, native motion blur, style changes and a resolution reset. The 30, 60 and 120 Hz cases vary the previous timestamp. They measure history weights independently of real-time throughput.

Run ./package.ps1 -LoaderDirectory PATH with the two unmodified v0.5.16 loader binaries. Neither package contains a game executable, user preferences or debug tools.
