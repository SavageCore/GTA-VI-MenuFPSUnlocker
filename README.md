# Menu FPS Unlocker

A Windows x64 ASI plugin for the pause menu, its tabs and the full-screen map in Grand Theft Auto VI 1.0.2.1. It removes the blocking frame wait on these screens. It sets no FPS target and leaves gameplay timing, VSync and frame generation settings alone.

**New in v0.1.2** — Map animations and controller movement keep their normal speed at high frame rates. The plugin temporarily lets the shared engine timer use elapsed time in the pause menu and map, then restores the previous minimum time step on exit.

This independent project is intended for offline single-player use with a lawfully obtained copy where modifications are permitted. It is unaffiliated with Rockstar Games, Take-Two Interactive and the runtime developers. Product names identify compatibility. The project includes no game files, assets, launchers or loaders.

## Compatibility

| Runtime | Supported build ID | Test coverage |
| --- | --- | --- |
| Tequila 0.3.0 | `9948c3aeb4d5-20261216220514` | Direct loading tested in-game. See [measurements](docs/benchmarks.md) |
| VODKA 0.7.7 | `6a4f304a73eb-20261217013752` | Offline checks only |

The plugin requires an existing compatible installation with ASI support. ViceHook 0.14.0 is optional. Unknown builds stay inactive even if the version number matches. A SHA-256 fingerprint covers the UI, frame waits and timer logic.

## Install or remove

1. Close the game and put one copy of **`MenuFPSUnlocker.asi`** in the existing `mods` folder. No configuration file is needed.
2. Launch normally. Check `MenuFPSUnlocker.log` beside the host executable for `mode=unlock` and `Active on 1.0.2.1`.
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
- **Inactive** — Check both build IDs and look for another plugin modifying frame pacing. Startup waits up to two minutes for the game module.
- **Animations feel fast** — Look at `clock_ratio` over several full menu samples. A value near 1.0 means one second on the measured engine timer per real second. Report the screen, native FPS, ratio and whether panning, zoom or navigation is affected. Some controls may have separate repeat logic.
- **Stock pacing** — Unexpected timer settings or a competing timer change prevent the override for that visit. Two consecutive stable menu samples more than 15% fast disable it until restart. Check the log for the reason.
- **Still at 30 FPS** — Check the mode and screen in the log. Compare `flips` and `converted` over a full sample. GPU load, driver settings and display limits still matter. Native FPS and displayed FPS can differ.

See the [benchmark results](docs/benchmarks.md) and [implementation notes](docs/development.md). For issue reports, share the version, screen and aggregate timing results only. Keep full logs, paths, dumps, game files and runtime binaries private.
