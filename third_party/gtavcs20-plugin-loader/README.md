# gtavcs20-plugin-loader SDK

The headers and MIT license are unchanged from [v0.5.16](https://github.com/0xcds4r/gtavcs20-plugin-loader/tree/e1582f4c0b139321e7b45b3b31515e0624762c81). SkyGfx uses API v2.

## Build and package

Use 64-bit MinGW-w64 and PowerShell from the SkyGfx repository root. Run `./build.ps1` to build the plugin. Pass `-TextDirectory` with the game TEXT directory and `-Executables` with the supported game executable paths to run the menu and compatibility tests.

Download `libmpg123-0.dll` and `libmpg123-0-orig.dll` from the [v0.5.16 release](https://github.com/0xcds4r/gtavcs20-plugin-loader/releases/tag/v0.5.16) into a separate folder. Run `./package.ps1 -LoaderDirectory <folder>`. Packaging verifies the two release assets by SHA-256 before creating both ZIPs in `dist`.
