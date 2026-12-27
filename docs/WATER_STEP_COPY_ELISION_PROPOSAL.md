# Avoid the unnecessary stepWater deep copy

**Software-qualified change; physical hardware acceptance remains pending.**
The original proposal was based on published `fcf9ff6`, not the optional Nuance or asynchronous plugin branch.
Prior real async stage diagnostic found 50 of 53 editor-open CPU misses were
dominated by the broad `step()` stage (42 independently exceeded deadline),
27/31 closed misses dominated by step. Worst observed ocean open 36.154 ms,
36.077 ms in step. This is not evidence the copy itself caused the spike.
These observations motivated the change, not a claim that it alone caused
deadline misses. Other ordinary allocation/outlier costs remain. No hard-RT
guarantee or relaxed deadlines.

## Concrete source proof

`stepWater` currently starts `Water next = w.water` (vector of H independent
vectors of W bytes) and ends `w.water.swap(next)`. In between it repeatedly
updates and reads `next` sequentially. The sole old-grid read is
`wetFraction(w)` after the sea edge top-up of `next` — that top-up changes
only positive cells and therefore cannot change wet count, but computing
wetOver before the edit also explicitly preserves pre-flow semantics. Every
subsequent grid access is `next`; helpers `hasOpenSea`, `biomeWetTarget`,
`countNeighborsWater(next,...)`, `inBounds` read no hidden old water. No
reference into a water row escapes this function in the current sources.
`Water& next = w.water` preserves all per-cell/random operation order and
avoids copy, swap and deallocation, in a simulation-owned world. No new
scratch state, locking, API, model or RNG draws. Voyage calls step on each
world sequentially; plugins own independent mutable world state.

The old heap copy invokes H+1 ordinary allocation calls per tick
(113 at 200x112 and 201 at 200x200; payload 22,400 and 40,000 bytes excluding
row metadata), confirmed by the fixture below. Unlike `stepTerrain`,
which genuinely reads old terrain while writing next, water flow is already
in-place on its temporary grid. Do NOT change terrain behavior in this patch.

## Exact equivalence / allocation fixture

Use the same diagnostic fixture source from this proposal on both old and
new checkouts; it includes exact production `terrarium_core.cpp`, invokes
its actual `static stepWater`, holds one isolated world/context, counts
ordinary C++ operator-new/new[] calls only in that function, and records
per-step field and RNG value hashes (not memory padding). It covers all nine
biomes, both island flags, seeded/dry-no-springs/varied wet grids with forced
clear/rain/storm and wind strengths (54 cases x 12 steps). Compile once for
each world size and each version, outside latency-critical work:

```sh
for h in 112 200; do
  c++ -std=c++17 -O3 -DTERRA_W=200 -DTERRA_H=$h -IOLD/src \
    NEW/tools/terrarium_step_water_equivalence.cpp -o /tmp/water-old-$h
  c++ -std=c++17 -O3 -DTERRA_W=200 -DTERRA_H=$h -INEW/src \
    NEW/tools/terrarium_step_water_equivalence.cpp -o /tmp/water-new-$h
  /tmp/water-old-$h > /tmp/water-old-$h.log
  /tmp/water-new-$h --require-zero > /tmp/water-new-$h.log
  diff -u <(grep '^STATE ' /tmp/water-old-$h.log) \
          <(grep '^STATE ' /tmp/water-new-$h.log)
done
```

Expected: all state/RNG rows exactly equal, actual measured allocation count
reported and candidate ordinary C++ alloc zero; fail if changed. No speed
inference from counts alone. After that, run deterministic full-step raw
world/modulation/RNG traces, all existing native CTests, actual plugin MIDI
and renderer parity at both dimensions; actual Pico/desktop ordinary and
voyage traces exact. Only then repeat the earlier per-stage callback timing
on matched cases (same deadlines unchanged, alternating trials). If timing
remains red, report it rather than claiming real-time. Physical Pi and DAW
remain outside software qualification. No public changes or tags/releases.

## Follow-up native direct and full-step acceptance (software only)

Original core implementation exactly as proposed in 12dab2ff. Actual four
native water-only fixtures compiled against old/new core, both sizes; 648
states each, 1296 total all value/RNG trace rows exact. 200x112 old 73,224
ordinary C++ new/new[] calls requesting 16,257,024 bytes to zero; 200x200 old
130,248 calls requesting 29,030,400 bytes to zero. 113 and 201 calls per
water tick respectively. This is allocation payload/metadata tracking, not
a latency or memory RSS claim. Old aggregate raw water state/RNG digests
6b88ce74afced6ed and af7c0552f0238190 preserved; all tested non-water inputs
and water depth bounds asserted.

`tools/terrarium_water_full_step_check.cpp` extends proof to whole `step()`:
explicit value-based hashes of every current `World` field including agents,
clouds, visual motion, RNG and banner/tick; all instance core controls and
modulation history; actual music engine state, telemetry, MIDI params, ordered
MIDI note-on/off/CC events, and actual shared standard pixel renderer.
54 cases (all biome/island/wet-state combinations) × 24 ticks per size;
weather/wind forced deterministic, dynamic wind reversal at step 8, frozen
headless schedule at step 12 (no sim or music processing, unchanged phase and
frame across repeated render, then resume). All 2,592 step traces, 1,512
rendered frames and 108 freeze/pause scenarios exact. Plugin size digest
34d91c6705c652a5, MIDI223/129/11197 on/off/CC; Pico a6dcbd1a0e738bcf,
224/126/10995. Identical fixture/audio/patch objects linked against each
actual separately compiled core. No native DAW window or physical Pi.

Full comparator compile (same exact fixture and flags for OLD/NEW):
```
for h in 112 200; do
  for v in OLD NEW; do
    c++ -std=c++17 -O3 -DNDEBUG -DSDL_MAIN_HANDLED -DTERRA_W=200 -DTERRA_H=$h \
      -I$v/src NEW/tools/terrarium_water_full_step_check.cpp \
      $v/src/terrarium_core.cpp OLD/src/terrarium_audio.cpp OLD/src/terrarium_patch.cpp \
      -o /tmp/water-full-$v-$h
    HOME=$(mktemp -d) /tmp/water-full-$v-$h > /tmp/water-full-$v-$h.log
  done
  diff -u /tmp/water-full-OLD-$h.log /tmp/water-full-NEW-$h.log
done
```

## Final native qualification (Linux x86_64, software only)

The exact production and fixture sources in 0b005a1 were subsequently built
in Release mode with the pinned DPF framework. All ten existing CTests passed;
the actual dynamic CLAP, VST3 and LV2 ABI/state/suspend/multi-instance and
MIDI backpressure/rate-resume fixture logs matched the published baseline.
The actual exporter emitted 279 exact renderer frame hashes and nine exact
MIDI/parameter traces. All seven SDL entrypoint checks passed. At the
200-cell Pico size, 63 ordinary-control, 192 voyage and 137 paused-voyage
frame/title/key traces were exact; four forced presentation-failure cases
preserved 63 clean and 63 recovered frames per binary, with zero bad
presents and frozen visual phase. These results use software rendering,
not a physical panel or plugin editor hosted in a DAW.

Two independent alternating matched 88-case callback profile pairs on the
actual pinned DPF exporter compared the original synchronous renderer and
the water-copy change: 176 paired scenarios, 5,952 paired measured ticks,
48/96 kHz and block sizes from 64 to 1,024 samples. All measured MIDI hashes,
counts, tick and frame schedules matched. Observed whole-step CPU deadline
misses fell from 87 to 44, but whole-callback CPU misses increased from
2,308 to 2,348 across the paired runs. At 48 kHz editor closed, whole-callback
CPU misses were 50 to 37; editor open 2,156 to 2,214. The synchronous
renderer remained the dominant editor-open cost. The worst measured
candidate step was 15.05 ms (inside that case's 21.33 ms budget); other
deadline misses and tail variability remain. This diagnostic does not
establish a reliable timing improvement for the entire engine, hard
real-time safety, or performance on an ARM device. Existing deadline
thresholds were unchanged. The optional asynchronous renderer and Nuance
detail are not included here.

Physical Pi Zero/Zero 2 performance and display acceptance, physical DAW
editor acceptance, and the separate on-device web remote are not verified.
The existing plugin framework's legal short-read state limitation is
unchanged. No release or version change is part of this patch.
