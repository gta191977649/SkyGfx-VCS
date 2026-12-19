# SKYGFX-PS2 display and radar

## Output selection

The visual style owns the fourth menu option. The host sees renderer 1 for both PS2 options. The plugin reads SkyGfxPS2 at startup and then follows the menu selection. The output stage is independent of Enabled, Trails and WorldPipeline.

`YCbCrCorrectio=1` is the default. It runs the full-range display transform after the HUD, including on menus and loading screens, with Trails on or off. Set it to 0 to bypass that pass. If the key is missing the plugin checks `YCbCrCorrection` and then the legacy `StudioRange` boolean. An enabled setting now uses the PCSX2 range.

## Signal path

The [sector and timecycle stages](BuildingLighting.md) process the world. The anniversary brightness resolve uses neutral RGB coefficients when the replacement world pipeline is active. History precedes the HUD. The final pass reads the composed back buffer at Present (original RVA 0x9656A1, fast_fix2 RVA 0x965701). The standard WindowTools capture point precedes it.

CColourCorrection resolves the back buffer outside BeginScene, issues one point-sampled draw with sRGB conversion disabled, writes RGB only and restores device state. On resource failure the frame passes through. A style switch or device reset releases the scratch surface. Display output never enters history.

## Why full range

The earlier preview put digital video levels onto a full-range display without expanding them. It lifted black to 16 and reduced white to 235. Both PCSX2 configurations rendered values outside that interval. At 21:00, a dark sky sample measured RGB (2,2,9) in the daily PCSX2 window and the internal capture. The previous anniversary pass produced (17,16,25). The revised build produced (1,0,10).

GradeDisplay uses the RGB to YCbCr and inverse matrices from SkyGfx's CPostEffects::DrawFinalEffects. Neutral gain and zero offset preserve full-range RGB to within rounding. An identity round trip does not add grey or change saturation. The optional 1.23 chroma boost in the reference mod is disabled by default there. Applying it to the PCSX2 target has no measured basis. The old limited-range calculation remains available to the regression harness.

## Radar and other UI

SLUS_215.90 initializes steady HUD alpha to 0xD1 at 0x31BD58, transfers it to radar offset 0x1AD0 at 0x110EEC and submits the tiles at 0x1171A8. CRadar applies the steady alpha to the map tile fan, preserves already translucent vertices and restores the caller's disabled vertex-alpha state. The map colour depends on the scene below it. A map crop with different camera rotation or terrain cannot calibrate a global matrix. The temporary HUD fade, health bar artwork and emulator presentation filtering remain separate.

## Verification

Run build.ps1 with -TestRender, the supported executables and the game text directory. CheckRender tests RGB primaries, greys, map colours, style selection, state restoration, multisampling and resets. See [the comparison report](Parity.md) for the window captures and scope.
