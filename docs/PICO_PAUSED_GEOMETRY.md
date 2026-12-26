# Live panel geometry while paused

Previously normal Pico stopped polling panel geometry while paused, and only
calibration responded to a window-expose event. A live geometry edit (or
exposure after display change) could leave a stale frame. The application now
checks the cached geometry while paused, invalidates presentation on an
actual edit/exposure, and uses the stored animation time for presentation-only
redraws. This does not step ecology or advance wave/cloud/dissolve phases.
Normal unchanged frames retain their original timing and pixels. No extra
per-cell work runs unless a presentation event actually requires redraw.

Actual native Linux SDL software-renderer test: deterministic virtual clock,
200x200 world, 140-cell crop, seed 992, 10 requested tps. Pause at 300 ms, edit
geometry to 128 @3,5 at 1100 ms, restore 140 @0,0 at 2700 ms, expose at 4300 ms.
Baseline only presents its two initial frames, ignores both edits and expose.
Candidate presents precisely three additional frames (edit, restore, expose),
retains tick 1, and both final full-frame hashes exactly match the last
pre-pause frame. This holds on meadow, sky, ocean, windowed/fullscreen.

A second test pauses in-flight sky→tropical voyage at 67.5s. Baseline 45
frames then ignores geometry. Candidate matching 45 frames, edits at 75.5s,
restores at 91.5s and re-exposes at 103.5s; restoration/expose both exactly
match hash `7a4fa9e10df5b3e5` at 66s, holding tick 44 and remaining in sky.
Uninterrupted original voyage: 192 identical framebuffer hashes. Ordinary
play/pause/step/reseed/biome/quit: 63 identical hashes and title traces.

Reproduce with `tools/run_pico_paused_geometry_compare.sh OLD NEW` against
matching native builds, preserving test baselines. No physical Pi/panel or
real GPU backend tested. No shared simulation, preset or plugin changes.
