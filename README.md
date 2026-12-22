# Menu FPS Unlocker

A Windows x64 ASI plugin for the pause menu, its tabs and the full-screen map in Grand Theft Auto VI 1.0.2.1. It removes the blocking frame wait on these screens. It sets no FPS target and leaves gameplay timing, VSync and frame generation settings alone.

**New in v0.1.6** — Adds exact profiles for LARP More Better 0.8.1 (`larp.exe` and `larp-znver5.exe`) and accepts its 1 ms minimum timer step under the unlimited frame-rate setting. [GitHub release updates](#automatic-updates) are enabled by default. You can turn them off before the first launch.

The plugin keeps the animation and controller timing fix from v0.1.2. It temporarily lets the engine timer use elapsed time in the pause menu and map, then restores the previous minimum time step on exit.

This independent project is intended for offline single-player use with a lawfully obtained copy where modifications are permitted. It is unaffiliated with Rockstar Games, Take-Two Interactive and the runtime developers. Product names identify compatibility. The project includes no game files, assets, launchers or loaders.

## Launcher compatibility

**Use the v0.1.6 build for LARP More Better 0.8.1, Tequila 0.5.0 or VODKA 0.8.1.** If your launcher offers multiple runtimes, look up the one that starts the game. All rows require game build **1.0.2.1 (Series X)** and existing Windows x64 ASI support.

| Launcher or runtime | Runtime version | v0.1.1 | v0.1.2 | v0.1.3 | v0.1.4 | v0.1.5 | v0.1.6 | Runtime executable |
| --- | --- | :---: | :---: | :---: | :---: | :---: | :---: | --- |
| Tequila | 0.5.0, 0.4.1–0.4.3 | — | — | — | Yes | Yes | Yes | `tequila.exe` |
| Tequila | 0.4.0 | — | — | Yes | Yes | Yes | Yes | `tequila.exe` |
| Tequila | 0.3.0 | Yes | Yes | Yes | Yes | Yes | Yes | `tequila.exe` |
| Tequila | 0.3.0-pre, 0.2.0, 0.1.0 | — | — | Yes | Yes | Yes | Yes | `tequila.exe` |
| VODKA | 0.8.0, 0.8.1 | — | — | — | Yes | Yes | Yes | `vodka.exe` |
| VODKA | 0.7.7 | Yes | Yes | Yes | Yes | Yes | Yes | `vodka.exe` |
| VODKA | 0.7.0–0.7.6, 0.6.0–0.6.3 | — | — | Yes | Yes | Yes | Yes | `vodka.exe` |
| VODKA RDNA | 1.4.2-pre.4 | — | — | Yes | Yes | Yes | Yes | `vodka.exe` or `vodka-znver5.exe` |
| VODKA GTX10 | 0.7.5-gtx10.1, 0.7.3-gtx10.1, 0.7.1-gtx10.1, 0.7.0-gtx10.1 | — | — | Yes | Yes | Yes | Yes | `vodka.exe` |
| VODKA GTX10 | 0.6.3-gtx10.1, 0.6.0-gtx10.1, 0.5.5-gtx10.3, 0.5.5-gtx10.2 | — | — | Yes | Yes | Yes | Yes | `vodka.exe` |
| GRAPPA | 1.0.0 | — | — | Yes | Yes | Yes | Yes | `grappa-core.exe` |
| SandyPascal | 1.0.1, 1.0.0 | — | — | Yes | Yes | Yes | Yes | `vodka.exe` |
| Bandaid | 0.0.4 | — | — | Yes | Yes | Yes | Yes | `larp.exe` |
| LARP More Better | 0.8.1 | — | — | — | — | Yes | Yes | `larp.exe` or `larp-znver5.exe` |
| Kestrel | 3.7.2 | — | — | Yes | Yes | Yes | Yes | `kestrel.exe` |
| LimberDev | 2026.16.10.02 | — | — | Yes | Yes | Yes | Yes | `LimberDev.exe` |
| LinkoArts | 0.48.34 | — | — | Yes | Yes | Yes | Yes | `LinkoArts-VI.exe` |
| VIvid-8GB | 1.1.1 | — | — | Yes | Yes | Yes | Yes | `VIvid.exe` |

**Yes** means the mod has an exact profile. **—** means the version lacks support. The local Tequila 0.4.3 patch based on v0.1.3 is included in v0.1.4.

### After a runtime update

An unrecognized build keeps stock frame pacing. Each new executable needs a verified profile in a mod release. The updater can still check for a release when a known runtime filename starts with an unsupported build. A frontend can work if it starts a supported runtime unchanged and loads the ASI.

**Test coverage** — [In-game measurements](docs/benchmarks.md) cover earlier builds on Tequila 0.3.0 and 0.4.0. The six v0.1.4 profiles passed offline executable checks, as did the two new LARP More Better profiles; the x86-64-v3 build was also verified in game (pause menu and map conversions above 30 FPS, stock pacing restored in gameplay), while the znver5 build has offline checks only. ViceHook 0.14.0 is optional.

<details>
<summary>Build IDs for Tequila and VODKA across mod versions</summary>

| Runtime | Build ID |
| --- | --- |
| Tequila 0.5.0 | `f3a254a1eba8-20261220054744` |
| Tequila 0.4.3 | `7c09631b53d2-20261219032034` |
| Tequila 0.4.2 | `e39ba54c36b7-20261219004614` |
| Tequila 0.4.1 | `efb497301791-20261218232731` |
| Tequila 0.4.0 | `16ffc3acaeee-20261218181506` |
| Tequila 0.3.0 | `9948c3aeb4d5-20261216220514` |
| VODKA 0.8.1 | `da4549a76632-20261219050901` |
| VODKA 0.8.0 | `7fc1ea06e380-20261219040349` |
| VODKA 0.7.7 | `6a4f304a73eb-20261217013752` |

Some forks have a generic build ID or none at all. The plugin also checks the runtime's frame wait function and the game layout. See [implementation notes](docs/development.md) for details.

</details>

## Install or remove

1. Close the game. Put one copy of **`MenuFPSUnlocker.asi`** in the active runtime's `mods` folder, usually beside the executable listed above. Replace the old copy when upgrading. No configuration file is needed.
2. Launch normally. Check the latest session in `MenuFPSUnlocker.log` beside that executable for `mode=unlock`, the recognized runtime and `Active on 1.0.2.1`.
3. Open the pause menu, visit the map and resume play. The log should show `UI -> pause`, `UI -> map` and `UI -> other`.

Close the game before replacing or removing the ASI. The active copy stays in memory until exit. The log rolls over at about 1 MiB and retains one backup (`MenuFPSUnlocker.log.1`). The plugin does not edit game files or saved settings.

## Automatic updates

Install v0.1.4 or newer manually once. Earlier versions cannot update themselves. On launch, the ASI checks [this project's latest GitHub release](https://github.com/davidbelesp/GTA-VI-MenuFPSUnlocker/releases/latest) in the background. It accepts only a newer stable `vX.Y.Z` release. It never updates the launcher, game or other mods.

The updater checks the ZIP against GitHub's SHA-256 digest and the ASI against the packaged checksum and release version. It replaces `mods/MenuFPSUnlocker.asi` on disk and saves the previous file as `MenuFPSUnlocker.asi.bak`. **Restart the game to use the update.** Check `MenuFPSUnlocker.update.log` beside the runtime executable for the result. If GitHub is unavailable, the installed mod can still run.

- **Stay offline or keep a version** — Create an empty file named `MenuFPSUnlocker.no-update` next to the ASI before launching. Remove it to resume checks.
- **Roll back** — Close the game, create the opt-out file, move the current ASI out of `mods` and rename `MenuFPSUnlocker.asi.bak` to `MenuFPSUnlocker.asi`.
- **Trust and privacy** — Updates use public HTTPS requests to GitHub. No token, logs, launcher details or game data are sent. The checksums protect download integrity. Both come from GitHub, so enabling updates means trusting this repository's release publishers.

## Build and test

Use Windows 10 or later, Visual Studio 2022 Build Tools with Desktop development with C++, a Windows SDK and CMake 3.24 or newer. Run these commands in PowerShell from the project root.

```powershell
cmake -S . -B build/release -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=ON -DMENU_FPS_OBSERVE_ONLY=OFF
cmake --build build/release --config Release --parallel
ctest --test-dir build/release -C Release --output-on-failure
```

The output is `build/release/Release/MenuFPSUnlocker.asi`. To measure a baseline, substitute `build/observe` in all three commands and set `-DMENU_FPS_OBSERVE_ONLY=ON`. That variant records events and forwards every wait unchanged. Install one variant at a time.

The default build fetches a SHA-256-pinned copy of [miniz](https://github.com/richgel999/miniz/releases/tag/3.1.2) at configure time and links it statically. For a build without networking or this dependency, set `-DMENU_FPS_AUTO_UPDATE=OFF`. Observation builds always omit the updater. See [release packaging](docs/development.md#release-packaging) for the local ZIP target.

## Troubleshooting

- **No log** — Check that the host loaded the ASI and can write to its directory.
- **No update** — Confirm the ASI is in the runtime's `mods` folder under its original name and the folder is writable. Check the opt-out filename and the update log. A locked file may require a manual upgrade with the game closed.
- **Inactive** — Compare the plugin and runtime versions with the table. A timestamp, image size, build ID or fingerprint mismatch can mean the runtime was updated or rebuilt. A changed device table can indicate another plugin modifying frame pacing. Startup waits up to two minutes for the game module.
- **Animations feel fast** — Look at `clock_ratio` over several full menu samples. A value near 1.0 means one second on the measured engine timer per real second. Report the screen, native FPS, ratio and whether panning, zoom or navigation is affected. Some controls may have separate repeat logic.
- **Stock pacing** — Unexpected timer settings or a competing timer change prevent the override for that visit. Two consecutive stable menu samples more than 15% fast disable it until restart. Check the log for the reason.
- **Still at 30 FPS** — Check the mode and screen in the log. Compare `flips` and `converted` over a full sample. GPU load, driver settings and display limits still matter. Native FPS and displayed FPS can differ.

See the [benchmark results](docs/benchmarks.md) and [implementation notes](docs/development.md). For issue reports, share the version, screen and aggregate timing results only. Keep full logs, paths, dumps, game files and runtime binaries private.
