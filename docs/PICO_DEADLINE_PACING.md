# Pico deadline pacing — original proposal

**Current qualification (2026-12-27):** the exact combined pacing and
frame-input candidate passed native functional checks and a supervised
half-hour physical Pi Zero 2 W test. See
[combined qualification](PICO_OPTIMIZATION_ACCEPTANCE.md). The estimates
and pending gates below describe the original independent proposal, not
the later combined measured result.

Measured on original physical Pi Zero 2 W Rev 1.0 (Debian 13 aarch64,
140-pixel circular panel) using the same exact seed992/meadow/clock-daynight/
daily-season and control file settings, KMSDRM and instrumentation for both
installed old binary and published main a0738526. Eight measured windows
per binary, about 40s each. Both had 15.094ms intentional sleep per displayed
frame. Old 11.142Hz, raster 63.603ms/frame; main 15.271Hz and actual tick
rate 15.271/s, raster 38.939ms/frame, SDL_RenderPresent 2.330ms/frame,
other unclassified work 8.707ms. Physical scanout rate not measured. Service
restored (87s total); no throttling. Published main is already 37% faster
in this matched case, but unconditional sleep is a remaining cost.

Existing active Pico loop always slept 15ms after its work. It also
truncated 1000/tps to integral milliseconds (16ms for 60TPS). This proposal
uses the same SDL monotonic performance counter used by the visual clock
and a separate pacing helper with a ceiling period in counter ticks.
It advances the simulation once when due, anchored to actual time of that
tick; never loops over missed ticks or accumulates catch-up debt. A current
frame that overran its target interval yields for 1ms instead of sleeping
another 15ms. Underbudget frames sleep only the remaining budget, rounded
up and capped at 15ms (control and ambient polling unchanged in maximum
interval). Paused/calibration poll remains 40ms, manual step retains its
original code, automatic ticks not polled while paused. Rate changes use
the latest TPS against last actual tick, resume can produce only one tick.
The existing wall-clock voyage and animation clocks are untouched.

The intentional outcome is a change to elapsed wall-clock pacing toward
the requested TPS without changing the simulation model, state/RNG order
per tick, per-frame raster function, or MIDI engine. At identical world,
tick and visual time all renderer code is unchanged. Same real wall-clock
time can produce more simulation ticks and hence a different frame; old
timestamp-indexed comparisons cannot assert equality across this intentional
pacing change. Existing physical KMS timing numbers describe *published
main*, not this private change. A simple estimate at the measured workload
is approximately 19Hz if the removed delay dominates; not measured or a
guarantee. Raster remains the primary bottleneck; don't lower visual quality.

Dependency-free C++ fixture compiled using Windows MSVC /std:c++17 /W4 /O2:
underbudget/overrun, 1ms yield, idle40ms, live rate increase/decrease,
resume after pause, uint64 counter wrap and long uptime, bounded polling,
no catchup, never exceed target. PASS. Added CTest
terrarium-pico-pacing-check. Actual application native/SDL/control/voyage
and physical matched A/B gates were pending at the proposal stage;
they were subsequently tested on the combined candidate. See the
qualification above. No installation or public release was performed.

Repeat with native compiler:
```sh
c++ -std=c++17 -O2 -Isrc tools/terrarium_pico_pacing_check.cpp -o /tmp/pacing-check
/tmp/pacing-check
```
