# Character lighting audit

PS2 VCS transforms each skinned normal with the **first indexed bone**. Positions use four weighted bones. The anniversary directional and mixed-light shaders blend both attributes. This difference can affect shading around a posed shoulder, elbow or knee. It cannot account for a uniform colour change on the radar or sky.

This is a static comparison of SLUS_215.90 and the original x64 anniversary executable with SHA-256 `e57637d0914479b396b4b8f1f67ed905da516c89a8fbc63409709556f95b8318`. All x64 addresses below are RVAs for that image. Verify each build separately. The shader substitution was checked by disassembling two copies in memory. This audit alone does not establish a visual match in PCSX2.

## PS2 evidence

Ghidra shows `0x2654A0` registering the skinned stages in order at `0x3ABC78`, `0x2AC800`, `0x2F19B8` and `0x2AD6E0`. The calls to `0x40F5E0` with the last argument set to 1 and to `0x2A91A8` select the following VU1 uploads. The rigid variant uses a different image at `0x2F13D0`.

| SLUS_215.90 range, end excluded | VU1 byte address | SHA-256 of Ghidra bytes |
| --- | --- | --- |
| 0x3ABAA0–0x3AC670 | 0x2B50 | `8e4e6dab3166cd5074c3a43b2e03041f3251434842102f016e207026c5e8a03d` |
| 0x2F18C0–0x2F1D10 | 0x2700 | `3b0069aa58fd04a94fa7c0af78a0a69859e6c0fd7ad17535c36b6c1cbbfd52cc` |

The VU1 byte addresses come from `gta-vcs-recomp/game/vcs/vu1_uploads.txt`. Decode the two ranges with that project's `tools/vudis.py` at the listed addresses. The scalar references are `skinScalar`, `litLights` and `litColour` in `src/game/vcs_hle_world.cpp`. The following operations were checked against the decoded instructions.

1. VU1 `0x2D28` selects the skinning loop. At `0x2DC0`, `0x2E08` and `0x2E50`, the packed normal becomes a float vector scaled by 1/128. The low bits of the first weight select the first matrix. At `0x2F40–0x2F58`, only that matrix's rotation rows contribute to the normal. The position accumulation at `0x2F58–0x2F80` uses all four weights. The larger loop repeats the normal operation at `0x3158–0x3168` and `0x3258–0x3268`. No extra normal normalization follows. A port using floating-point normals must avoid decoding those values a second time.
2. The EE setup at `0x1A73E0` dispatches according to geometry and lighting flags. For ordinary nonnegative light values, `0x1A70B0` writes ambient bytes as `min(255, trunc(1.6 * trunc(255 * ambient)))`. It sets each output limit to 255. `0x1A7260` writes `min(255, trunc(255 * directional))`. The conversion at `0x30C984` truncates. `0x40F428` normalizes and negates the light direction. `0x40F4B8`, `0x40F530` and `0x40F5A0` write the directional, ambient and limit vectors. `0x40F6C8` uploads nine quadwords.
3. VU1 `0x2700–0x27F0` normalizes the three object axes and converts the light directions to object space. At `0x27F8–0x2878`, material colour from quadword 51 is multiplied by `0x3B008081` (1/510) and folded into each light colour and the ambient. For four lanes, compute `d[i] = max(0, dot(normal, direction[i]))`. Accumulate the four scaled light colours times their respective factors, then add scaled ambient. Apply the upper limit, convert with `FTOI0` and write only RGB (`0x28D8–0x2B40`). These are GS vertex values before texture modulation.

## Anniversary path before correction

The existing building and vehicle draw sites in `src/SkyGfx.cpp` cover neither skinned character draw. Characters still receive the scene and final display effects. The separate SkyGfx reference's `src/main.cpp` controls alpha passes through `dualPassPed`. Its mobile light multiplier is below an early return and supplies no VCS calibration.

* The `CPedModelInfo` vtable at `0xB77C48`, slot `+0x48`, leads to `0x6DE330`, then `0x6B7D50` and `0x6B7CD0`. The last routine assigns the skinned pipeline pointer from `0x1B5F828` to the atomic at `+0x68` when the geometry has skin data. Initialization at `0x6BBA20` registers the callback `0x6BF760`.
* `CVisualStyle::Change` maps SKYGFX-PS2 to the host's console value 1. At `0x6BF7AF` a nonzero renderer selects the default skin callback at `0x974540`. Only renderer 0 reaches the custom rim shader and 1.15 material scaling at `0x6BF951` and `0x6BF969`. Removing those operations would have no effect on this path.
* `0x974600–0x974638` selects ambient, directional or mixed lighting. The directional vertex shader uses `v3.rgb + c15.rgb * c13.x` plus diffuse with `c13.z`, saturates the result, then multiplies by material `c12`. The mixed shader also handles point and spot lights. The textured pixel shader at `0xBC1C90` modulates the texture and applies fog. These units and the order of material multiplication differ from the PS2 stage. Applying the PS2 1/510 or 1.6 directly to the whole D3D draw would skip the material, prelight and texture conventions.

## Isolated normal correction

Use a private copy of the user's own active shader in memory. Ship only identification data and the operation to change the four normal weight operands. Keep all source shader bytes, models, timecycle data and saved games untouched.

1. Resolve the skin callback through the verified thunk at `0x3AF116`. For this image the mesh call sequence at `0x974721` begins `48 8B 55 48 48 8B 8D 88 01 00 00 E8` and the relative call resolves to `0x3AAA7B`. Verify the entire instruction sequence and frame layout per build. At the call, the atomic, mesh header and mesh are pointers at `RBP+0x180`, `RBP+0x188` and `RBP+0x48`.
2. Require SKYGFX-PS2, native renderer 1 and a non-null atomic pipeline matching the skinned ped pipeline. Check the bound vertex shader against the host slot and the original bytecode signature. Leave the ambient-only path at `0xBC3AC0`, non-ped draws, other styles and unknown shaders alone.
3. In each row below the four zero-based DWORD indices identify source operands `v4.y, v4.x, v4.z, v4.w`. Verify `90550004, 90000004, 90AA0004, 90FF0004` in that order. The shader's existing `DEF` vector holds `(3, 0, 1, 0)`. Select its `y,z,y,y` components for normal weights. This retains the first indexed transform and preserves all position weights, including the interleaved position instructions of the mixed shader.
4. Create the replacement once per device and shader. Bind it only for the matching draw, call the original mesh function once and restore the prior shader. The native cache at `0x255F330` must still agree with the device afterwards. Release references on reset or shutdown. On any mismatch or failure, retain native rendering.

| Lighting | Host slot / shader RVA | Size | Normal operand indices | Constant | Original FNV-1a 64 | Modified FNV-1a 64 |
| --- | --- | --- | --- | --- | --- | --- |
| Directional | 0x2561408 / 0xBC3EE0 | 0x84C | 228, 232, 261, 290 | c4 | 004669B547721C5D | C3656FC6425C5CB6 |
| Mixed | 0x2561410 / 0xBC4730 | 0xB14 | 279, 283, 326, 369 | c11 | DC627FB830FEE722 | 31F375379C5D73C9 |

The hashes cover the entire little-endian shader from its version through END, including CTAB. D3DDisassemble on the original and modified copies showed four changed source operands per shader. All four position-weight operations remained identical in each.

## Character and interior lighting

The [brightness update](Brightness.md) applies user brightness in the shared light setup. The skin shader now consumes that adjusted value once. The local light tests below describe the earlier build.

The local follow-up build uses paired skin shaders only for verified lit, textured, non-prelit meshes under SKYGFX-PS2. The host supplies the current object light, skin matrices, material and fog. Both shaders are restored immediately after the draw. Unsupported materials keep the previous normal-only fallback when its signature matches. The additional source signatures are the ambient vertex program at 0xBC3AC0 and the texture pixel program at 0xBC1C90. The tests check these in both supported x64 binaries.

SLUS_215.90 initializes brightness to 0x120 at 0x2AE8C8 and reads it at 0x2AF108. With no memory cards, the emulated game also reported 288. The object component at 0x1A6310 uses the active object ambient and applies the brightness factor above 256. At default brightness this gives `1 + (288 / 256 - 1) * 2 * 0.6`. The active object light is installed at 0x1A7000. At 0x1A70B0 with return address 0x1A7430 the live room 0 sample was (79.35, 74.75, 70.15) before quantization, from input (69, 65, 61). The corresponding directional sample was (81, 78, 83). The D3D9 test uses a 128-grey texture and a second bone with the opposite normal. It requires (63, 59, 56) for ambient alone and (103, 98, 97) with the directional light on both lit paths.

In 0x1CCF20 the extra-colour blend includes lighting, radiosity and tint. The blur strength and offset at +0x3360 and +0x3364 retain the four-term weather interpolation from 0x1CCE48. The anniversary code additionally blends the two values at original RVAs 0x85831B–0x8583BF. While the extra-colour weight is positive, the plugin reconstructs the two inputs from the host tables and current weights without modifying the game state. The generic room at 10:00 in sunny weather used approximately 39.67 on PS2 and 43 on the uncorrected host. Neither value is used as a constant in the plugin.

## Live acceptance

The isolated original x64 run exercised the directional skin shader, both Trails settings, the three stock styles, and a return to the custom style. In the three stock controls, torso RGB medians matched the baseline. The mixed and ambient-only shaders were exercised on D3D9 with synthetic vertices. The mixed test supplied one directional and no local lights. Point and spot attenuation still follow the host.

At Fort Baxter, the test applied each of the 24 extra-colour slots to a single outdoor view to keep the subject and lighting comparison consistent. All 15 light components and both radiosity fields matched the PCSX2 inputs at full blend. The following are median display RGB values from central shirt areas. The comparison allows for different vertical projections. It does not measure every physical room, pose, outfit or emitter.

| Preset at 10:00 | Previous | Updated | PCSX2 |
| --- | --- | --- | --- |
| Outdoors | 43,32,15 | 77,56,28 | 71,52,27 |
| Generic interior | 31,22,10 | 56,40,20 | 55,40,21 |
| Barracks | 34,26,11 | 60,46,21 | 58,44,21 |
| Vice Point Mall | 66,43,16 | 122,76,29 | 117,74,27 |
| Stonewall J's | 52,35,18 | 93,63,32 | 87,59,29 |

The Fort Baxter lamp at 02:45 illuminates the back of the shirt more strongly and with a warmer colour on the anniversary build. This difference was also visible before the correction. The 22:15 captures use different idle poses. Neither night view establishes an exact colour match. No per-room or time-specific RGB offsets were applied.
