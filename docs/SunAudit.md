# Sun and corona audit

Two differences affect the sun even with the same weather and clock. The anniversary executable moves the sun along a different path. It also omits the timecycle sprite-size factor when registering the two solar coronas. The original SkyGfx-VCS size override restored the base radius only. The input tables agree.

## Evidence and scope

This is a static comparison. Addresses in the PS2 column are EE virtual addresses in SLUS_215.90. Anniversary addresses are RVAs in the original x64 executable. The findings do not establish offsets for fast_fix2. The baseline plugin is the local source before the solar corrections, identified by the two GetSunSize sites below.

| Input | SHA-256 |
| --- | --- |
| SLUS_215.90, read in Ghidra as SLUS_215.90 (VCS) | `3b43be57d60a29df35e41504d67bbf728d5ce2fc5aab6bbf928cbbc5963fe547` |
| PS2/GAME.DTZ | `570a7504048e8a0187b04b20fec63fc57c404c74b84e7d3ee19df8daab1a365b` |
| Anniversary gta_vcs.exe, original x64 | `e57637d0914479b396b4b8f1f67ed905da516c89a8fbc63409709556f95b8318` |
| Anniversary Data/TIMECYC.DAT | `6862db3e110d64b216999e0fd2026104b7d8423af2d69e1e2176f44ddffd115e` |

## Weather and timecycle

The PS2 resource loader at `0x332484–0x3324D8` reads the weather sequence and copies a 0x3380-byte timecycle object. In the inflated GAME.DTZ the resource image begins at 0x20. Its fields at +0x8C and +0x94 point to file offsets 0x185690 and 0x5931E0 respectively. The sequence contains 256 little-endian 16-bit IDs. The weather update at `0x3E3720` advances that sequence or uses a forced weather ID. It can also substitute rain for hurricane.

| ID | Anniversary table label | Entries in the PS2 sequence |
| --- | --- | ---: |
| 0 | SUNNY | 21 |
| 1 | CLOUDY | 23 |
| 2 | RAINY | 13 |
| 3 | FOGGY | 25 |
| 4 | EXTRASUNNY | 48 |
| 5 | HURRICANE | 1 |
| 6 | EXTRACOLOURS | 0 |
| 7 | ULTRASUNNY | 125 |

Test seven outdoor weather IDs. Slot 6 supplies extra-colour presets. The PS2 update at `0x1CCF20` blends these separately using the factor at timecycle +0x3378. The anniversary loader at `0x852962/0x852989` also iterates eight columns and 24 hours. Its scheduler at `0x872738–0x872799` uses one of two 64-entry sequences. Neither static sequence at `0xCBBD80` or `0xCBBE00` contains 3 or 7. Explicitly select those states for a controlled comparison. The weather logic at `0x872B52–0x872D68` recognizes ID 7.

For a reproducible input comparison, remove comments and blank lines from each anniversary weather group. Number the columns from zero. For hour h, weather w and column c from 21 through 29, the corresponding byte in inflated GAME.DTZ is at

```text
0x594420 + (c - 21) * 192 + 8 * h + w
```

Columns 21–26 hold core and halo RGB. Columns 27–29 hold sun size, sprite size and sprite brightness in tenths. The x64 reader multiplies those floats by 10 and truncates at `0x8531C7–0x85324C`. All 1,728 byte comparisons matched across the eight slots and 24 hours. This validates the source data. Time interpolation, overlays, fog and sampling still affect the rendered pixels.

## Direction

PS2 call sites `0x2AF6A4` and `0x376E3C` pass the timecycle pointer stored at `0x486838` (initial value `0x4E7200`). The timecycle update advances a 16-entry ring. Read the index at +0x3368 and the three floats at +16 times the index. In the anniversary build the index is at `0x252E57C` and each entry at `0x252E700` occupies 12 bytes.

The PS2 code at `0x1CD74C–0x1CD95C` reads hours and minutes as bytes at `0x4CD148/9` and seconds as an unsigned halfword at `0x4CD2C4`. Its cosine and sine routines are `0x44A0E0` and `0x44A2D0`. The small-argument kernels at `0x44CCB8` and `0x44D760` return one and the argument respectively near zero.

```text
t = 60 * hour + minute + second * 0.016666668
u = t
if 360 <= t < 720
    u = 360 + 360 * (1 - cos((t - 360) * 0.25 * 0.017453294))
if 720 <= t < 1080
    u = 720 + 360 * sin((t - 720) * 0.25 * 0.017453294)
angle = u * 0.0043633236
direction = normalize(sin(angle), 1, 0.4 - cos(angle))
```

The two angle constants have float bit patterns `0x3C8EFA36` and `0x3B8EFA36`. The PS2 normalizes with reciprocal square root. Small floating-point differences are possible across platforms.

Anniversary `0x856DC1–0x856EB3` uses linear time over 1,440 minutes and a vertical offset of 0.2. At `0x856EB3` it calls the normalizer through `0x3A6813`. Correcting the shared direction here allows the renderer and its consumers to use the same vector. Moving a sprite alone would leave the original lighting direction in place.

| Clock | Expected PS2 direction, rounded | Original x64 Z |
| --- | --- | ---: |
| 05:00 | (0.6912, 0.7156, 0.1010) | -0.0423 |
| 06:00 | (0.6804, 0.6804, 0.2722) | 0.1400 |
| 09:00 | (0.5650, 0.6305, 0.5322) | 0.5952 |
| 12:00 | (0, 0.5812, 0.8137) | 0.7682 |
| 19:00 | (-0.6912, 0.7156, 0.1010) | -0.0423 |

The table gives calculated checks. At 05:00 and 19:00 the sign of Z changes which sun sprites can appear.

## Size, colour and visibility

| Stage | PS2 | Anniversary original x64 |
| --- | --- | --- |
| Clock and weather interpolation | `0x1CCD00` and `0x1CCF20` use the old/new IDs at `0x4CD29E/A0` and blend at `0x4CD2F0` | IDs at `0x2546E64/68`, blend at `0x2546E98` |
| Core and halo | RGB integers at timecycle +0x32E0 through +0x32F4 | RGB accessors at `0x7C1A60–0x7C1BDB` read `0x252E4D4–0x252E4E8` |
| Decoded sun and sprite size | Floats at +0x32F8 and +0x32FC | `0x8567D0–0x856813` writes `0x252E4EC` and `0x252E4F0` after dividing by ten |
| Centre and gates | `0x27E1C8–0x27E3B4` | `0x7C1674–0x7C18E9` |

Both place the centre 150 units along the sun direction from the camera. The core (ID 1) requires Z greater than -0.2 and zero extra-colour blend. The halo (ID 2) additionally requires positive Z and a clear script gate. The PS2 reads `0x489F7C`. The x64 call at `0x7C17EA` checks the stage at `0x19B84D4` through `0x4AA070`. The PS2 also checks a field at +0x20 of the object referenced by `0x48F820` before entering the routine. Its exact x64 equivalent remains unverified.

PS2 registration uses 10.64 for ID 1 and 20.0 for ID 2 (float at `0x487A24`). Both start with target alpha 255. The positive-size branch in `0x27E040–0x27E050` multiplies the incoming radius by the current sprite size. The stored radius before projection is therefore sun size times the ID factor times sprite size.

The x64 build divides the decoded sun size by ten again and caps it at seven at `0x7C16EA` and `0x7C17FF`. The existing SkyGfx-VCS GetSunSize override bypasses this second division when enabled. The x64 constants at `0x7C1726` and `0x7C183B` already match the PS2 ID factors. The wrapper at `0x7C4947–0x7C4989` forwards the radius, `0x7C4E0E–0x7C4E16` stores it unchanged, and the ordinary sprite draws at `0x7C5D54–0x7C5D81` apply projection and fog. This path lacks the PS2 sprite-size multiplication. Apply the decoded factor once to the two solar radii only. Leave other coronas and the weather data unchanged.

At 06:00 in EXTRASUNNY the table gives core RGB (255, 255, 0), halo RGB (219, 109, 0), sun size 10.2 and sprite size 1.7. With no extra-colour blend the expected stored radii are about 184.50 and 346.80 at 100% scale. At noon the sprite factor is 1.0. Neither radius is a screen-space pixel count.

## Occlusion and transitions

The PS2 pool at `0x512560` has 56 entries of 0x90 bytes. Inspect ID +0x20, size +0x2C, RGB +0x40, target +0x43 and fade +0x44. The x64 pool at `0x1DA6B70` has 96 entries of 0x70 bytes, with corresponding offsets +0x0C, +0x20, +0x34, +0x37 and +0x38.

The PS2 update at `0x27BFF8` and x64 update at `0x7C8850` both approach the target by 15 times the game time step per update, reducing the visible alpha toward zero under occlusion. Camera changes start a three-update counter that allows immediate fade-in (`0x27C308` and `0x7C8600`). The shared brightness term recovers by 0.03 times the step up to 1 and loses 0.06 times the step down to 0.6 on the visible ID 2 path. Preserve this mechanism. A second fade would change its timing. The PS2 line-of-sight path also checks map bounds before the query.

One open difference concerns clouds. The PS2 resets `0x4878AC` at `0x18CEF4` and can set it at `0x18DA34` when a projected cloud centre falls within 64 projection units of the sun. The x64 code clears `0x1DA6B64` at `0x7BF2BF` and tests it at `0x7C88A1`. A direct RIP-relative reference search found no matching set operation or reader of the projected sun coordinates written at `0x7C1923–0x7C1952`. Indirect writes remain possible. Verify actual cloud coverage before changing this path.

## Runtime checks still needed

Use gameplay outside scripted cameras and compare both corona records across clear sky, an intervening building, a cloud and a camera cut. Log the clock including seconds, both weather IDs, blend, active style, projection and time step alongside each frame. Include a case where Z crosses zero. Check the intermediate vectors and radii independently of the final window image. Post effects, display conversion, fog and differences in cloud placement can all change the visible halo. This audit does not establish pixel parity or runtime support for a second executable.
