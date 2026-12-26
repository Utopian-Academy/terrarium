# River highlight continuity

On PR8, a binary whitewater threshold in the shared pixel renderer added
(50,55,50) RGB levels whenever a river ripple crossed 0.92. This creates an
instantaneous bright flash even when the world, weather, camera, time-of-day,
wind and water surface geometry are stationary.

Reproduced in the actual `pixelviewCellColor` path with a winding three-cell
river cut into a constant one-height-unit-per-cell slope, fixed simulation
tick, no sprites/overlays/cloud shading, 1,200 frames at 1 ms intervals, 200×200:

| Metric | Before | After |
|---|---:|---:|
| Largest channel step | 55/255 | 2/255 |
| Channel steps >=20 | 1,668 | 0 |
| Channel samples compared | 1,942,380 | 1,942,380 |

The peak whitewater tint is preserved, but ramps in and out smoothly along
the existing ripple crest. A short smoothstep transition only executes when
a river ripple approaches the crest. No change to river classification,
direction/phase, hydrology, ecology, RNG, mod sources, presets or plugin
parameters. Existing ocean/lagoon and desktop glyph appearance are untouched.

The shared visual-motion regression renders this actual river fixture,
checks that no single millisecond step exceeds three RGB levels, and checks
that highlights retain at least 40 levels of motion range rather than merely
being removed. Physical display and DAW acceptance remain separate.
