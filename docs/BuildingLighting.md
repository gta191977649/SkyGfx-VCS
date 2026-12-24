# SKYGFX-PS2 building lighting test

Select **Graphics Setup > Visual Style > SKYGFX-PS2**. Leave **WorldPipeline=1** and use **Trails ON** for the complete comparison. With Trails off this style retains sector lighting and the timecycle colour filter. Bloom, the three offset draws, history and the enlarged sun are disabled. The original PS2 option remains available as a control.

## Scope

- CVisualStyle keeps the fourth selection in plugins/SkyGfx.cfg under SkyGfxPS2. The game sees the normal PS2 renderer while the new option is selected. Switching between the two PS2 modes skips the native settings callback. Switching to PSP or PC uses the regular graphics settings handler. The plugin has no save-slot dependency.
- CBuildingPipeline binds per-draw constants, submits each mesh once and restores the prior shaders and registers. WorldPipeline=0 bypasses this draw path and the neutral final resolve. Vehicle materials, visibility, water, world assets and sun size are unchanged. The final scene colour does affect all visible objects.
- CPostEffects receives the interpolated timecycle snapshot. Existing settings remain available. Use default intensity, filter count and render count for the reference comparison.

## Trails and colour

The default RadiosityMode=SkyGfx uses the light strips from skygfx_vc CMBlur::RadiosityRender, a 256 by 128 target, four filtering passes and two additive draws. This restores the broader glow requested for Trails. RadiosityMode=GS selects the separate 256 by 256 reconstruction described below. Both modes use the same sector lighting and colour filter. This choice is independent of SunScale. PS2, PSP and PC keep their previous filter selection.

The normal timecycle path in SLUS_215.90 inverts the RGB values at 0x1CE420. The code at 0x1ED240 inverts them again. The packed sprite colour is shifted right by one at 0x40C718. A white copy therefore uses 127/128. The copy exponent at 0x48654C is 9. The display setup at 0x21CB34 selects 640 by 448. ColourFilter.hlsl uses one 512 by 512 snapshot for the three sequential blends and the additive tint. The history pass uses the shifted previous colour. D3D9 texture sampling, the current host projection and the host frame cadence still differ from a GS.

Both SKYGFX-PS2 world shaders truncate the modulated RGB byte product after dividing by 128. Untextured draws use the lit vertex colour directly. It leaves the host alpha and fog paths intact. The sector identification check is per vertex. It does not prove every model came from the console sector format.

## Evidence from SLUS_215.90

Addresses are PS2 virtual addresses from the executable examined with Ghidra. The VU program was also checked with a VU disassembler.

| Stage | Evidence | Port |
| --- | --- | --- |
| Timecycle | 0x1CCD00, 0x1CCF20, 0x1CE44C | Weather and time interpolation supply the primary and additive ambient colours. Read the live host c42 and c41 values. |
| Sector setup | 0x1A6310, 0x1A6FB0, 0x1A6258, 0x23EE10, 0x1CECE8, 0x1CED88 | Truncate ambient channels to bytes. Multiply the primary by 1/255 and 255/248. Multiply the additive by 1/2. |
| VU1 | 0x2654A0, 0x1CEEA0, 0x1CEF18, 0x25E938 through 0x25E978 | Convert the expanded colour, multiply and add, limit to 255 and truncate before texturing. |
| RadiosityMode=GS | 0x1ACE40, 0x32D880, 0x32D918, 0x32DD98, 0x32D258, 0x32D480, 0x32DE50 through 0x32E068 | Subtract using limit shifted right twice. Alternate axial and diagonal strips twice at 256 by 256. Each of seven spans contributes the integer part of sample times 19/128. Composite once using min(strength times 4, 255)/128 at default settings. |
| Blur and history | 0x1ACDC8, 0x1ED3A4, 0x2F0360 | Truncate blur times 0.4 before shifting right once. The history draw uses packed RGBA shifted right by 25. Convert the GS factors to D3D9 blend bytes. |

The anniversary input conversion is a compatibility step. In a noon probe, 7,863 of 7,959 sampled channel values matched floor(n times 255/31). Only invert RGB triples that round-trip exactly on this grid. This does not establish the source format of every mesh. Keep the previous computation for unmatched colours and for tinted or non-unit reference materials. No per-building, weather, time or exposure table ships with this build.

At fast_fix2 RVA 0x6C4830, the host applies another scene-wide scale and bias after composing the frame. A midnight wall sample measured green 119 before post effects, 120.6 after them and 166.2 after the resolve. The test style supplies identity RGB constants at the two uploads and passes alpha through. This is a port decision to bypass an observed host operation. It does not establish the PS2 display transfer function. Special materials, exact GS filtering, sun transition timing and a matched hardware frame remain unverified.

## Continuous strips

The setup at 0x32D258 sets PRIM to 0x5C. Each call to 0x32D480 sends nine pairs of XYZ2 vertices from x = 0 to 256. The GIF tags have PRE clear. No new PRIM or XYZ3 restarts the strip between packets. The right edge of each packet joins the left edge of the next one. These three return spans were missing from the earlier four-sample reconstruction.

FilterLight preserves the order in 0x32DE50. For each return span, JoinStrips interpolates the two endpoint offsets by column and resolves to the nearest texel. This reproduces the strip geometry in one fullscreen pass. It does not emulate every GS rasterization rule. The regression test checks the flat-field recurrence and three positions of a single bright column.

See [Display colour](DisplayColour.md) for the HUD, presentation stage and the current A/B test. The measurements below predate the continuous-strip correction.

## Earlier local verification

Run build.ps1 with -TestRender, -TextDirectory and -Executables for both x64 builds. The tests cover the menu proxy, shader output on D3D9, fallback, constant restoration, alpha, history, device reset and instruction guards. Gameplay testing used fast_fix2 on a separate desktop with a redirected, initially empty user directory. It started a new game without any save slots. Test harnesses are excluded from the package.

The installed DLL was copied back into the isolated test at 1280 by 800. At 06:00, weather 4, switching between styles and toggling Trails off and on restored the glow. A D3D9 single-column highlight produced blue 50 on its adjacent pixel with SkyGfx and 0 with radiosity disabled. Texture, tint, history and device reset checks passed. Two screen sizes were used to check the offset scale.

In the Fort Baxter camera test the initial scripted sequence suppresses the second sun corona at fast_fix2 RVA 0x7C183A. A separate diagnostic run simulated the gameplay branch at this call site in the test process only. It recorded the second corona fading to zero with the hangar in the way and reaching 255 facing the palms at 08:23, weather 4. The installed plugin does not override this condition. The 08:23 views are visual comparisons with different camera poses from the supplied references. A higher proportion of the sky washed out with SkyGfx than with GS.

At weather 0, noon, a 170 by 34 wall patch at (1060, 255) averaged RGB 247, 243, 123 with the new default and 255, 255, 175 in the original PS2 style. The earlier building test using the weaker GS bloom averaged 227, 213, 113. The brighter default is a tradeoff. Peak channel counts after history blending alone would hide highlight loss.
