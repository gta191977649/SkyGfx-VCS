# Alpha tests and transparent geometry in Vice City Stories

The addresses below refer to the US PS2 executable `SLUS_215.90`, SHA-256
`3B43BE57D60A29DF35E41504D67BBF728D5CE2FC5AAB6BBF928CBBC5963FE547`.
They are EE virtual addresses. The evidence combines Ghidra disassembly,
an EE memory snapshot and a GS packet trace from the 08:23 palm scene.
The addresses and model IDs identify observations only. The plugin should
never use them to classify host meshes.

## GS state

`0023E3C0` builds TEST_1 and submits it through `00317C90`. The second
argument becomes `AREF = (reference & 0x1fe) >> 1`. The fourth argument
selects KEEP (zero) or FB_ONLY (nonzero). Bits 1–3 encode ATST. The
game's input codes 7 and 6 select GS codes 5 and 6 respectively.

| Site | TEST_1 | Alpha comparison | Failure |
| --- | --- | --- | --- |
| `0023E470` | `0x5178B` | GEQUAL 120 | FB_ONLY |
| `0023E498` | `0x5008B` | GEQUAL 8 | KEEP |
| `002406A8` | `0x5008D` | GREATER 8 | KEEP |

All three enable depth testing with GS GEQUAL. KEEP suppresses both
color and depth on failure. FB_ONLY permits framebuffer writes without
depth writes, subject to the remaining tests and masks. An alpha of 8
passes the second row and fails the third. Under the first row, 119
can contribute color and 120 can also write depth. These are GS alpha
units. Conversion into host shader units depends on texture decoding,
vertex modulation and quantization.

`0023E3A0(1)` calls `00175198(6,0)` to mask depth writes. State 4
controls depth testing and can rewrite TEST_1 with alpha testing disabled.
`00175088` maps source/destination factors 5/6 to GS ALPHA `0x44`
and 5/2 to `0x48`.

## Palm tree at the airport

The EE snapshot places the camera at (-1517.6515, -323.8435, 14.1507).
The entity at `01DF9200` has model 545 at +0x56 and position
(-1495.3246, -293.1691, 13.9602) at +0x30. This matches the
`veg_palm04` placement in the Anniversary airportN IPL. The second
palm, model 578 at `01DF8BA0`, matches `veg_palm01` at
(-1463.3065, -297.5972, 13.7833). Both have type bits
`(+0x48 & 0xe) == 8`. Their pointers occur at `00742B88` and
`00742B94` in the array used by `0035C748`. The snapshot was taken
outside that loop with the active count reset, so the array alone
cannot establish per-draw state.

`00109368` calls world pass 1, then `0035C618` and `0035C748`.
The ordinary object branch calls `0035D610` and dispatches via vtable
offset +0x44. The first palm resolves to `001320D8`, then `003C3E58`
and its atomic callback `0039EC18`. The GS trace for the visible palm
strips (`daily_palm.gs.csv`, rows around 626–635) records **GREATER 8,
KEEP**, depth writes enabled, blending enabled and ALPHA `0x44`.
This observation covers the sampled view. Other vegetation can belong
to different render lists.

The central tree's two recorded TEX0 values are `0x2006A20599407518`
and `0x2006A205DD40B518`. Both specify PSMT4, a 32-bit CLUT format,
TCC=RGBA and TFX=MODULATE. The corresponding vertex alpha range is
128–128. The GS comparison therefore acts on modulated texture alpha.
The second tree has the same TEST_1 but a vertex alpha of 117 in the
two preceding matching batches. Host code must include vertex alpha
when evaluating the test.

### Close view at 06:09

A second capture from below the airport palm (`crown_crown0-0.gs.csv`,
first field, Trails off) shows the same TEST_1 0x5008D, ZMSK 0, ABE 1,
PABE 0 and ALPHA 0x44. The two large strips use the same TEX0 values
and vertex alpha 128. The PCSX2 window shows sky-colored lines inside
the crown with both Trails settings. The airport palm is a controlled
comparison and does not identify the exact tree in Viceport.

The desktop viewer makes a different choice. In librwgta,
`tools/storiesview/main.cpp` enables GSALPHATEST with ALPHATESTREF 128
and GEQUAL. `src/leedspipe.cpp` keeps alpha scale at unity and calls
drawInst. In librw, `src/d3d/d3ddevice.cpp` separately initializes
GSALPHATESTREF to 128. `src/d3d/d3d9render.cpp` uses that separate state
for drawInst_GSemu. It splits blended meshes at 128 when depth writes
are enabled. This is a viewer alternative, not a conversion of GS AREF 8.
The plugin uses the host implementation of that split only for trees
when TreeDualPass is enabled. Draw-last and vehicle rules stay independent.

## Streamed world geometry

`0023E748` traverses lists 0–3, 4–5 and 6–7 on passes 0, 1 and 2.
Descriptions follow the list names in librwgta's
`tools/storiesconv/streamworld.h`. The executable determines the states.

`0023E548` appends 12-byte entries. For a sector instance, +0 is squared
distance between the bounding center and camera at `006F4500`, +4 is
the instance pointer, the upper nibble at +8 selects the list, +9 holds
opacity, +10 selects a transform and +11 selects the draw path.
`00478410`, `00477E60` and `004781D0` order entries by increasing list
and decreasing distance within a list. No stable ordering on ties was
established.

| Sorted batch | Test on entry | Additional state |
| --- | --- | --- |
| 4, normal | GEQUAL 8 KEEP | Default |
| 5, no depth write | GEQUAL 8 KEEP | Z writes masked |
| 6, lights | GEQUAL 8 KEEP | Z writes masked, SRCALPHA/ONE |
| 7, transparent | GEQUAL dynamic FB_ONLY | See below |

The batch starts with previous opacity 255 and reference 240. On opacity
change `001CEDF8` updates the alpha multiplier and the reference becomes
`clamp(opacity - 16, 0, 240)`. The call at `00240660` submits the
halved reference **on transition to list 7**. Subsequent opacity changes
within the same list bypass this call. The exit at `002406A8` restores
GREATER 8 KEEP and the following call enables depth writes.

## Other draws

* `0035D610` calls `0023E470` for vehicles before rendering and again
  before draining the atomic list at `0036EED0`, then calls `0023E498`.
  The frame path at `0021F174` through `0021F1A8` also brackets the
  `0036EF38` atomic list with GEQUAL 120 FB_ONLY and GEQUAL 8 KEEP.
* `001EAD88` disables depth writes for particles. Flags at +0x5c
  select SRCALPHA/INVSRCALPHA for mask 0x04, otherwise SRCALPHA/ONE for
  0x80, otherwise ONE/ONE. `0027C418` selects ONE/ONE for coronas and
  changes depth testing. Neither function directly requests the list 7
  alpha test.

The [Anniversary implementation](Transparency.md) describes how each
observed state maps to a draw. The GS sample for fence wire near the
hangar in `checks_mesh.gs` used 0x5178B. The windows in `daily_glass.gs`
used PRIM 0x6C with ABE enabled, alpha 38, TEST 0x5178B and ZMSK zero.
The foreground palms in `checks_foliage.gs` and `checks_foliageoff.gs`
both used 0x5008D. TEX0 can retain the last raster on untextured primitives,
so the texture-enable bit in PRIM must also be checked.
