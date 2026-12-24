# Water transparency

The SKYGFX-PS2 style uses the current timecycle water alpha and the camera's world Z. TRAILS can be on or off. The other styles keep the game's original near and distant colours. The change leaves the water texture, RGB, waves, draw distance and render states under game control.

## PlayStation 2 evidence

In SLUS_215.90, the water pass at `0x2705C8` reads the low byte of the truncated float at `*(0x486838) + 0x335C`. The block at `0x270830–0x270960` applies a minimum of 200 and reads camera Z at `0x6F4508`. The two heights at `0x487520` and `0x487524` are 15 and 35. Above 35 the result is 255. Between 15 and 35 the game divides first, multiplies the remaining range by this fraction, then converts the increment to an integer at `0x30C984`. The separate distance calculation does not affect alpha.

Both tile batches at `0x4874B0` and `0x4874B4` receive the adjusted alpha via `0x2EC540`. The near batch at `0x4874A8` receives the same value at `0x271FE8`. The GS packet builder at `0x2EC3A8–0x2EC3EC` writes ALPHA_1 with selector `0x64` and FIX equal to the byte shifted right once. The resulting colour is `(source - destination) * FIX / 128 + destination`. D3D9 takes an 8-bit normalized coefficient, so the plugin encodes the nearest byte to `255 * FIX / 128`.

| Input alpha | Camera Z | Adjusted byte | FIX | D3D9 byte |
|---|---|---|---|---|
| 120 | 15 | 200 | 100 | 199 |
| 120 | 25 | 227 | 113 | 225 |
| 120 | 35 | 255 | 127 | 253 |

## Anniversary Edition

The following addresses are original x64 RVAs. Add `0x60` to the listed water functions and instructions for fast_fix2. Data and getter thunks are shared.

- The getter at `0x3A4220` forwards to `0x861EF0` and truncates the float at `0x252E554`. Camera position starts at `0x19A5F80 + 0x30`, with Z at `0x19A5FB8`.
- The game sets distant alpha to 255 at `0x869502`. The hook at `0x86951F` replays the blue and alpha getters and updates the two alpha bytes at `rbp + 0x127` and `rbp + 0x147`. An invalid camera height leaves the original outputs intact.
- The game enables vertex alpha and source-alpha blending at `0x869561–0x869589`. Near and distant paths copy colour at `0x868358` and `0x865A21–0x865A4E`. The intermediate path at `0x866C60–0x866CD0` multiplies the alpha difference by a converted distance factor. Equal endpoints make this term zero. The later edge fades in `0x86D0D0` remain intact. The stock `waterclear256` raster in both copies of `particle.txd` has no alpha channel.

## Verification

`qa/CheckWater.cpp` sweeps all 256 input bytes in both height directions, checks boundary cases, style selection and frame writes, and checks the 22 displaced bytes in both executable images without executing them. `qa/CheckWaterRender.cpp` uses an offscreen D3D9 readback with an XRGB texture. Across all 56 adjusted bytes and 28 FIX values, the maximum measured RGB channel error was one code value against the integer GS equation. PCSX2 GS captures of low, middle and high views confirmed FIX values 100, 112 and 127 on the main grid (TEST 0x5C003). A separate distant batch (0x58003) used FIX 127. A second surface used 0x5C002. Anniversary Edition interpolates between two colours across tile batches and has a different surface layout. The plugin follows the main grid and preserves the host edge fades. The secondary layer, far-water split and third-party water plugins remain unverified.
