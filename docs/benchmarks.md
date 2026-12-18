# Menu and map performance

## 0.1.3 compatibility check on Tequila 0.4.0

The live measurements below used the first 0.1.3 build for Tequila 0.4.0. The expanded build adds runtime profiles and checks the frame wait fingerprint at startup. It passed offline checks on all 34 distinct runtime builds. The frame pacing and animation timing logic is unchanged.

The direct loader started v0.1.3 on game build 1.0.2.1 with automatic pacing and DLSS 4× configured for gameplay. With the previous plugin, the same runtime loaded the ASI but the plugin rejected the changed runtime layout.

The first pause menu visit lasted 1.5 seconds and showed 69.33 native FPS. This was a brief transition into the map. For each map visit, the table uses the first six full samples after the opening window. The plugin counts frames and flip waits at different points in each frame, so their totals can differ by one.

| Map entry | Wall time | Timer | Native frames | Native FPS | Clock ratio | Converted flip waits |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| From pause | 12.110 s | 12.101 s | 797 | 65.81 | 0.9993× | 796 of 796 |
| Direct | 12.109 s | 12.099 s | 764 | 63.09 | 0.9992× | 764 of 764 |

Tequila independently logged 67.5 and 62.4 FPS in the two five-second windows fully inside the first map visit. Frame generation paused on map entry. After leaving the map, the first two full 15-second samples recorded **zero converted waits** across 716 flips. Tequila reported 4× presentation again. These measurements cover frame pacing and the shared timer. They do not measure controller latency or individual animation speeds.

## 0.1.2 timing check on Tequila

The first timing build ran on Tequila 0.3.0 with the direct loader, automatic frame pacing and DLSS 4× configured for gameplay. On the full-screen map, the overlay showed 101 FPS, 9.9 ms and 1× frame generation. The first 60 complete two-second samples after discarding the opening window contained 12,025 frames over 121.063 seconds, averaging **99.33 native FPS**. All 12,025 flip waits were converted.

The playtester reported normal controller movement and animation speed at the higher frame rate. Two independent read-only checks of the continuous engine timer measured 3,003 ms over roughly 3 seconds (306 frames) and 5,001 ms over roughly 5 seconds (499 frames).

The original diagnostic counter stopped advancing when the game paused. The release build uses the continuous timer for reporting and the speed guard. It passed offline tests after that correction. The live figures above came from the first timing build.

## 0.1.1 live check

On the published Windows build, the first two full map visits averaged 60.14 and 52.81 native FPS over stable samples. The first pause visit averaged 67.88 FPS. The original build did not record timer speed. The scenes and workloads differed between runs, so these numbers cannot establish a performance gain for 0.1.2.

## 0.1.0 baseline and initial results

| Screen or reference | Sample | Native FPS | Mean frame time | Converted flip waits |
| --- | ---: | ---: | ---: | ---: |
| Historical reference before installation | 25 readings | 30.00 | 33.3 ms | — |
| Pause menu, first two visits | 14.124 s | 72.22 | 13.85 ms | 1,018 of 1,018 |
| Pause menu, third visit | 22.297 s | 44.98 | 22.23 ms | 1,004 of 1,004 |
| Full-screen map | 121.094 s | 66.06 | 15.14 ms | 7,999 of 7,999 |

The live test used Tequila 0.3.0 with direct ASI loading, build 1.0.2.1, an RTX 4070 Ti SUPER, 2560×1440, DLSS Quality, 4× frame generation and automatic frame pacing. The earlier reference used the same build. Its screen was unlabeled and the workload was uncontrolled, so it cannot establish a precise before-and-after improvement.

The [plugin samples](plugin-samples.csv) contain complete windows grouped by visit. Divide total frames by total elapsed seconds to reproduce the weighted averages. All three pause visits combined averaged **55.54 native FPS**. The map ranged from 57.54 to 71.43 FPS across two-second windows. The [runtime samples](runtime-samples.csv) independently averaged 65.80 native FPS on the map.

The runtime reported that 4× presentation resumed after leaving the menu. Physical display FPS, input latency, animation cadence and individual generated frames were not captured externally. This initial test did not cover other runtime builds, ViceHook reloads, every individual tab, direct map entry, phone, cutscenes or frame generation disabled.

## Repeat the comparison

Use the observation build for a baseline, then the release build. Restart between variants. Keep the scene, display, graphics settings, map zoom and input path fixed. Hold each menu screen for at least 15 seconds and allow at least 35 seconds outside the menu.

Run the summary tool with the path to your local plugin log.

```powershell
.\tools\measure.ps1 -Log ".\MenuFPSUnlocker.log"
```

The summary uses the latest session and omits windows around transitions. It can include fewer samples than the fixed intervals recorded here. Check that the release converts eligible waits only on the pause menu and map, that the observation build converts none and that the previous presentation mode returns after closing the menu.
