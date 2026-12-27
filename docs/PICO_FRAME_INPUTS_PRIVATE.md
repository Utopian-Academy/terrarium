# Private Pico frame input snapshot — focused software evidence

Independent optimization based on main a0738526493e4289f6f9ca5c6edb0f5d0f53b03f. Do not merge into the pacing proposal or publish without separate review.

Matched physical Zero 2 W panel measurements identified raster work as the dominant current cost (38.939 ms/frame; total 15.271 completed SDL presents/s on a 60 TPS target). Source audit identified repeated display-control and civil/calendar getters during each cell's color calculation. This change takes immutable values once per world raster pass, including a separate incoming voyage scope, retaining all existing formulas, polling intervals and mode semantics. A control or civil second change during rasterization becomes visible in the next pass instead of changing partway through a single raster. No core, RNG, MIDI, simulation, per-cell formulas, crop geometry or render quality change; no per-frame allocation introduced by the scope. Non-Pico preprocessor aliases map to the original functions; desktop/plugin do not enable the scope.

Focused native Linux C++17 -O3 fixtures against exact production source before this documentation-only commit:

| world | equal full cropped frames | raw getter calls old / scoped | civil day/season calls old / scoped |
| --- | ---: | ---: | ---: |
| 140² | 72 | 12,327,820 / 612 | 1,189,320 / 72 |
| 200² | 144 | 38,060,042 / 1,224 | 3,617,872 / 144 |

Nine biomes, same simulated time or same actual civil second, simulated/live synthetic snow, 140/200 square/circular crops, brightness/contrast/lift/harmony/swell/background inputs, same full raster and selected world/visual-motion fields. One/two civil boundary resamples were recorded; examples are not included in equal-frame counts. Independent voyage worlds, paused A-B-A raster and nested scope restoration also passed; actual control file change remains stable within active scope and is visible at next scope after existing one-second throttle. These are raw getter invocation counts, not actual disk reads or clock-call interception. Standard renderer formulas are identical; comparisons across a civil-second/control boundary intentionally differ from possible old partial-frame updates.

No claim of actual Pi speedup, ARMv6/Zero2 cadence, full SDL entrypoint, plugin host or hardware acceptance for THIS change. Those tests precede any installation. Current physical kiosk remains unchanged. Separate pacing proposal is excluded. At next authorized qualification: compile both exact baseline and candidate with same actual Pi configuration, verify actual display and matched raster/present stage timings, identical fixed-input output and control/pause/voyage behavior; restore original service using verified independent timer and trap.
