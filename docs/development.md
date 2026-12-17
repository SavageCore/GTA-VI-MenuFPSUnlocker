# Implementation notes

## Startup and compatibility

The C++20 plugin uses the static MSVC runtime and Windows system libraries. A worker thread handles initialization outside the loader lock. The plugin checks host metadata, build identity and the expected device functions before installing its callback.

Version 0.1.1 checks the game module name, image headers and one SHA-256 digest calculated with Windows CNG. The digest covers the same eight regions as version 0.1.0. The plugin reads them locally at startup and stores no reference instructions in the distribution. This check covers the layout the plugin depends on. It cannot verify the authenticity of an entire installation.

## Frame handling

Each relevant frame event samples the current pause menu and map state directly. This works while scripts are suspended. The map takes priority if both are active. Missing, unstable or unexpected state keeps ordinary frame timing. A lack of frame-generation inputs alone never triggers the override.

For a recognized blocking wait on a target screen, the plugin asks the original runtime function to poll immediately. The runtime still handles frame tokens and accounting. Ordinary polls, unrelated waits and the configured frame interval keep their original behavior. A runtime error disables the override and requests restoration of the previous callback.

One resident copy handles requests during optional ViceHook reloads. This keeps callbacks valid for work already in progress. Restart the host after updating the plugin.

## Validation

The default tests use synthetic UI states, simulated waits, a private callback table and an unsupported test host. They require no game or third-party files. Coverage includes 50 menu cycles, 100,000 map waits and 100 callback installation and restoration cycles.

Additional local checks use read-only, non-executable mappings. The layout test makes a private memory copy of just the regions it checks. It verifies that a missing region or a change to any individual input byte prevents activation. Never attach local images, memory dumps or full logs to test reports.

## Acknowledgments

The GTA VI Spotify Radio project, ViceHook documentation, VISE, VI-Ultrawide and the runtime developers' public technical work informed the compatibility research.
