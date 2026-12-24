# Cloud rendering

Select **SKYGFX-PS2** in Graphics Setup. Both Trails settings use the same cloud geometry, lighting and sun mask. Trails still changes the final image. The plugin uses the installed particle dictionary and timecycle data. It does not install new textures or modify saved games.

## Sources

The reference is SLUS_215.90. The reVC implementations of CClouds and CSprite helped identify the layers and sprite variants. The distances and rotation multiplier come from the VCS instructions.

| Operation | EE address | Anniversary original / fast_fix2 RVA |
| --- | --- | --- |
| Accumulate wind displacement | 0x18CD88 | 0x7C0C96 / 0x7C0CE6 |
| Individual rotation update | 0x18CD88, 0x30C984 | 0x7C0CF9 / 0x7C0D49 |
| Outdoor sky draw | 0x18CE80 | 0x7BF9F8 / 0x7BFA48 |
| Project and size a sprite | 0x39FC48, 0x2F9E70 | 0x3AC9FC thunk for both |
| Set sun mask | 0x18DA34 | 0x1DA6B64 data byte for both |
| Read mask for corona 2 | 0x27BFF8 update | 0x7C88A1 / 0x7C88F1 |

The host computes the displacement from wind, camera heading and normalized game time. The plugin carries the float rounding error into the next update. This keeps small steps from disappearing as the stored angle grows. Individual rotation uses the integer rate from the EE calculation at one reference step (50 / 30 game time units). The plugin scales this rate by elapsed game time and carries fractional rotation units between frames. Neither path reads wall time or the display refresh rate. Both return to the host calculation outside SKYGFX-PS2.

The weather update at EE 0x3E3720 interpolates the wind entries at 0x48A0F8. The same eight floats are present in both x64 builds at RVA 0xBA1160. The cloud update reads the unclamped wind value, including hurricane wind above 1. Full fog and extra sunshine suppress the cloud sprites. Full cloud coverage still allows the masked layer to block the halo. Low clouds stay camera-relative as in the original.

| Weather | Wind | Individual rotation units per reference update |
| --- | ---: | ---: |
| Sunny | 0.25 | 30 |
| Cloudy | 0.7 | 53 |
| Rainy | 1 | 68 |
| Foggy | 0 | 18 |
| Extra sunny | 0 | 18 |
| Hurricane | 2 | 118 |
| Ultra sunny | 0 | 18 |

The extra-colours entry is a palette override outside the outdoor weather sequence. The sprite angle uses the low 16 bits times 6.28 / 65536 plus camera roll, from immediate 0x38C8F5C3 at 0x18DA9C.

## Drawing order

The hook runs at the common outdoor exit before depth and blending are restored. It works when the daytime branch skips stars. All textures and rasters are reacquired for the current frame. The previous raster is restored after flushing the buffered sprites. The reflection camera cannot update the main view's mask.

1. Read the live low, top and bottom RGB triplets at 0x252E518 through 0x252E538. They correspond to the nine words at timecycle offsets 0x3320 through 0x3340 on the EE.
2. Draw the 12 low clouds in three additive groups using cloud1 through cloud3. Scale the low colour by one minus the maximum of fog, coverage and extra sunshine.
3. Draw up to 37 cloudmasked sprites with source alpha and inverse source alpha. Alpha is the integer part of 160 minus 160 times the larger of fog and extra sunshine. Zero alpha skips the layer and masking. The projection tables reside in the executable. The world height stays independent of camera height.
4. Blend both endpoint colours towards RGB (255, 190, 190) within 480 reference pixels. The weight is (1 − distance / 480) × (1 − max(fog, coverage)). Within 213 pixels, draw cloudhilit additively in red with intensity truncated from 200 times the weight. Each sprite retains its own bearing and intensity across the two passes. This intentionally corrects the shared last-projection values in the EE highlight loop.
5. A centre within 64 pixels sets the native mask even under full cloud coverage. The existing corona system fades the halo, ID 2, and preserves the solar core, ID 1. No extra fade or brightness curve is applied.

## Projection and tests

The EE projects through the matrix at 0x520A00. The gameplay snapshot had 70 degrees at 0x487484 and 4:3 at 0x487488. Its measured focal lengths were 457.01 and 426.54 on a 640 × 448 surface. The anniversary camera uses a 56 degree base field and adjusts it for the viewport. Convert projected deltas to the reference lens for distance and bearing. Keep the host camera and the on-screen sprite centres unchanged.

The cloud layers use the camera mode check from the game's FOV setter (fast_fix2 0x7CCA20). In gameplay, multiply the widescreen tangent ratio by the base focal-length ratio tan(56°/2) / tan(70°/2). Read the base field from the executable. This keeps cloud size continuous across adjacent floating-point values at 56°. Scripted views bypass that correction. Particles and native corona sprites keep their existing projection.

The native sun screen coordinates can still describe the previous camera when the sky draws. Project the current sun direction from the camera at the native distance of 150 units through the same matrix as the clouds. If the sun fails projection, omit highlights and masking for that frame. Leave the native sun cache and fade alone.

To check temporal stability, hold time, cloud rotation, camera and weather fixed. Alternate the base field with its next representable value, then test a stale off-screen sun cache separately at sunrise. Compare the sky immediately after cloud submission with Trails both off and on. Repeat with normal wind to check that motion continues.

The build tests check the two instruction signatures on each executable, rejection after a byte change, reference projection, threshold boundaries, colour interpolation, weather suppression, rotation wrap and partial steps. For a live check, compare the native halo and core at 06:00 with the same sunny weather before and after a cloud crosses the sun. Repeat with Trails off, turn away from the sun and switch to the stock style. Use the [corona offsets](SunAudit.md) to distinguish cloud masking from building occlusion and post effects.


## Sprite size and rain

Apply the same lens conversion to the sprite extents and the projected centre deltas. At depth z, the reference sprite scales are 480/z horizontally and 448/z vertically. This applies to the cloud layers, highlights, solar core and halo. Preserve the host viewport and the native occlusion and fade logic.

For the five-vertex rain strip, use the horizontal camera-to-centre direction from CWeather::RenderOneRainStreak (EE 0x3E4BD0). The width extends 9 units on either side, and the 11-unit vertical axis leans towards the camera by a slope of 0.1 at the top. Saturate blue after multiplying intensity by 3.5 and derive red and green from that result. Keep the game UVs, alpha and blend state. The separate screen-space droplets use a 640 × 448 reference size, a symmetric horizontal extent and a fractional spawn count per band on the game timer. Both paths follow the selected style with either Trails setting.

## Local particle dictionary

The local comparison uses seven 64 × 64 indexed rasters from the running PS2 game. They are cloud1, cloud2, cloud3, cloudmasked, cloudhilit, raindrop4 and coronastar. Decode the indexed palettes and map GS alpha 0–128 to the D3D 0–255 range with nearest rounding. Preserve the other native chunks and the dictionary order. The cloud mask peaks at 26 on the GS and 52 in the converted texture. No additional alpha gain is needed.

The game loads Models/particle.txd across all visual styles. Replacing it also affects other effects that use coronastar. Restore the original dictionary to revert the texture changes. The plugin code does not distribute or overwrite the dictionary.
