# SkyGfx VCS

PS2-style rendering for **GTA Vice City Stories 20th Anniversary Edition** on Windows x64.

**[Download v0.11.0](https://github.com/gta191977649/SkyGfx-VCS/releases/tag/v0.11.0)** · [Installation](#how-to-install) · [All changes](docs/Release-0.11.0.md)

In **Options → Graphics Setup**, choose **Visual Style → SKYGFX-PS2** and set **Trails → ON**.

## Screenshots

### What changed in v0.11.0

Both columns use **SKYGFX-PS2**, **Trails ON**, `RadiosityMode=GS` and the original Anniversary Edition textures. Click a frame to see it at full size.

| Scene | v0.10.0 | v0.11.0 |
| --- | :---: | :---: |
| **06:00 · Storm clouds** | [![Storm clouds above the fence in v0.10.0](screenshots/v0.11.0/clouds-before.png)](screenshots/v0.11.0/clouds-before.png) | [![Storm clouds above the fence in v0.11.0](screenshots/v0.11.0/clouds-after.png)](screenshots/v0.11.0/clouds-after.png) |
| **08:23 · Sun through clouds** | [![Backlit palms and the skyline in v0.10.0](screenshots/v0.11.0/sun-before.png)](screenshots/v0.11.0/sun-before.png) | [![Backlit palms and the skyline in v0.11.0](screenshots/v0.11.0/sun-after.png)](screenshots/v0.11.0/sun-after.png) |
| **06:09 · Tree alpha test** | [![Overlapping palm leaves against the sky in v0.10.0](screenshots/v0.11.0/palm-before.png)](screenshots/v0.11.0/palm-before.png) | [![Overlapping palm leaves against the sky in v0.11.0](screenshots/v0.11.0/palm-after.png)](screenshots/v0.11.0/palm-after.png) |
| **19:30 · Molotov impact** | [![Ground fire and the rising burst in v0.10.0](screenshots/v0.11.0/molotov-before.png)](screenshots/v0.11.0/molotov-before.png) | [![Ground fire and the rising burst in v0.11.0](screenshots/v0.11.0/molotov-after.png)](screenshots/v0.11.0/molotov-after.png) |
| **19:30 · Marker glow** | [![Blue mission arrow at sunset in v0.10.0](screenshots/v0.11.0/arrow-before.png)](screenshots/v0.11.0/arrow-before.png) | [![Blue mission arrow at sunset in v0.11.0](screenshots/v0.11.0/arrow-after.png)](screenshots/v0.11.0/arrow-after.png) |

The fire captures show the same stage of the impact. Camera shake and individual flames vary between runs. No optional particle profile or replacement TXD was used.

### PCSX2 and Anniversary Edition

[![PCSX2, SKYGFX-PS2 with Trails on, and stock PS2 style at 08:23, 19:30 and 21:00](screenshots/ps2-comparison.png)](screenshots/ps2-comparison.png)

Left to right — **PCSX2**, **SKYGFX-PS2 + Trails ON**, **20th Anniversary PS2**. This earlier comparison uses optional Fort Baxter light colours in the middle column. The downloads omit these local colours.

**Escobar International Airport · 07:06 · Weather ID 4**

Compare the sunlit wall and pavement on the right. Both captures use the same camera and each style’s default brightness.

| 20th Anniversary · Stock PS2 | SKYGFX-PS2 + Trails ON |
| :---: | :---: |
| [![Stock PS2 style on the airport ramp](screenshots/0706-airport-stock.png)](screenshots/0706-airport-stock.png) | [![The same ramp with SKYGFX-PS2 and Trails on](screenshots/0706-airport-skygfx.png)](screenshots/0706-airport-skygfx.png) |

<details>
<summary>More comparisons with the original PS2 style</summary>

| PS2 style | Trails OFF | Trails ON |
| :--- | :---: | :---: |
| **21:00**<br>Weather ID 3 | ![Ocean Drive at dusk with Trails off](screenshots/2100-off.png) | ![Ocean Drive at dusk with Trails on](screenshots/2100-on.png) |
| **06:00**<br>Weather ID 4 | ![Sunlight through the palms with Trails off](screenshots/0600-coast-id4-off.png) | ![Sunlight through the palms with Trails on](screenshots/0600-coast-id4-on.png) |
| **22:15**<br>Weather ID 4 | ![Orange skyline with Trails off](screenshots/2215-off.png) | ![Orange skyline with Trails on](screenshots/2215-on.png) |

</details>

## How to install

For **GTA Vice City Stories 20th Anniversary Edition x64** (original and fast_fix2).

1. Close the game. Extract **one** package next to `gta_vcs.exe`.
   - **[Full](https://github.com/gta191977649/SkyGfx-VCS/releases/download/v0.11.0/SkyGfx-VCS-v0.11.0-Full-x64.zip)** for a fresh install. Back up `libmpg123-0.dll` first.
   - **[Plugin](https://github.com/gta191977649/SkyGfx-VCS/releases/download/v0.11.0/SkyGfx-VCS-v0.11.0-Plugin-x64.zip)** if you already use [gtavcs20-plugin-loader](https://github.com/0xcds4r/gtavcs20-plugin-loader/releases/tag/v0.5.16) API v2.
2. Open **Options → Graphics Setup**. Set **Visual Style** to **SKYGFX-PS2** and **Trails** to **ON**.

Press **F9** to toggle Trails. Settings are saved in `plugins/SkyGfx.cfg`.

Tree dual pass is enabled by default. Set `TreeDualPass=0` under `[SkyGfx]` for the single-pass PS2 alpha test. The default glow mode is `RadiosityMode=SkyGfx`. Use `RadiosityMode=GS` to match the new screenshots.

Upgrading from ASI? Move `scripts/SkyGfx.asi` out of the game folder before launch. Leave `scripts/SkyGfx.ini` for import. Remove `dinput8.dll` only if it came with SkyGfx and no other mods use it.
