# Static Pico calibration must not render the ecosystem

The hardware alignment target (`terrarium-pico --calibrate`) was static but
still seeded, ticked and shaded every cell of the hidden world. The real SDL
software renderer in an isolated HOME reproduced the inefficiency during an
actual live panel edit from `140 0 0` to `128 3 5` after 0.6 seconds, with
a graceful quit after 2.3 seconds.

Two runs per mode on the same native Release build configuration (200×200
logical world, 2× output, seed 992, 60 requested TPS):

| Mode | Baseline presents/uploads | Candidate | Mean process CPU baseline → candidate |
|---|---|---|---|
| Windowed | 57, 46 | 2, 2 | 1.596 → .031 seconds |
| Fullscreen | 49, 49 | 2, 2 | 1.652 → .066 seconds |

Both modes have exactly two distinct frames. Full framebuffer FNV-64 hashes
for initial and edited alignment geometry match baseline and candidate
exactly in every run, including fullscreen crop and offsets. Calibration
still checks live panel parameters; world simulation, reseeds and shading
are dormant until ordinary playback. Window exposure/resize requests redraw,
texture lock failures stay dirty, and quit controls remain active.

Ordinary play regression exercised actual SDL rendering on meadow, sky and
ocean, six injected controls (pause, single step, resume, biome, reseed,
quit) and deterministic virtual clock; all 63 complete framebuffer hashes,
titles, timing and key traces were identical baseline/candidate. Additional
real-time native SDL smoke (three biomes) produced changing frames and clean
quit. No core, physics, plugin or preset changes.

## Repeat
Build baseline and candidate native Pico Release binaries, and run the
Linux-only `tools/run_pico_calibration_compare.sh BASE_PICO CANDIDATE_PICO`.
It uses isolated HOME and dummy/software SDL with full framebuffer readback.
The play comparison injects a virtual clock solely for deterministic
comparison. CPU measurements are host process measurements, not Pi hardware
benchmarks; no physical LED alignment or hardware RT certification is claimed.
