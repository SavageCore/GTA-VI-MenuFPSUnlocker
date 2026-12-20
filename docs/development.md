# Implementation notes

## Startup and compatibility

The C++20 plugin uses the static MSVC runtime and Windows system libraries. A worker thread handles initialization outside the loader lock. The plugin checks host metadata, build identity and the expected device functions before installing its callback.

The launcher can start a separate executable. The ASI checks that executable against the profiles in `src/profiles.hpp`. The filename, PE timestamp and image size identify a single candidate. A compile-time check rejects duplicate candidates and out-of-bounds ranges. The ASI verifies the build marker when available and checks the interval, wait and statistics entries in the device table. It also checks a SHA-256 digest of the runtime's frame wait function, including on forks that share a generic build ID. Any mismatch or unreadable image keeps the plugin inactive. The log names the matched runtime and version.

The [compatibility table](../README.md#launcher-compatibility) lists the versions recognized by each mod release. Two SandyPascal packages use the same executable. The VODKA RDNA package contains two distinct executables. A frontend that starts an existing runtime needs no separate profile as long as it preserves the executable and loads the ASI.

The plugin checks the game module name, image headers and one SHA-256 digest calculated with Windows CNG. The digest covers 13 regions, including the timer initialization and update paths. The plugin reads them locally at startup and stores no reference instructions in the distribution. This checks only the layout the plugin depends on.

## Frame handling

Each relevant frame event samples the current pause menu and map state directly. This works while scripts are suspended. The map takes priority if both are active. Missing, unstable or unexpected state keeps ordinary frame timing. A lack of frame-generation inputs alone never triggers the override.

For a recognized blocking wait on a target screen, the plugin asks the original runtime function to poll immediately. The runtime still handles frame tokens and accounting. Ordinary polls, unrelated waits and the configured frame interval keep their original behavior. A runtime error disables the override and requests restoration of the previous callback.

## Keeping animations at real-time speed

The engine measures elapsed time and can round short frames up to the configured minimum time step. A 30 FPS minimum step of 33.3 ms would advance the affected clocks by two seconds during 60 frames rendered in one second. Removing just the wait exposed this behavior.

On a verified target screen, before converting a blocking wait, the plugin temporarily lowers the shared minimum to the existing engine lower bound. This lets the engine use its own measured time and retain its maximum step, pause handling and time scaling. No controller sensitivity, saved settings or executable instructions change. The field is shared with any other systems still ticking during a menu. The first recognized wait outside the menu, an unreadable UI state, an error or an unload restores the original minimum if the plugin still owns the value. A conflicting write takes priority. Unknown timing settings retain stock pacing.

The log compares an unscaled, minimum-step-limited engine timer against elapsed wall time. Use a build whose startup header includes `timer=continuous`. The initial test build used a gameplay clock that stopped in pause. The summary leaves the ratio blank for missing or frozen samples. Compare full windows on one screen. Transitions, long stalls, loading and engine pauses can skew individual windows. Two consecutive stable converted windows above 1.15× trigger restoration and disable the plugin until restart. This timer cannot independently verify every input or animation subsystem.

## Reloads and diagnostics

One resident copy handles requests during optional ViceHook reloads. Each load registers a new unload callback after the previous registration is consumed. Separate stop and request events handle rapid reloads and temporary copies. Restart the host after updating the plugin. The worker keeps the log open and flushes complete lines. The summary tool reads it while the game runs and clears old results after a failed launch.

## GitHub updates

The normal worker starts one background check for a known runtime executable name, even if its exact profile is missing. The update thread holds its own module reference and runs outside the frame callback and loader lock. The standard installation is `mods/MenuFPSUnlocker.asi` beside the runtime. If a loader uses a temporary copy, its bytes must match the installed file. A missing, changed or inaccessible installation skips the update.

The thread reads the latest stable release from `api.github.com/repos/davidbelesp/GTA-VI-MenuFPSUnlocker/releases/latest`. It compares the numeric components of strict `vX.Y.Z` tags, requires the expected public GitHub URL and allows one HTTPS redirect to GitHub's release asset hosts. The ZIP is limited to 8 MiB and 64 entries. The updater checks the compressed bytes against the SHA-256 digest in the API response before reading two root entries into memory. It checks the ASI checksum, x64 DLL headers, plugin name and embedded version. It never writes paths supplied by the ZIP or loads the downloaded file into the current session.

The installer writes and flushes a temporary file in `mods`, checks it against the verified bytes, rechecks the existing ASI and opt-out marker, then calls Windows `ReplaceFileW` with a backup. A successful update takes effect at the next launch. A failed check is logged independently of the frame timing log. Disable updates before manual rollback. The GitHub account and release infrastructure are trusted for authenticity. There is no separate publisher signature.

## Release packaging

1. Add and test the exact profiles. Increment `project(... VERSION X.Y.Z ...)` in `CMakeLists.txt` and update the compatibility table.
2. Configure and test the default unlock build as described in the README. Run the following commands from the repository root, substituting the version being prepared.

```powershell
cmake --build build/release --config Release --target package_update
build/release/Release/update_tests.exe --verify build/release/packages/Release/MenuFPSUnlocker-v0.1.4-win64.zip
```

3. Use a matching stable release tag such as `v0.1.4` and attach the generated `MenuFPSUnlocker-v0.1.4-win64.zip` to that GitHub release. The packaging target runs locally and never publishes. GitHub must report the release as latest and provide its ZIP digest. Publish a higher version for corrections, since clients skip equal and older versions.

The ZIP contains the ASI and a root `SHA256SUMS.txt` with one lowercase SHA-256 digest, two spaces and `MenuFPSUnlocker.asi`. The plugin is limited to 4 MiB. Keep the versioned startup message and `ViceHookOnLoad` export for compatibility with existing updaters. The miniz license is embedded in the binary and included in the ZIP.

## Validation

The default tests use synthetic UI states, simulated waits, a private callback table and an unsupported test host. They require no game or third-party files. Coverage includes 50 menu cycles, 100,000 map waits and 100 callback installation and restoration cycles. Each profile is tested for correct selection with a synthetic digest and rejection of changed image headers, unreadable memory, mismatched build markers where present, changes to each device entry and changes to the frame wait function.

Timing tests model 24–240 FPS, conflicting writes, restoration and the speed guard. A test-only loader exercises the compiled ASI with repeated callbacks and temporary modules on an unsupported host. It checks notifications and registration without loading the game. Never install the files under `loader-tests`. The Windows workflow builds and tests both variants without publishing artifacts.

The updater test generates local ZIP fixtures and exercises version ordering, invalid metadata, corrupt packages, duplicate entries, offline mode, changed files, replacement of a mapped image and backup rotation. It makes no network requests. Run `build/release/Release/update_tests.exe --probe` separately to fetch and verify the current public Windows release in memory without installing it.

For additional local checks, run `menu_tests.exe` with the game image path followed by one or more runtime executable paths in any order. Keep the original runtime filenames. The tests use read-only, non-executable mappings. The layout test makes a private memory copy of just the regions it checks. It verifies that a missing game region or a change to any individual byte of the game digest input prevents activation. The runtime test checks the relocated device table and the actual wait digest, then changes bytes at the start, middle and end of the function to verify rejection.

Before adding another profile, confirm ASI loading, the game module identity, the wait interface, zero-timeout behavior and token handling for that exact build. Check the function range for relocations before calculating the digest. A successful offline check verifies the executable layout. Record live menu frame times, clock behavior and gameplay restoration separately. Never attach local images, memory dumps or full logs to test reports.

## Acknowledgments

The GTA VI Spotify Radio project, ViceHook documentation, VISE, VI-Ultrawide and the runtime developers' public technical work informed the compatibility research.
