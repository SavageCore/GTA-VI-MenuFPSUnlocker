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

## Validation

The default tests use synthetic UI states, simulated waits, a private callback table and an unsupported test host. They require no game or third-party files. Coverage includes 50 menu cycles, 100,000 map waits and 100 callback installation and restoration cycles. Each profile is tested for correct selection with a synthetic digest and rejection of changed image headers, unreadable memory, mismatched build markers where present, changes to each device entry and changes to the frame wait function.

Timing tests model 24–240 FPS, conflicting writes, restoration and the speed guard. A test-only loader exercises the compiled ASI with repeated callbacks and temporary modules on an unsupported host. It checks notifications and registration without loading the game. Never install the files under `loader-tests`. The Windows workflow builds and tests both variants without publishing artifacts.

For additional local checks, run `menu_tests.exe` with the game image path followed by one or more runtime executable paths in any order. Keep the original runtime filenames. The tests use read-only, non-executable mappings. The layout test makes a private memory copy of just the regions it checks. It verifies that a missing game region or a change to any individual byte of the game digest input prevents activation. The runtime test checks the relocated device table and the actual wait digest, then changes bytes at the start, middle and end of the function to verify rejection.

Before adding another profile, confirm ASI loading, the game module identity, the wait interface, zero-timeout behavior and token handling for that exact build. Check the function range for relocations before calculating the digest. A successful offline check verifies the executable layout. Record live menu frame times, clock behavior and gameplay restoration separately. Never attach local images, memory dumps or full logs to test reports.

## Acknowledgments

The GTA VI Spotify Radio project, ViceHook documentation, VISE, VI-Ultrawide and the runtime developers' public technical work informed the compatibility research.
