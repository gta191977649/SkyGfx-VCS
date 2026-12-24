# Transparency in SKYGFX-PS2

Select **Options → Graphics Setup → Visual Style → SKYGFX-PS2**. The coverage rules work with **Trails** on and off. Keep the existing world and vehicle pipelines enabled for their respective material hooks. There are no additional data files, per-model overrides or save dependencies.

See [the PS2 disassembly and GS traces](AlphaEvidence.md) and [the water pass](Water.md). Render states here refer to Anniversary Edition x64 unless a GS state is named explicitly.

## Coverage and depth

| Draw | PS2 rule | D3D9 implementation |
| --- | --- | --- |
| Sampled palm and tree atomics (TreeDualPass=0) | GREATER 8, KEEP | One GEQUAL 18 draw |
| Tree dual pass (default) | storiesview approximation | Host GEQUAL 128 followed by LESS 128 without depth writes |
| Ordinary simple world geometry | GEQUAL 8, KEEP | One GEQUAL 16 draw |
| Draw-last transparent meshes, textured vehicle and skin passes | GEQUAL 120, FB_ONLY at full batch opacity | Host GEQUAL 240 followed by LESS 240 without depth writes |
| Vehicle material without a texture or vertex alpha | Same GS comparison, A packed by 0x39E7F0 | Host split at 239 |
| Water | ALPHA_1 selector 0x64 with FIX | Encode the base blend weight in the host vertex alpha |

For normalized coverage the first passing code is `ceil(firstGS * 255 / 128)`. The tree comparison starts at 9 GS units. With a pure material byte the game packs `(A+1)>>1`, so A=239 passes and A=238 fails. The captured untextured side glass used 76 in the PC material and 38 in the GS vertex. The D3D9 formula approximates a GS comparison on interpolated coverage. Texture decoding and filtering can still differ from the console.

At the airport, a prelit leaf batch had all 279 geometry vertices at alpha 255, material alpha 255 and all 16 possible DXT3 alpha codes in the raster. The sampled leaf had 38,547 zero and 11,152 opaque texels out of 65,536. The old shader multiplied coverage by 255/128 a second time. The calibrated shader multiplies texture, vertex and material coverage once. RGB keeps the existing sector lighting and modulation. Other visual styles retain the old alpha scale.

## Fading materials and arrows

When a fading mesh inherits ONE and INVSRCALPHA, straight RGB still contributes at zero opacity. The plugin selects SRCALPHA for straight material draws and restores ONE after both depth passes. Already premultiplied glass and additive blending keep their original factors. The vehicle environment pass scales its weight by material opacity. The D3D9 test draws blue over green at seven opacity values and checks that the source factor is restored.

Type-one arrows use the corona values from C3dMarkers::Render (EE 0x16C020). The radius follows 2.2 times the animated size and the alpha is 132. The host still controls colour, pulse, visibility, range and placement.

## Overlapping leaves

The original test allows partly transparent texels to write depth. When a
front leaf draws against the sky before a rear leaf, its edge can retain
sky color and block the rear leaf. This also occurs in PCSX2.

The plugin defaults to the librwgta viewer's dual pass (TreeDualPass=1),
including when an existing configuration omits the key. To use the observed
GS behavior, set TreeDualPass=0 under [SkyGfx] in plugins/SkyGfx.cfg and
restart the game.
With SKYGFX-PS2, WorldPipeline and TreeDualPass enabled, the host first draws coverage
at or above 128 with depth writes, then blends lower coverage without
writing depth. An existing depth-write mask stays in effect. This reduces
outlines between overlapping fronds, but can change the appearance of
fading trees. It applies only to classified, blended tree meshes. Neither
mode changes the textures or depends on Trails.

## Host integration

* The regular atomic call in CEntity::Render is at 0x6A4A6C in the original executable and 0x6A4ABC in fast_fix2. The fading call is at 0x87DC67 and 0x87DCC7 respectively. The hooks preserve the original atomic and the fading call's float argument. The current submission is scoped to that atomic and restored after nested draws.
* The game supplies the model index through 0x3A9CDE. Its IsTreeModel thunk 0x3AE04F includes the palm predicate 0x3A7EED. No texture strings or hardcoded model indices enter the dispatch. For other simple models the loader sets draw-last and additive bits 6 and 7 of the word at +0x56 (fast_fix2 0x5EA09D and 0x5EA0F7). The render queue checks bit 6 at 0x82256E. The airport fence and barbed wire in the capture use the draw-last path. The no-shadow flag is unrelated to tree classification.
* The plugin queries the cached blend enable through 0x3AA4B3. For KEEP it temporarily disables state 23 and sets 21/22. For FB_ONLY it uses the existing state 23/24 split at 0x3AAA7B. This host routine draws once for opaque surfaces and respects an existing depth-write mask. Every override is restored through 0x3AAB43, including the previous dual-pass setting. Scene depth comparison, culling, color masks and blend factors stay with the host.
* The vehicle reflection call remains outside the base submission. Closing Trails keeps the original vehicle shader and does not enable the reflection pipeline. The existing fog and untextured premultiplication code stays intact.
* No particle or corona draw is routed through the mesh split. The particle renderer disables Z writes at fast_fix2 0x8130E7. The checks at 0x81325C–0x8132C4 (original 0x8131FC–0x813264) select SRCALPHA/INVSRCALPHA, SRCALPHA/ONE and ONE/ONE from bits 0x04 and 0x80 in that order. The corona path selects ONE/ONE at 0x7C8182. These blend choices agree with the [PS2 evidence](AlphaEvidence.md).
* The x64 visibility queue inserts by the float key at +8 (0x87D340) and traverses in reverse at 0x87DBDF. Reordering it would also change unrelated entities. The PS2 sector batch key and first opacity of list 7 are not available on every converted atomic. The plugin leaves queue ordering intact and uses the full-opacity split on identified transparent batches. It does not recompute a moving threshold per mesh.

## Tests and limitations

Run `build.ps1 -TestRender` with both executables in `-Executables` and the game's TEXT folder in `-TextDirectory`. The regression suite tests the first passing code, its two neighbours, zero, full coverage, a rear depth probe, mixed alpha inputs, stacked vehicle panes, state restoration, water and both executable layouts.

The PC assets are converted. Texture filtering, entity grouping, timed materials, tied distances and changes of opacity at the start of a streamed sector batch can differ. Unclassified submissions retain the engine's own test. The night GS trace also contains 0x5177B (reference 119). The plugin does not assume that any particular PC mesh starts that PS2 batch. Exact particle lifetimes, cutscene glass, water overlays and every third-party material have not been matched.

## Tree comparison at 06:09

Before the default changed, the same fast_fix2 DLL ran two 32-view queues,
first with TreeDualPass omitted (then 0) and then with it set to 1. Traces for the 182-vertex, 168-primitive palm mesh showed
145 GEQUAL 18 draws with depth writes in the first run. In the second
run, each of the 145 submissions produced a GEQUAL 128 draw with depth
writes and a LESS 128 draw without them. Both used SRCALPHA and
INVSRCALPHA. The draw counts include other instances of the same mesh.

The reference used PCSX2 at 3x with FXAA and 1x without FXAA. The test
copied the observed camera origin and forward vector into Anniversary.
The projections, player position and texture detail still differ. The
dual pass reduced the cyan fringe with Trails both on and off. It did
not reproduce the brighter green of the reference with Trails off.

## Local verification

Both game builds ran a new game with redirected settings on a private desktop. Each run recorded 269 backbuffer frames before and at Present. 34 camera poses came from PCSX2 window captures at 3× widescreen with FXAA and 1× 4:3 without FXAA. Both emulator launches had memory cards disabled. Maximum logged eye error was 0.00079 world units and maximum forward error was 0.0039 degrees. The free camera does not move the player. Aspect ratio, projection, actors and wind still differ.

On fast_fix2 the first six instrumented views showed 34 single GEQUAL 18 draws and 20 paired GEQUAL/LESS 240 draws. The eight Trails-off views showed 82 single tree draws and 46 paired splits. The two original-style groups showed no 16, 18, 239 or 240 overrides. Returning to SKYGFX-PS2 restored the tree and fence paths. The original x64 build also passed the switching checks. These are draw counts across test views, not counts of individual objects.

The camera sweep records 61 successive frames. In the 90-frame retreat the perimeter wall obscures the tree after the first 62 frames. The review clip stops before the wall. PCSX2 adds 16 separately settled angles. The Trails-off night view is substantially brighter in PCSX2. No exposure changes were made to compensate. The PCSX2 water camera was held above ground in higher views, which leaves the character suspended in the reference.

The car generator did not populate the test bay during the full final runs. Vehicle staging uses a separate fast_fix2 test copy with the previous QA vehicle definitions for the Fort Baxter parking slots. All model and texture files remain unchanged.

In the 24-frame follow-up, moving the QA player within range before positioning the camera allowed the normal generator to populate the space. Both the 14:13 sedan and the 21:00 side view showed six GEQUAL 239 draws with depth writes and six LESS 239 draws without them, with Trails on and off. The original-style frames had no 239 overrides. Intro samples also showed paired 239 draws through an on / off / on switch. The camera and vehicle controls are confined to the external test harness.
