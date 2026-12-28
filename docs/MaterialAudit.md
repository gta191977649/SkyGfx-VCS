# Material and environment audit

The PS2 and anniversary timecycle tables contain the same integer lighting values. The largest confirmed differences in the material paths are the handling of vehicle reflections, the lighting model for rigid geometry and the selection of ambient light when Trails is off. No replacement timecycle or per-weather exposure correction is indicated.

This is a static comparison. The addresses below refer to SLUS_215.90 in Ghidra and RVAs in the original x64 executable identified in [Sun and corona audit](SunAudit.md). Recheck addresses against each executable. Rendered comparisons and plugin tests are separate evidence. No saved game was used for this audit.

## Timecycle inputs

The PS2 resource loader at `0x332484–0x3324D8` and the structure in `librwgta/tools/storiesconv/leedsgta.h` locate the timecycle in the inflated GAME.DTZ image. The pointer at file offset 0xB4 is 0x5931E0. Its tables occupy relative offsets 0x280 through 0x327F. The x64 source is the installed `Data/TIMECYC.DAT`, with eight groups of 24 data lines each. Slot 6 is the extra-colour table. Use [the outdoor weather list](SunAudit.md#weather-and-timecycle) for a scene test.

To repeat the comparison, skip comments and blank lines. For weather w and hour h, compare text row `24*w+h` to element `8*h+w` in each binary array of 192 elements. Number text columns from zero. Advance the binary cursor by 192 times the field width after each array.

| Text columns | Binary format and order | Comparison |
| --- | --- | --- |
| 0–32 | Bytes. Store columns 27–29 in tenths. | All 6,336 match |
| 33–34 | Signed little-endian halfwords, far clip and fog start | All 384 match |
| 35–36 | Bytes. The binary stores intensity before limit. | All 384 match |
| 37–53 | Bytes. Store column 37 in tenths. | All 3,264 match |
| 54–55 | Little-endian single precision, blur strength and offset | See rounding below |

All 10,368 integer fields agree, including world and object ambient, directional light, sky, sun, shadows, fog, clouds and water. Reading the text as float32 changes 92 of 192 blur strengths by at most 0.00004578 and 139 of 192 offsets by at most 0.00000334. All 192 pairs produce the same integer after multiplying strength by 0.4 and truncating. Interpolation between rows can still meet a rounding boundary. The comparison covers inputs only.

## Buildings and lighting

* `0x1CCF20` interpolates four time and weather samples, using eight weather entries per hour. At `0x1CE44C` the ambient and directional fields are multiplied by 1/255. The anniversary equivalents at `0x8561A0` and `0x858462` use the same fields, with division by 255.
* The primary RGB at `0x23EE18` always comes from timecycle +0x3280. The additive RGB used at `0x23EEE0` is packed by `0x1A6258`. The branches at `0x1A633C` and `0x1A63CC` select +0x3298 and +0x32A4 for world and object ambient with Trails on. They select +0x3280 and +0x328C when off. Lightning can override this selection. The multiplier at `0x4878A0` affects the ambient and directional lights. The sector primary has its own source.
* The x64 calls at `0x875813` and `0x87589F` use the thunk at `0x3AECDE`. Its target returns true at `0x875FAB`. That selects `0x252E498` and `0x252E4A4`, the Trails-on fields. The plugin toggle alone does not change that native decision. An off-state comparison must account for the different ambient inputs.
* `0x1CECE8` and `0x1CED88` supply the prelit scale and additive offset. The VU1 upload from `0x25E890` converts input colour to float, multiplies and adds, caps the result and truncates. This agrees with the arithmetic in `LightSector` for matched colours. [Building lighting](BuildingLighting.md) describes the RGB555 round-trip check and the fallback for tinted materials. A vertex matching the byte grid does not identify the source mesh. In SKYGFX-PS2 this test changes vertex lighting only. Both matched and fallback colours use the same texture product, even on a triangle with mixed inputs.
* SkyGfx's `src/buildingPipe.cpp` also reads live timecycle and corona inputs. Its light selection cannot establish the VCS sector formula. The VCS instructions above take precedence. There is no evidence here for darkening every building by a fixed amount.

## Vehicle lights and glass

The [brightness and lighting update](Brightness.md) adds a separate rigid shader for lit vehicle meshes with normals and no prelighting in SKYGFX-PS2. The following DiffuseVS observations describe the retained fallback.

The callbacks at `0x39E828` and `0x39EC18` dispatch light setup through `0x1A73E0`. For an ordinary rigid lit draw, `0x1A70B0` computes each ambient channel as `min(255, trunc(1.6 * trunc(255 * channel)))`. Directional colours use `min(255, trunc(255 * channel))` at `0x1A7260`. `0x40F428` normalizes and negates the direction. `0x40F4B8`, `0x40F530` and `0x40F5A0` write the directional, ambient and limit vectors.

The rigid VU1 image is the range `0x2F13D0–0x2F18C0` excluding the end, selected at `0x40F5E0`. Decoding it with `gta-vcs-recomp/tools/vudis.py` at VU1 byte address 0x2700 shows four directional lanes, material RGB divided by 510 at 0x2800–0x2878 and a 1/128 conversion for packed normals at 0x2888–0x28B8. The output uses a channel limit and FTOI0 before texturing. The rigid and [skinned](PedAudit.md) uploads have different normal inputs.

The VCSPC `DiffuseVS` path normalizes floating-point normals, applies surface properties, scales ambient by 255/128 and uses a white first directional light. It also scales ambient and later lights by the host vehicle parameter. These operations differ from the rigid VU1 sequence. A faithful replacement needs a per-draw check of the host light list, normal conversion and material colour. Applying the 1/128 factor to a decoded unit normal would scale it twice.

The material colour setter at `0x39E7F0` keeps RGB and packs alpha as `(A+1)>>1` before `0x2F5EA0` writes quadword 51. The D3D9 glass fix handles a separate issue. With ONE and INVSRCALPHA, straight untextured glass RGB needs premultiplication after fog. Preserve coverage when evaluating the reflection pass. A visibility test should include a backlit windshield, untextured side glass and an opaque white body in the same frame.

## Reflections

The original plugin followed the two desktop implementations in `skygfx_vc/src/leedsCarpipe.cpp` and `VCSPC/VCS PC/NeoCarpipe.cpp`. The latter draws 38- and 89-pixel coronas along a continuous 127-pixel span. Fixed pixel sizes cover the wrong fraction of a redirected 256-square texture.

* At `0x35CA44–0x35CA7C` SLUS passes exponents 7 and 7 to `0x2F39D8`. It draws an unblended frame copy into a 128 by 128 target, with PRIM 0x31C and vertices from `0x2F3BF8`. `0x21F040` reaches the routine via `0x35CD78`, after `0x21EEF0` and before `0x35CD98`. The UV corners span the entire input framebuffer. In SKYGFX-PS2 with Trails and VCSPC materials, the plugin captures the scene before the first pedestrian or vehicle draw in the host scene call. It resolves multisampling at the original dimensions and scales to 128 by 128. A failed copy disables the reflection for that frame.
* At `0x35CA90–0x35CC74` the camera forward components at `0x6F44E0` and `0x6F44E4` determine the phase. Use zero angle when both components are zero, otherwise `atan2(-x, y)`. Quantize `(angle * 0.15915494 + 0.5) * 128` to an integer. Six floats at `0x4887FC` yield the large sprite at phase + 25, y 0, size 89 and the small sprite at phase + 115, y 12, size 38. Each is drawn again 128 pixels to the left. Scale the integer positions and sizes by the actual target width divided by 128.
* `0x39E618` derives a level horizontal basis from camera forward and the negative vertical axis initialized at `0x39FB70`. `0x2F38D0` stores both vectors. The VU1 upload at `0x2D08F0` scales packed normal inputs with 1/256, adds the centre offset and multiplies by Q. The host shader uses a half-scale with decoded normals.
* `0x39EA58–0x39EAFC` and `0x39F7E0–0x39F874` read the environment coefficient through `0x42C2D0`. The ordinary path quantizes `clamp(coefficient * multiplier * 0.5, 0, 1) * 255` to a byte. `0x2F3908` stores it. `0x2F3F2C–0x2F3F84` shifts the byte right by one to obtain FIX for ALPHA_2. With the default environment flags, the blend weight is FIX/128, independent of sampled texture alpha. For coefficient 0.3 and multiplier 1, FIX is 19. A fixed value of 19 for all vehicles would be incorrect.
* `0x1090F8` calls `0x2289A0` for a special pass with an hour-dependent multiplier. `0x109288` restores it to 1. The forced-zero and forced-full branches in the PS2 callbacks are separate from ordinary material quantization.

The SKYGFX-PS2 vehicle shader follows salf_ext's CCarFXRenderer and Vehicle.hlsl. It samples the clean scene copy without the extra corona sprites documented above. For horizontal camera forward (x, y), the right vector is normalized (y, −x, 0). A vertical camera falls back to (1, 0, 0). Each vertex projects its normalized world normal onto the right and up axes. Linear wrap sampling and the material FIX weight mix scene RGB with the base colour before fog. The material retains its own coverage through both alpha passes. See `VehicleLighting.h` and `ReflectionBuffer.h`. The host draw lists may include different transparent meshes at capture time.

### Opening military truck

* **PS2 code.** In SLUS_215.90, Ghidra shows `0x21EFB8` calling `0x35CD78` → `0x35C9E0` before the later entity loop at `0x35CD98`. The latter visits entities with types 2 and 3. The basis calculation at `0x39E618` runs once per frame. These observations establish the order of the calls, not the contents of every PS2 framebuffer.
* **Host observations.** The old 128×128 capture showed the truck already on screen. The next draw sampled its own silhouette. A diagnostic copy before the first vehicle excluded the truck but still included the seated driver. On the tower pan, the abrupt darkening moved from frame 529 to 533. Capturing before the first pedestrian or vehicle excluded both. The two material weights in the diagnostic log stayed at 0.1953125 and 0.046875 across the original jump.
* **Implementation.** Arm the capture at scene start and consume it once, even on failure. Resolve MSAA before reducing the image. Linear reductions through 512 and 256 pixels, when supported by the input dimensions and device, limit aliasing. On a flat panel, several hundred pixels can share one map coordinate. A 3×3 bilinear sample pattern narrows to a single sample as the projected UV footprint reaches one texel per pixel. These filters are desktop adaptations. There is no temporal history or per-model override.
* **Reproduction.** Start a new game in the original x64 anniversary build with SKYGFX-PS2, VCSPC materials, Trails and PS2 Color Correction enabled. Record at 1920×1080 with a fixed 30 Hz simulation. Compare the approach, tower pan, front pass and turn with the same camera track and environment mapping disabled as a control. Inspect the cab door, side boards and rear. The desktop test used D3D9 through DXVK. A direct PS2 capture of these shots remains unverified.

The original and updated builds and the reflection-off control logged identical camera positions and directions across 816 frames. With display correction enabled, the median green channel in the cab sample (x 1040–1059, y 820–839) went from 68 to 42 between capture frames 527 and 529 in the original and from 68 to 65 in the update.

The motion check samples every sixth pixel in each axis in frames 172–309, 484–605, 621–726 and 735–940. For adjacent frames within each interval, subtract the control green channel from each run, then take the absolute change. Include pixels only when the control changes by less than three levels and the current control is between 5 and 189. Across 568 transitions, the peak number of samples changing by more than 16 levels fell from 8,745 to 1,297. The total above 16 fell from 47,009 to 34,302. Smaller changes still occur. Counts above eight increased from 86,747 to 94,497 as more panels reflected the sky and transitions spread over several frames. This is a screen-space diagnostic, not a measure of PS2 accuracy.

### Greenwood roof reflections

In the earlier two-pass implementation at Fort Baxter, a stationary Greenwood at 14:13 in weather 0 showed long bands across the roof in both the PCSX2 window and SKYGFX-PS2 with Trails on. The test used the same parking spot and replayed the recorded camera position and direction. The two projections show different amounts of sky. Matching the skyline with a small pitch adjustment reproduced the cyan bands. The exact colours and spacing vary with the view.

The original setup at `0x2F3DD0` writes 0 to CLAMP_2 and 0x60 to TEX1_2. The observed D3D9 draw used repeat addressing and linear minification and magnification. The VU1 program projects vertex normals into the map. Near-horizontal panels can stretch a narrow strip near its top across much of the roof.

In an isolated diagnostic build, skipping only the reflection draw removed the bands. Switching the sampler to clamp left the tested roof region unchanged. No model, texture or per-vehicle adjustment is needed to reproduce this behaviour. This check covers the observed sampling modes and appearance, without establishing a pixel match.

## Other passes

| Pass | Evidence and remaining check |
| --- | --- |
| Corona compensation | PS2 `0x27C308` recovers 0.03 per time step up to 1. The visible ID 2 path at `0x27C284` subtracts 0.06 per step down to 0.6. The fade uses 15 per step. The x64 arithmetic at `0x7C861B`, `0x7C8C27`, `0x7C89D7` and `0x7C8A98` agrees. Occlusion and frame timing still affect the transition. |
| Fog | `0x1CE438–0x1CE558` and x64 `0x85840B–0x85845C` compute the same integer fog RGB from (sky top + 2 × sky bottom) / 3. Compare per-camera start, far clip and interpolated depth separately. |
| Water | `0x270830` in `0x2705C8` floors the water alpha byte at 200. Between camera Z 15 and 35 it adds the truncated fraction of the distance to 255, then uses 255 above 35. The limits are at `0x487520` and `0x487524`. In 82 of 192 input rows alpha is below 200. The x64 getter at `0x861EF0` supplies truncated alpha directly at `0x86952A`. Downstream geometry blends need a separate water-level comparison before changing this path. |
| Shadows | The PS2 consumers at `0x38A170` and `0x38DB94` read separate shadow and light-shadow fields at +0x3304 and +0x3306. The tables match. Shadow shape, depth bias and receiver blending remain unverified. |
| Particles | `0x1E9078` indexes 0x84-byte type records. A colour argument with zero alpha selects the type colour and optional variation. Compare the same particle type, age and coverage before interpreting a brightness difference. No particle shader match was established. |

## Verification criteria

1. Check sky-facing and shaded surfaces with the same clock, weather, camera, visibility and Trails state. Capture the pre-effect and final frames separately. Record primary and additive ambient at the draw.
2. Rotate the camera on a parked car. Compare the direction of the reflected skyline and check the roof, side windows and fading bodywork. Check coefficients 0, 0.3 and 1 with multiplier 1. The ordinary weights are 0, 19/128 and 63/128.
3. Check an untextured window against a textured window, then disable environment mapping. Confirm the glass diffuse path still respects coverage. Check the other visual styles for unintended changes.
4. Treat a static match as evidence for the named arithmetic only. A comparison with PCSX2 needs visible geometry, matched camera and weather, and the final displayed frame.
