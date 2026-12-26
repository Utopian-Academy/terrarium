# Cloud weather: density relaxation and drift inertia

## Observed
The 23-tick simulation blur is intentionally a coarse periodic state update.
The old renderer sampled the raw field directly, causing the *whole* cloud
sheet to change abruptly even in calm weather. On seed 992 at 200×200, we
compared the actual shared desktop/Pico cloud sampler every four cells and
aligned periodic offsets across consecutive samples to isolate morphology:

| Sim tick | Old mean change (0–255) | New mean change |
|---|---:|---:|
| 0 | 15.640 | 4.080 |
| 23 | 3.470 | 1.084 |
| 46 | 1.706 | 0.703 |
| 69 | 1.101 | 0.622 |
| 92 | 1.017 | 0.597 |

Single-sample maximum over that run fell from 71 to 18. The changes are
spread across animation ticks rather than vanishing; natural cloud texture
continues to evolve. Ground-cloud velocity also previously changed
instantaneously at a wind reversal.

## Implementation
The original cloud field, density mutations, offsets, weather state,
wind, RNG consumption and music-facing values remain intact. The shared
cloud sampler now sees a separate coarse image and periodic phase. At
seed time these are exact copies. Each simulation tick relaxes the display
bytes one quarter of the remaining distance toward the current cloud
field (rounding toward the target to guarantee convergence), and relaxes
display velocity a quarter toward the new wind. A calm period gradually
dissipates drift; a reversal first decelerates through zero. This mirrors
the physical intuition of a moving cloud sheet rather than switching
instantaneously between unrelated velocities.

There are 5,184 extra bytes per seeded world and a bounded linear update
at simulation tick rate. No new per-pixel neighborhood, noise or RNG work;
no new allocation during the tick, patch field, mod source, or external
plugin parameter. Preview surfaces only read the state. Pause and rendering
cadence cannot accidentally accelerate it. Weather uses the unchanged
raw grid, not the cosmetically lagged one.

## Regression
The shared native visual-motion check exercises actual sampled morphology,
convergence when the target is stationary, gradual reversal and periodic
presentation seams. Existing B-key, seasonal and integration tests remain
applicable. This does not claim physical Pi/DAW or live forecast acceptance.
