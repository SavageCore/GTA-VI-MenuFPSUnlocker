# Menu FPS Unlocker

A Windows x64 ASI plugin for the pause menu, its tabs and the full-screen map in Grand Theft Auto VI 1.0.2.1. It removes the blocking frame wait on these screens. It sets no FPS target and leaves gameplay timing, VSync and frame generation settings alone.

**New in v0.1.3** — One ASI now recognizes 34 Windows runtime builds, including Tequila 0.4.0 and VODKA 0.7.7. See [launcher compatibility](#launcher-compatibility) to find your version.

The plugin keeps the animation and controller timing fix from v0.1.2. It temporarily lets the engine timer use elapsed time in the pause menu and map, then restores the previous minimum time step on exit.

This independent project is intended for offline single-player use with a lawfully obtained copy where modifications are permitted. It is unaffiliated with Rockstar Games, Take-Two Interactive and the runtime developers. Product names identify compatibility. The project includes no game files, assets, launchers or loaders.

## Launcher compatibility

**Use v0.1.3 for Tequila 0.4.0.** All three mod versions recognize VODKA 0.7.7. For normal map animation and controller speed, choose v0.1.2 or newer.

If your launcher lets you choose a runtime, look up the **runtime that actually starts the game**. Different launchers can start the same executable. All rows require game build **1.0.2.1 (Series X)** and an existing Windows x64 ASI loader.

| Launcher or runtime | Launcher version | Mod v0.1.1 | Mod v0.1.2 | Mod v0.1.3 | Runtime executable |
| --- | --- | :---: | :---: | :---: | --- |
| Tequila | 0.4.0 | — | — | Yes | `tequila.exe` |
| Tequila | 0.3.0 | Yes | Yes | Yes | `tequila.exe` |
| Tequila | 0.3.0-pre, 0.2.0, 0.1.0 | — | — | Yes | `tequila.exe` |
| VODKA | 0.7.7 | Yes | Yes | Yes | `vodka.exe` |
| VODKA | 0.7.0–0.7.6, 0.6.0–0.6.3 | — | — | Yes | `vodka.exe` |
| VODKA RDNA | 1.4.2-pre.4 | — | — | Yes | `vodka.exe` or `vodka-znver5.exe` |
| VODKA GTX10 | 0.7.5-gtx10.1, 0.7.3-gtx10.1, 0.7.1-gtx10.1, 0.7.0-gtx10.1 | — | — | Yes | `vodka.exe` |
| VODKA GTX10 | 0.6.3-gtx10.1, 0.6.0-gtx10.1, 0.5.5-gtx10.3, 0.5.5-gtx10.2 | — | — | Yes | `vodka.exe` |
| GRAPPA | 1.0.0 | — | — | Yes | `grappa-core.exe` |
| SandyPascal | 1.0.1, 1.0.0 | — | — | Yes | `vodka.exe` |
| Bandaid | 0.0.4 | — | — | Yes | `larp.exe` |
| Kestrel | 3.7.2 | — | — | Yes | `kestrel.exe` |
| LimberDev | 2026.16.10.02 | — | — | Yes | `LimberDev.exe` |
| LinkoArts | 0.48.34 | — | — | Yes | `LinkoArts-VI.exe` |
| VIvid-8GB | 1.1.1 | — | — | Yes | `VIvid.exe` |

**Yes** means the mod recognizes the specific Windows build. **—** means that mod version stays inactive. An unlisted frontend can work if it starts a listed runtime unchanged and loads the ASI. An unrecognized runtime stays inactive even if the filename or version matches.

**Test coverage** — [In-game measurements](docs/benchmarks.md) cover Tequila 0.3.0 and 0.4.0. The v0.1.3 compatibility checks passed offline against all 34 distinct runtime executables in the table. VODKA and the other runtime families still need in-game testing. ViceHook 0.14.0 is optional.

<details>
<summary>Build IDs for Tequila and VODKA across mod versions</summary>

| Runtime | Build ID |
| --- | --- |
| Tequila 0.4.0 | `16ffc3acaeee-20261218181506` |
| Tequila 0.3.0 | `9948c3aeb4d5-20261216220514` |
| VODKA 0.7.7 | `6a4f304a73eb-20261217013752` |

Some forks have a generic build ID or none at all. The plugin also checks the runtime's frame wait function and the game layout. See [implementation notes](docs/development.md) for details.

</details>

## Install or remove

1. Close the game. Put one copy of **`MenuFPSUnlocker.asi`** in the active runtime's `mods` folder, usually beside the executable listed above. Replace the old copy when upgrading. No configuration file is needed.
2. Launch normally. Check the latest session in `MenuFPSUnlocker.log` beside that executable for `mode=unlock`, the recognized runtime and `Active on 1.0.2.1`.
3. Open the pause menu, visit the map and resume play. The log should show `UI -> pause`, `UI -> map` and `UI -> other`.

Close the game before replacing or removing the ASI. The active copy stays in memory until exit. The log rolls over at about 1 MiB and retains one backup (`MenuFPSUnlocker.log.1`). The plugin does not edit game files or saved settings.

## Build and test

Use Windows 10 or later, Visual Studio 2022 Build Tools with Desktop development with C++, a Windows SDK and CMake 3.24 or newer. Run these commands in PowerShell from the project root.

```powershell
cmake -S . -B build/release -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=ON -DMENU_FPS_OBSERVE_ONLY=OFF
cmake --build build/release --config Release --parallel
ctest --test-dir build/release -C Release --output-on-failure
```

The output is `build/release/Release/MenuFPSUnlocker.asi`. To measure a baseline, substitute `build/observe` in all three commands and set `-DMENU_FPS_OBSERVE_ONLY=ON`. That variant records events and forwards every wait unchanged. Install one variant at a time.

## Troubleshooting

- **No log** — Check that the host loaded the ASI and can write to its directory.
- **Inactive** — Compare the plugin and runtime versions with the table. A timestamp, image size, build ID or fingerprint mismatch can mean the runtime was updated or rebuilt. A changed device table can indicate another plugin modifying frame pacing. Startup waits up to two minutes for the game module.
- **Animations feel fast** — Look at `clock_ratio` over several full menu samples. A value near 1.0 means one second on the measured engine timer per real second. Report the screen, native FPS, ratio and whether panning, zoom or navigation is affected. Some controls may have separate repeat logic.
- **Stock pacing** — Unexpected timer settings or a competing timer change prevent the override for that visit. Two consecutive stable menu samples more than 15% fast disable it until restart. Check the log for the reason.
- **Still at 30 FPS** — Check the mode and screen in the log. Compare `flips` and `converted` over a full sample. GPU load, driver settings and display limits still matter. Native FPS and displayed FPS can differ.

See the [benchmark results](docs/benchmarks.md) and [implementation notes](docs/development.md). For issue reports, share the version, screen and aggregate timing results only. Keep full logs, paths, dumps, game files and runtime binaries private.
