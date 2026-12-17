## Screenshots

| PS2 style · v0.9 | Trails OFF | Trails ON |
| :--- | :---: | :---: |
| **21:00**<br>Weather ID 3 | ![Ocean Drive at dusk with Trails off](screenshots/2100-off.png) | ![Ocean Drive at dusk with Trails on](screenshots/2100-on.png) |
| **06:00**<br>Weather ID 4 | ![Sunlight through the palms with Trails off](screenshots/0600-coast-id4-off.png) | ![Sunlight through the palms with Trails on](screenshots/0600-coast-id4-on.png) |
| **22:15**<br>Weather ID 4 | ![Orange skyline with Trails off](screenshots/2215-off.png) | ![Orange skyline with Trails on](screenshots/2215-on.png) |

## How to install

For **GTA Vice City Stories 20th Anniversary Edition x64** (original and fast_fix2). v0.9 uses the game's own lighting and blur settings. No extra data files are needed.

1. Close the game. If upgrading from ASI, move `scripts/SkyGfx.asi` out of the game folder. Leave `scripts/SkyGfx.ini` for automatic import. Remove `dinput8.dll` only if it came with SkyGfx and no other mods use it.
2. Extract **one** [v0.9 package](https://github.com/gta191977649/SkyGfx-VCS/releases/tag/v0.9) next to `gta_vcs.exe`.
   - **[Full](https://github.com/gta191977649/SkyGfx-VCS/releases/download/v0.9/SkyGfx-VCS-v0.9-Full-x64.zip)** for a fresh install. Back up `libmpg123-0.dll` first.
   - **[Plugin](https://github.com/gta191977649/SkyGfx-VCS/releases/download/v0.9/SkyGfx-VCS-v0.9-Plugin-x64.zip)** if you already have [gtavcs20-plugin-loader](https://github.com/0xcds4r/gtavcs20-plugin-loader/releases/tag/v0.5.16) API v2.
3. In **Options → Graphics Setup**, choose **PS2** and turn **Trails ON** for the full effects. Press **F9** to toggle Trails. PSP and PC keep their own visual styles.

Your settings stay in `plugins/SkyGfx.cfg`. To use the previous materials, set `MaterialPipeline=Leeds` with the game closed.
