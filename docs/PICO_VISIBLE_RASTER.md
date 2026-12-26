# Shade the visible Pico panel, not the hidden world

The desktop/physical LED panel's crop may be smaller than the simulation
world, and a disc exposes only its inscribed circle. Previously Pico shaded
all 40,000 cells of a 200×200 world every frame, regardless of crop and
round mask. On the same actual deterministic-clock SDL play probe, moving
from a 200-cell round panel to a 140-cell round panel gave nearly equal
process CPU medians before the fix (meadow .4486/.4477s, sky .5195/.5055s,
ocean .5491/.5314s per 21 frames).

The candidate computes conservative per-row raster spans from the exact
existing crop and circle radius. A 140-cell disc contains 15,380 visible
cells; the conservative padded spans shade 15,628, versus 40,000 before.
The full underlying world still simulates. Both worlds in a voyage retain
separate frame passes (so the sky/sea cache is not alternated per pixel),
and the original exact radial mask remains authoritative at the rim.
Omitted texture bytes are black; no resampling, camera/geography, timing,
noise, RNG, physics, presets or plugin change.

Actual Pico Release process CPU comparing identical 21-frame control
traces, median three alternating runs each, 140 round panel:

| Biome | Before (seconds) | After (seconds) | Reduction |
|---|---:|---:|---:|
| Meadow | .5355 | .2540 | 52.6% |
| Sky | .6352 | .2743 | 56.8% |
| Ocean | .6602 | .2687 | 59.3% |

Full-disc 200-cell short control run measurements were noisy. A focused
steady-sky 72-frame run with 1 Hz simulation, no reseeds, three alternating
pairs gave median 2.0127→1.7128 seconds (14.9% less) on 200-cell circle
and 1.9714→.9780 seconds (50.4% less) for 140-cell circle. These are
process CPU measurements on a cloud host, not physical Pi deadlines.

Output verification: 630 complete framebuffer/control comparisons across
full/cropped round, odd crop, square crop and fullscreen offsets, all
exact hashes; 192 additional exact frame comparisons covering actual
two-world voyage start/completion across three panel geometries. Steady
sky 6 paired runs ×72 exact frame hashes. The previous idle calibration
still presents exactly two hash-identical initial/edited frames in both
windowed and fullscreen, and three real-time cropped SDL playback smokes
passed. Physical LED hardware remains to be tested.

Repeat with actual baseline and candidate binaries:
`tools/run_pico_visible_raster_compare.sh BASE_PICO CANDIDATE_PICO`.
Linux dummy/software SDL; probes inject deterministic clock/controls solely
for reproducibility. No physical display certification is implied.
