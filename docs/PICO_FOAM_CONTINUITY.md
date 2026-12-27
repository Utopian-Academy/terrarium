# Breaking crests and spindrift: millisecond continuity

Independent reproduction on c8ab2f6: a fixed, flat open-water shelf
in the actual shared pixel renderer, six depths (1,2,3,4,5,7), 648 cells,
sampled at 1 ms for eight seconds. No ecological ticks, camera motion,
weather evolution or creatures confound the measurement.

Old depth-3 max channel jump 149/255 (RGB 236,247,246 -> 87,210,232;
x71 y92 @7.895s), depth-4 133/255 (78,199,223 -> 211,239,242;
x113 y126 @2.173s). At both, actual surf phase changed continuously,
but threshold rank flipped across a live crest (59 vs threshold60→59,
57 vs threshold57→58). Smooth the existing deterministic rank crossing
rather than dimming the crest. Full shoaling surf (depth1/2) remains
unconditionally breaking with exactly the same render. The fade is
symmetric around the original rank+1 threshold, retaining coverage and
existing lifetime. No new allocation, ecology, RNG or new clock.

With only that change depth3 became 22/255; depth4 retained a separate
60-level spindrift cliff (surf .55062→.54875 in 1ms). Existing spray
now eases across .52–.58 and at its lifetime ends, staggered by stable
per-cell phase. Compensate the ~88% duty envelope in density (1/79 vs
1/90), retain old peak coefficients 55/60/62 and use the existing
integrated double-precision water clock.

Final actual shelf comparisons, 15,553,944 pixel samples:
- Seed992 initial depth3/4 149/133 -> 22/22; seed55 156/132 ->22/22;
  49.7-day visual age seed992 134/151 ->22/22.
- Every depth <=22 across the full three timelines; palette banding itself
  steps ~20. Depth1 and depth2 complete RGB sequence digests exact.
- Mean green drift per depth <=0.0281/255. Depth3 peak green **249**, depth4 249–255 after change; formerly 255 at depth4.
  Bright sample counts for the original affected depth3/4 remain exactly
  72,552 and 34,025. The sparse deeper spray can appear in different
  cells/times; its mean energy and peak coefficients are preserved,
  not an assertion every changed pixel is identical.
- Shelf fixture CPU on x86_64 (5.18M samples/run) old/new
  2.05/2.19, 2.66/2.55, 2.61/2.38s; noisy, no hardware speed claim.

Existing real renderer motion check green: river maximum step2,
open-water glitter max18, cloud field maximum sample18, continuous
wind reversal and wrap. Desktop glyph/calendar/biome elegance green,
B-key cloud sample jump0 and max density1. Actual software SDL Pico
entrypoint keeps same timestamps, sky/meadow 29/29 identical, ocean
22/29 changed. The short tropical island crop (29 frames) contained
no affected stochastic spray/break sample; larger/longer diagnostic
expanded 200-cell/115-frame native trace: seed992 34/115 and seed55
97/115 changed; all timestamps identical. Physical Pi, GPU panel scanout and visual editor/
DAW acceptance remain untested.

A new CTest fixed-200 shelf gates max step <=25 (allow tiny platform
rounding over observed22), peak green >=235, full motion range and
bright coverage for depth3/4. It rejects the exact old source.

```sh
cmake -S . -B build-foam -DTERRARIUM_BUILD_PLUGIN=OFF \
 -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build-foam --target terrarium-foam-continuity-check
ctest --test-dir build-foam -R terrarium-foam-continuity-check --output-on-failure
# For slow platforms, compile OLD/NEW identical 200x200 fixtures and run:
python3 tools/terrarium_foam_continuity_compare.py OLD NEW /tmp/foam-evidence
```
This is an independently reproduced and qualified defect in the current
source, not a claim to have recovered an inaccessible Codex patch.
