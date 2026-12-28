# PS2 Color Correction and radar

## Output selection

**Options → Graphics Setup → PS2 Color Correction** is directly below Trails. It defaults to **OFF**. It works with every visual style, with Trails on or off, and with either world pipeline. Switching styles keeps the chosen setting. The menu saves `YCbCrCorrection=0` or `1` under `[SkyGfx]` in `plugins/SkyGfx.cfg`. The old `YCbCrCorrectio` and `StudioRange` flags described different transforms and do not opt users into this effect.

## Signal path

The [sector and timecycle stages](BuildingLighting.md) process the world. Brightness and radiosity operate before the display pass. The final pass reads the composed back buffer at Present (original RVA 0x9656A1, fast_fix2 RVA 0x965701), including gameplay and HUD. While the frontend is active, Present skips correction on all menu pages without changing the saved option. The standard WindowTools capture point precedes it.

With correction off, Present skips the display draw. When enabled, CColourCorrection resolves the back buffer outside BeginScene, issues one point-sampled draw with sRGB conversion disabled, writes RGB only and restores device state. On resource failure the frame passes through. Disabling correction or resetting the device releases the scratch surface. Display output never enters Trails history.

## SkyGfx transform

GradeDisplay follows aap’s ScreenFX::AVColourCorrection in screenfx.cpp. It converts normalized RGB to luma and signed chroma, applies the reference gains, converts back and clamps RGB only at the end.

```text
Y  = (0.299 R + 0.587 G + 0.114 B) * 219/255 + 16/255
Cb = (-0.168736 R - 0.331264 G + 0.5 B) * 1.23
Cr = (0.5 R - 0.418688 G - 0.081312 B) * 1.23
RGB = clamp((Y + 1.402 Cr, Y - 0.344136 Cb - 0.714136 Cr, Y + 1.772 Cb), 0, 1)
```

Neutral black and white map to 16 and 235. Saturated RGB channels can still reach 0 or 255. Chroma gets no additional video-range scaling. This optional look can soften white highlights and intensify sunset colours without changing the bloom kernel. PCSX2 can display full-range values, so leave correction off for a direct comparison.

## Radar and other UI

SLUS_215.90 initializes steady HUD alpha to 0xD1 at 0x31BD58, transfers it to radar offset 0x1AD0 at 0x110EEC and submits the tiles at 0x1171A8. CRadar applies the steady alpha to the map tile fan, preserves already translucent vertices and restores the caller's disabled vertex-alpha state. The map colour depends on the scene below it. A map crop with different camera rotation or terrain cannot calibrate a global matrix. The temporary HUD fade, health bar artwork and emulator presentation filtering remain separate.

## Verification

Run build.ps1 with -TestRender, the supported executables and the game text directory. CheckRender tests RGB primaries, greys, map colours, style selection, state restoration, multisampling and resets. See [the comparison report](Parity.md) for the window captures and scope.
