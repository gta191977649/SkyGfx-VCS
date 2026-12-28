# Display brightness and object lighting

Select **SKYGFX-PS2** and open Display > Brightness. The plugin stores the selection in the SkyGfx.cfg key `Brightness`. A missing value starts at 288. Moving the slider changes the console setting independently of Trails. Switching to a stock style exposes the anniversary setting again. The renderer uses no game save. The anniversary menu keeps its twelve drawn segments and shows the fraction of the eight console intervals.

The brightness slider affects gameplay only. Menus keep their native brightness at every slider position. The independent [PS2 Color Correction](DisplayColour.md) option also bypasses the frontend.

## Measurements

In a card-free SLUS_215.90 session, the settings object at `[0x48F3D0]+0x10` started at 288. Left and right inputs stopped at 140 and 436. Each input changed the value by 37. Both directions were checked. The original x64 port uses 0 through 384 in steps of 32 and resets to 256.

| Console value | 140 | 177 | 214 | 251 | 288 | 325 | 362 | 399 | 436 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Original console menu black alpha (omitted by design) | 127 | 111 | 95 | 79 | 63 | 47 | 31 | 15 | 0 |
| Gameplay black alpha without a fade | 141 | 96 | 50 | 4 | 0 | 0 | 0 | 0 | 0 |

* `0x21F7D8` draws the menu overlay. `0x21D068` computes the combined camera fade and brightness rectangle with integer division, truncation and a saturating alpha increase. The original renderer handles the separate white flash. `0x1AC5EC` selects a different alpha for the type 4 overlay.
* `0x1A6310` increases cached ambient above 256. With `x = value/256 - 1`, the world multiplier is `1 + 1.8000001*x` and the object multiplier is `1 + 0.6*(x+x)`. The cached directional colour is derived from adjusted world ambient. The live directional light has already been submitted. No second brightness factor belongs in the skin shader.
* At noon in weather 0, the red world ambient sent to `0x1CED88` was 53, 66 and 122 at 256, 288 and 436. The corresponding pre-truncation values were just below 54, 66.15 and 122.34. The x64 shader register c41 received 54, 66.15 and 122.34. Small differences in time interpolation can change a byte at an integer boundary. The object light at `0x1A70B0` was approximately 101, 116 and 186.

## Objects and lamps

The ordinary lit rigid path uses the same quantized light colours and GS modulation as skin. See [material audit](MaterialAudit.md) for the VU1 programs. The additional directional light path applies the half intensity in `0x40E380` after the host distance and cone attenuation. `0x1A6B80` selects up to three extra lights by truncated peak component. The native game supports four extras. Lighting and the MatFX reflection blend have independent weights.

The optional local command below reads a user's extracted resource image and the installed map. It retains only unique light groups that match by layout. Run it from the repository with PowerShell 7. No data from the resource image is required for general brightness or shader operation.

```powershell
python qa/MatchLights.py $dtz "$game/Data/maps/airportN/airportN.ide" | Set-Content -Encoding ascii "$game/plugins/SkyGfx.lights"
```

The tested pair matched seven fixtures on model 1510 and three on 1518. Their map colours differ between editions. The release packages use the installed map colours and omit this optional file. The plugin substitutes the matched colour on a private copy after checking model, position, light type, radius and original RGB. Remove the optional file to retain all installed map colours.

The tests cover a discrete light budget, bright and dim settings, the two x64 instruction layouts, real D3D9 shader output and an isolated original x64 session. A split-colour frame verifies the full-width reflection copy and checks that clearing depth preserves both halves. The test also exercises 2× and 4× MSAA resolves, resolution changes and device resets. In the game, the 900th environment update reported a 128×128 frame source and 9,632 reflection draws.

The map comparison is limited to the tested groups. Differences in draw order, assets, field of view, integer rounding and dynamic actors can still alter the final image.

## Fort Baxter spot checks

These are mean RGB values from 24 by 24 pixel patches on the shirt in the final 1280 by 720 output. Coordinates are patch centres in the active image. The three columns use their respective default brightness settings. Both PCSX2 and SKYGFX-PS2 use Trails. The stock column has no SkyGfx plugin.

| Time and weather | PCSX2 | SKYGFX-PS2 | Stock PS2 style |
| --- | --- | --- | --- |
| 19:30, 4 | 101, 69, 37 at (639, 395) | 145, 91, 44 at (650, 414) | 234, 105, 34 at (630, 414) |
| 21:00, 0 | 62, 45, 28 at (635, 407) | 102, 67, 41 at (640, 422) | 184, 86, 46 at (640, 422) |

Both scenes show less orange light on the shirt. It still looks brighter than the console reference. Pose and screen coverage differ, so these samples cannot establish a global brightness factor. The 08:23 comparison locks the cameras toward the palms. Only the emulator player occupies the foreground in that view.
