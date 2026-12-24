# Particle systems

The optional local profile is loaded from `plugins/SkyGfx.particles`. Select **SKYGFX-PS2**. Both Trails settings use the profile. The host continues to parse its own `Data/particle.cfg`. Other styles use the host values. A dictionary installed at `Models/particle.txd` is shared by the game, independently of the style.

## Source and layout

The US game (SLUS_215.90) loads the particle dictionary and particle definitions from the compressed PS2/GAME.DTZ file. Cross-check the definition pointer at EE 0x70F318 and the cloud1 texture pointer at 0x4E4838 after starting a new game. The captured dictionary in this build has 131 records, including two identical footprint rasters. Only replace textures with a matching name. Keep the host order, chunk extensions, filter and addressing mode. Convert 4-bit low-nibble-first or 8-bit CLUT indices and map GS alpha to D3D alpha once. For 8-bit indices exchange bits 3 and 4. Use an alpha-capable raster for textures such as boatwake when the reference has varying alpha.

The local profile holds 90 consecutive little-endian records of 124 bytes. Each comes from the first 124 bytes of its 132-byte definition with zero-filled name padding. Do not import either pointer. The first 24 bytes identify the record. The loader accepts the known profile length and checksum and verifies the names, indices and native raster slots before applying it.

| Meaning | EE byte range | Host byte range |
| --- | --- | --- |
| Type and name | 0–23 | 0–23 |
| Squared creation range, radius and expansion | 24–35 | 24–35 |
| Additional host rotation data | — | 36–51 |
| Fade, animation, motion, flags, color and wind | 36–123 | 52–139 |
| Texture array and active particles | 124–131 | 144–159 |

CParticle::Initialise (0x1E81C8) binds helicopter droplets to smoke5, balloon bursts to the car splash sequence and audience flashes to spark, corona, coronacircle and an untextured frame. The host has a single spark slot. Provide separate storage for the four flash frames. Restore original raster bindings on style exit. The two extra host heat haze systems are outside the reference range.

CParticle::Render (0x1EAD88) raises FLOOR_HIT by the current radius before projection. The world sprite hook uses the [same projected extent](Clouds.md) as the other CSprite draws. The native renderer retains blend selection, vertex alpha, animation and the particle list. The comparison checks the common configuration fields. Spawn conditions, randomness, time integration and post-processing can still change the appearance and timing of a particular effect.

## Molotov impact

The two FLAME calls in CExplosion::Update (EE 0x2E23A0) pass RGBA (255, 255, 0, 30). The Anniversary Edition passes a zero alpha colour and CParticle::AddParticle falls back to the definition colour. The correction supplies the original colour for these two calls only. It works without an external particle profile.

The ring radius is step × 0.55 for steps 1 through 9. The count is 30 times the integer part of the radius. The angle uses the low byte of the random value times 0.02453125. The host already emits ten rising flames at step seven. The fast_fix2 test recorded 744 active FLAME particles in v0.10.0 and 610 in v0.11.0 immediately after the ninth ring update. The original x64 test also recorded 610 in v0.11.0.

## Regression checks

1. Check native instruction signatures and rejection on both supported executables. Verify an absent or malformed profile leaves the configuration untouched.
2. Record the host table in the reference style with Trails on and off, switch to the native style, then return. Compare both mapped ranges of all 90 rows and the three alternate raster bindings at each step.
3. Exercise all 90 IDs and log whether the game accepted each spawn. Use separate single-burst captures to inspect flicker, animation frames and exposure. Do not judge intensity from rapid sequential spawns because longer-lived effects overlap.
4. Verify installed model dictionary entries individually and preserve the previous dictionary, plugin and user settings.
