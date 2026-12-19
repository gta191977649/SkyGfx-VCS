## Screenshots

[![PCSX2, SKYGFX-PS2 with Trails on, and stock PS2 style at 08:23, 19:30 and 21:00](screenshots/ps2-comparison.png)](screenshots/ps2-comparison.png)

Left to right — **PCSX2**, **SKYGFX-PS2 + Trails ON**, **20th Anniversary PS2**. The middle column uses optional Fort Baxter light colours that are not bundled with v0.10.0.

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
   - **[Full](https://github.com/gta191977649/SkyGfx-VCS/releases/download/v0.10.0/SkyGfx-VCS-v0.10.0-Full-x64.zip)** for a fresh install. Back up `libmpg123-0.dll` first.
   - **[Plugin](https://github.com/gta191977649/SkyGfx-VCS/releases/download/v0.10.0/SkyGfx-VCS-v0.10.0-Plugin-x64.zip)** if you already use [gtavcs20-plugin-loader](https://github.com/0xcds4r/gtavcs20-plugin-loader/releases/tag/v0.5.16) API v2.
2. Open **Options → Graphics Setup**. Set **Visual Style** to **SKYGFX-PS2** and **Trails** to **ON**.

Press **F9** to toggle Trails. Settings are saved in `plugins/SkyGfx.cfg`.

Upgrading from ASI? Move `scripts/SkyGfx.asi` out of the game folder before launch. Leave `scripts/SkyGfx.ini` for import. Remove `dinput8.dll` only if it came with SkyGfx and no other mods use it.
