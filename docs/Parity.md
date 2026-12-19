# SKYGFX-PS2 local validation

The tests used SKYGFX-PS2, Trails on, GS radiosity, 100% intensity, 100% sun scale, VCSPC materials and `EnvMapSize=256`. The release uses a 128×128 frame copy for SKYGFX-PS2 vehicle reflections. The original PS2 menu choice remains separate.

## Test conditions

The reference was the PCSX2 MCP d75a0ad Vulkan window running US SLUS_215.90, CRC 4F32A11F. Portable copies had both card slots disabled. Each configuration supplied 56 gameplay window captures. Each also supplied 17 internal F8 PNGs. F8 queued while paused and completed on resume. They are adjacent frames. Exact identity of the internal and window frames is unproven. Two paused window reads were identical at each of three checkpoints. Advancing 15 game frames changed the image each time.

| Reference | Presentation | Internal image | Observations |
| --- | --- | --- | --- |
| Daily | 1280 × 720 content in a 1280 × 960 client, FXAA on | 1920 × 1338 | 3×, 16:9. The widescreen toggle was on. The executable reported missing patches.zip. No widescreen code was verified. |
| Native | 1280 × 960, FXAA off | 640 × 446 | 1×, 4:3. Widescreen off. OSD notifications can cover the top strip. Exclude it from colour checks. |

Both original x64 anniversary runs started a new game on an isolated desktop with user data redirected to a QA directory. Only the offline test read fast_fix2. A prior Defender detection against its test copy remains unresolved. No executable, saved game or emulator configuration was replaced.

The harness logged the proxy style selection 3, Trails 1 and gameplay stage 0, then captured the 1280 × 720 D3D9 buffer before display correction and immediately before the actual Present call. The anniversary output was offscreen. No desktop compositor comparison was made for this side. The real PCSX2 client was captured with PrintWindow using flags 3. Only the letterbox was removed from the primary reference.

The 56 camera directions agreed within 0.004° using logged precision. Player shots use a camera relative to the spawn point. Other shots preserve the recorded PS2 camera in the game world. The anniversary player remains at spawn. Pedestrians, clouds, traffic, pose, streaming distance and projection vary. Field of view was not independently locked. The reference clock can cross a minute between the last draw and memory sampling. The CSV uses the sampled clock.

## Day, dusk and night

Median RGB values below are from fixed rectangles in the 1280 × 720 captures. Each pixel measurement includes the complete display path.

| View | Region, half-open coordinates | PCSX2 daily | Before | After |
| --- | --- | --- | --- | --- |
| 08:23 palms | sky (760,12)–(880,56) | 254,254,254 | 234,232,220 | 254,252,238 |
| 10:00 front | wall (215,224)–(332,320) | 88,77,35 | 93,81,45 | 88,76,35 |
| 10:00 front | map (96,611)–(132,635) | 46,139,28 | 56,140,39 | 48,143,29 |
| 12:00 radar | sky (760,12)–(880,56) | 187,251,251 | 167,232,232 | 177,251,251 |
| 19:48 sunset | sky (760,12)–(880,56) | 65,40,70 | 62,45,77 | 77,45,71 |
| 21:00 barracks | sky (760,12)–(880,56) | 2,2,9 | 17,16,25 | 1,0,10 |
| 21:00 barracks | wall (215,224)–(332,320) | 16,26,24 | 29,35,31 | 15,22,18 |

In the repeatable 10:00 front view, the player torso rectangle measured 117,98,45 on PS2 and 94,73,35 after correction. It spans different amounts of clothing and background. The anniversary player still looks darker. The health bar also retains a different pink. The 19:48 clouds differ. No per-scene colour fit was applied.

[Display and radar](DisplayColour.md) describes the range fix. Across 168 paired frames for the prior DLL, the maximum channel error against its intended output was one. The revised 168 pairs plus nine occlusion checks preserved all RGB bytes at the output transform. The full-range matrix is intentionally neutral. This removes the old raised black floor. It cannot simulate a different HUD blend or soften edges. The pre/post pairs cover startup, main menu, loading, gameplay and menu-option callbacks. A separate in-game pause screen was not captured.

## Sun and weather

[Sun audit](SunAudit.md) records the EE calculations. The shared direction update runs at original RVA 0x856EAC or fast_fix2 0x856F0C. The plugin reuses the host vector and normalization. Only the fourth style changes the trajectory. Sprite size is applied at the two existing size sites with Trails and Sun enabled. The x64 multiplier is applied before the per-corona factor, which can differ from the console multiplication order by floating-point rounding.

The 42-shot matrix used IDs 0, 1, 2, 3, 4, 5 and 7, at approximately 06:00, 12:00 and 18:40, toward the sun and facing the opposite azimuth. ID 6 is an overlay. Both engines were set to the same old and new weather for each static comparison. The PS2 follow camera limits elevation. Its measured forward vector was reused even when the sun was above the central pixel.

Across those 42 directions the median angular error between the anniversary and daily PS2 sun vectors fell from 7.741° to 0.038°. The maximum fell from 8.121° to 0.236°. The 08:23 palm view went from 6.226° to 0.067°. The observations include small clock differences. Direction agreement does not establish highlight or cloud parity.

The daily and updated engines agreed on positive halo fade in 41 of 42 tests when missing entries count as zero. ID 3 at noon was the exception. At (-1515.021, -322.151, 13.801) x64 suppressed the halo across multiple weather settings. Moving the camera by about 0.13 units to the neighbouring noon pose restored the halo under the same weather. Both logged cloud flags were zero. This is consistent with a visibility difference. It does not identify the obstructing object. The 06:00 extra-sunny frame has 19.07% near-white pixels in the new output and 13.33% in the daily window, counting RGB channels all at least 250. Different subjects and projection affect this number. No artificial cap was added.

The 06:00 PS2 turn-away sequence showed halo fade 255, 151 and 21 at frames 6877, 6881 and 6886. The light multiplier recovered from 0.6 to 1.0. The PC runs both showed fade 229 then 151 and disappearance after turning away, and 25, 175, 255 after returning. The sampling cadence differs. Existing timing and compensation constants agreed. The animation checks include weather transitions and camera cuts. The PS2 sequence sampled only the first eight corona slots, so a blank during motion cannot establish absence.

## Materials and post effects

- [Characters](PedAudit.md) documents the first-bone transform and the later character lighting and room preset tests. Both binaries passed the shader signature tests. The isolated original x64 game used the directional variant. The mixed and ambient-only paths have synthetic GPU coverage. Pose-matched NPCs and night lamps still need further comparison.
- [Buildings](BuildingLighting.md) retain the verified sector calculation and fallback. Floor the packed RGB555 product and preserve the existing material safeguards. The plugin applies no blanket reduction in brightness.
- [Materials](MaterialAudit.md) covers fog, water, lights and the Greenwood reflection comparison. Ordinary vehicle materials use the quantized GS FIX and wrapped corona positions. The reflection camera provides a fallback if the frame copy fails. Glass passed synthetic blend regression. A matched white car and taxi, wet roads, alpha at water level, shadow receivers and particle lifetimes remain open.
- Radiosity retains the four GS filter passes at 256 × 256, the seven strip contributions, the quarter-limit subtraction and the clamped fourfold intensity from 0x32D880. The setup at 0x32D258 preserves a1 for the destination call at 0x32D2AC. The three displaced colour draws and additive tint at 0x1ED220 remain separate from the final display conversion. D3D9 point, threshold, history, tint, MSAA 2×/4× and device reset tests passed. The configurable history weight and GPU interpolation still require a frame-locked PS2 comparison.
- All 11 language checks, option fallback, independent style selection, instruction rejection, restoration on failed validation and supported executable checks passed. These results describe the local test build used for the comparison.
