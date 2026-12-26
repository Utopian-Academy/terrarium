# Deep-water sun glitter continuity

Offshore sun glitter used a hash modulo the integer of the slope-dependent
density. As density crossed an integer boundary it selected an unrelated
pixel, even if the physical wave moved only a fraction of a cell. A shared
quarter-second epoch also reselected every glint simultaneously.

Reproduction in the actual shared `pixelviewCellColor` water branch:
a 200×200 world filled with depth-seven water, steady moderate wind,
constant simulation tick, no entities, clouds, overlays or offshore cast.
A meadow world populated with open water deliberately exercises the same
swell/glitter branch as the sea while excluding ships/creatures, so the
measurement is of illumination rather than a sprite crossing a pixel.

1,001 frames spaced by 1 ms, center-area samples at three-cell intervals:

| Metric | Before | After |
|---|---:|---:|
| Largest channel step | 103/255 | 18/255 |
| Steps >=25 levels | 2,003 | 0 |
| Channel transitions | 3,468,000 | 3,468,000 |
| Maximum green motion range | 92/255 | 91/255 |
| Bright green samples (>=145) | 3,139 | 2,048 |

The glints still sparkle on steep wave faces, but appear/disappear smoothly.
Each pixel has a deterministic staggered lifetime, faded in/out via smoothstep,
and a smooth probability gate from the wave slope, instead of unstable
modulo changes. A duty-cycle adjustment preserves expected mean glint
energy; the peak tint is unchanged. Fewer samples exceed the bright threshold
because the glints now pass through intermediate brightness instead of
switching instantly to full intensity.

The sea body's deliberately discrete palette, wave phase, shore geometry,
hydrology and ecosystem simulation are unchanged. No RNG draws, allocations,
additional neighborhood reads, presets or modulation/ABI changes.
Per-cell modulo is replaced by bounded arithmetic; the smooth gates are
evaluated only for candidate glints. The shared native visual regression
asserts continuity and a still-bright highlight range. Physical LED and DAW
validation remain separate.
