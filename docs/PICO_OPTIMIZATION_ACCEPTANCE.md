# Pico optimization: combined qualification

Status as of 2026-12-27: software and bounded physical Pi Zero 2 W
qualification of the combined pacing and frame-input changes. This
document records evidence from the exact tested code, not a release notice.
No version bump, permanent installation or public release is implied.

## Scope and identity

Tested baseline source: a0738526493e4289f6f9ca5c6edb0f5d0f53b03f
(tree 165e0801358c33bb62bd07dbfe4d41147895896b).
Tested combined source: 22ad1cd304a0a2514627f3a3fe6d62d4055fd63d
(tree 6a5cfbdb012e42378c61d0928e332c83b95a82ed).
The documentation supplement does not change production or test files.
The exact ARM64 candidate binary SHA-256 was
fa9cc7ec6e8ad0aaa1ccc6740816f4a9c1861d0dd21e80ae25a4f1bf678aa275.

Deadline pacing sleeps only for the remaining interval and yields briefly
after an overrun; it never accumulates missed simulation ticks. Per-world
raster scopes sample the existing display, weather and calendar inputs
once, including separate outgoing and incoming voyage worlds. Existing
poll limits remain unchanged. This improves wall-clock cadence and frame
coherence, not simulation physics or visual quality. At fixed world,
tick and input/visual time, the pixel formulas and output are unchanged.
A newly due tick or coherent input/calendar transition at a different
wall-clock time can intentionally change a frame relative to old pacing.

No changes to musical modulation indices, patch schema, core simulation,
desktop/plugin render behavior, optional Nuance, experimental hydrology,
shoal depiction or the web remote are included.

## Physical check

Raspberry Pi Zero 2 W Rev 1.0, Debian 13 aarch64, real 140×140 circular
panel via SDL KMSDRM, seed 992, meadow, local clock day/night and daily
season, same controls and requested 60 TPS. Measurements count completed
SDL presentation calls and simulation ticks, not panel scanout.
The short matched comparison used the same settings and stage probe
across the original installed, prior main and combined binaries.

| Build or test | Completed presents/s | Raster ms/frame |
| --- | ---: | ---: |
| Original installed, short baseline | 11.142 | 63.603 |
| Prior main, short baseline | 15.271 | 38.939 |
| Combined candidate, short run | 31.414 | 19.673 |
| Combined candidate, extended run | 30.306 | 20.549 |

The extended supervised test measured 53,979 presentations and ticks
over 1781.112 seconds (29m41s), across 355 timing windows.
Window rates ranged 29.326–33.899/s; mean stage times were 20.549ms
raster, 1.136ms delay, 0.673ms SDL present, and 10.231ms unclassified
remainder. Mean process CPU was 96.662%. Across 174 health samples,
maximum temperature was 57.458°C and minimum available RAM was 195 MiB.
Thermal throttling remained zero. The successful bounded test is not a
60 FPS guarantee or proof of adequate headroom at every setting.

The independent watchdog and restore trap returned the system to the
original installed display service. Installed executable and configuration
hashes and all six control-file hashes were unchanged, the original
running executable matched its saved hash, and the existing web service
was active after restoration. No permanent candidate replacement or
web configuration change was performed.

## Software qualification

- Direct native C++ pacing regression passed: overrun/yield, rate changes,
  pause, no catch-up, counter wrap and long uptime.
- 72 full cropped frame comparisons (140²) and 144 (200²) were pixel-exact
  for matched inputs and time across all nine biomes, square/circular crops,
  weather, civil/simulated time, and brightness/lift settings. Independent
  voyage scopes, pause and next-frame control refresh passed. Civil-time
  boundary comparisons were retried for the same second, not silently
  treated as identical frames.
- The original full native SDL functional matrix passed at 140/200
  (including paused calibration/geometry, manual/reseed voyage and
  recovery). Fixed-time comparison logs held 63 ordinary 140-pixel,
  630 ordinary 200-pixel and 192 voyage frame hashes equal.
  The time-matched probes use a separate clock/delay shim solely for
  parity, not performance claims; raw actual control/geometry tests use
  unmodified scheduling and thresholds.
- Fresh isolated recheck compiled the exact source's pacing and both
  frame-input fixtures. Twelve restored native baseline/candidate
  smoke and control tests across meadow, ocean and sky passed; all
  archived binary and probe hashes matched. In non-Pico builds the
  preprocessed shared renderer is identical except blank whitespace.

## Limits and next gates

Physical testing above covers one Pi Zero 2 W (ARM64), one 140-pixel
panel, and the matched meadow settings. Original single-core ARMv6 Pi
Zero compatibility/performance, overnight and all-biome/marine physical
soaks, alternate panel sizes, live web-remote control roundtrip for this
candidate, and real DAW/plugin host acceptance are not established by
these tests. The existing web service's active status is not a web
roundtrip test. Further detail modes remain separate experimental work.
Full final desktop/plugin and cross-platform release qualification is
still required. Do not interpret the bounded result as hard-realtime
operation or a completed release.
