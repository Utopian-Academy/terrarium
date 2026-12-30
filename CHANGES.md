# Terrarium changes

## Unreleased — clouds that keep their course, and the Studio page

In the sky world the whole cloud picture turned whenever the wind changed
heading, fastest at the edges. Clouds now drift with the wind and keep their
shape, storms still hurry them, and the faint wind streaks fade over to a new
heading. Diver found the turning and made the first fix. The simulation, its
music and the other eight worlds are unchanged to the last pixel. A Raspberry
Pi run is still to come. CTest `terrarium-sky-drift` holds this.

The Living World Studio, one offline page with 44 instruments, eight drum kits,
a cell-by-cell explorer and WAV export, is in [`studio/`](studio/README.md).
A muted part no longer whispers its first note into an exported WAV.

## Unreleased — saved plugin settings come back right

A DAW may read a saved project in pieces. Installer Preview 1's CLAP and VST3
could then open with some or all settings wrong, on Linux, Windows and macOS.
Every setting now returns whatever the DAW does, and projects saved by Preview
1 open correctly. A project that is cut short is refused, not half opened.
See [host state](docs/HOST_STATE_ACCEPTANCE.md).

The Mac installer now waits for macOS to notice the Audio Unit before Apple's
check; before, it stopped with "validation failed" after installing everything.
The Linux downloads run on Ubuntu 22.04 and Debian 12 as well as newer systems.
The Windows apps are built with the rest and need no other download.
The app builds on macOS with Homebrew's SDL2. The package installers live in
`packaging/`, and every push builds and tests them on all three systems.

## Unreleased — Pico pacing and frame-coherent render inputs

Avoid unnecessary post-frame sleep and redundant per-cell reads of display,
weather and calendar inputs. The renderer retains its existing pixel formulas
and the simulation advances once per due tick, without catch-up bursts.
A matched 140-pixel circular-panel test on Raspberry Pi Zero 2 W sustained
30.306 completed presents/s over 29m41s measured, with no thermal throttling;
the earlier installed build was restored and unchanged. This is measured
application cadence, not the panel's scanout rate or a general 60 FPS guarantee.
See [combined qualification and remaining limits](docs/PICO_OPTIMIZATION_ACCEPTANCE.md).

## Unreleased — independent plugin instruments and host reliability

Validate automation at simulation boundaries, isolate instrument and editor
state, preserve suspended sample phase, recover MIDI after host output
refusal. See [host state](docs/HOST_STATE_ACCEPTANCE.md) and
[MIDI backpressure](docs/MIDI_HOST_BACKPRESSURE.md). Default split LV2 ABI
unchanged; optional direct LV2 editor and framework variant not included.

## Unreleased — patch, MIDI and editor reliability

Atomic v1 patch saves and invalid-field rejection, clock-reset MIDI gate repair,
all nine distinct biome telemetry values and a nonblocking editor frame bridge.
See [tests and remaining host limits](docs/PLUGIN_HARDENING.md).

## Unreleased — paused Pico geometry presentation

Live geometry and window exposure repaint the last displayed phase even
while paused. See [actual SDL regression](docs/PICO_PAUSED_GEOMETRY.md).

## Unreleased — desktop ripple expiry

Invalidate a cached distorted frame once the final click ripple expires, even
when paused. See [actual SDL regression](docs/DESKTOP_RIPPLE_CACHE.md).

## Unreleased — deliberate Pico voyage selection

Manual reseed and biome controls cancel a stale in-flight voyage, then
restart its automatic interval. See [actual SDL regression](docs/PICO_VOYAGE_MANUAL_SELECTION.md).

## Unreleased — paused voyage continuity

Keep Pico voyage dissolve at the last displayed phase during pauses and
single-steps instead of jumping to the destination after elapsed wall time.
See [actual phase regression](docs/PICO_VOYAGE_PAUSE_CONTINUITY.md).

## Unreleased — visible Pico raster

Shade only the panel crop and conservative disc spans, retaining full world
simulation and exact circle-rim pixels. See [measured comparison](docs/PICO_VISIBLE_RASTER.md).

## Unreleased — idle Pico calibration

The hardware alignment target redraws only on effective geometry/expose
changes instead of rendering the hidden ecosystem. Live panel edits remain
responsive. See [actual SDL comparison](docs/PICO_CALIBRATION_IDLE.md).

## Unreleased — natural deep-water sun glitter

Stagger and fade slope-responsive sun glints instead of reselection flashes.
See [measured continuity](docs/OCEAN_GLITTER_CONTINUITY.md).

## Unreleased — flowing river highlights

Ease river whitewater glints along the existing ripple crest instead of
flashing the full highlight in one frame. See [measured continuity](docs/RIVER_HIGHLIGHT_CONTINUITY.md).

## Unreleased — natural cloud weather

Relax the coarse cloud image toward its evolving density and ease ground
cloud drift through wind reversals, preserving ecological weather and MIDI.
See [measured continuity and scope](docs/CLOUD_WEATHER_ELEGANCE.md).

## Unreleased — seamless biome cloud morphs

The B key preserves advective cloud coordinates and texture, retargets opacity
and density smoothly in simulation time, and no longer modifies the RNG on keypress.
See [reproduction, bounds and entrypoint tests](docs/BIOME_CLOUD_CONTINUITY.md).

## Unreleased — gentle seasonal light and flora

Smooth foliage, ice, day/night and desktop seasonal light at calendar edges;
local-midnight alignment, stable world-cell flora colors and soft coherent
wind highlights. See [reproductions and tests](docs/NATURAL_TRANSITIONS.md).

## Unreleased — continuous waves and cloud motion

Fixed the abrupt global wave/cloud position jump on wind reversals, with
per-world motion integration and a continuous shared cloud seam. See
[reproduction, measured results and acceptance](docs/VISUAL_CONTINUITY.md).

## 2026-08-05 — a kinder palette, a sky to fly through, and softer crossings

### The rivers were running whitewater (bug)
Every inland channel was rendering as flat grey standing surf. The surf
system decides how much a wave is shoaling by counting land in a 5x5 box —
but a river two cells wide has ~20 land cells in that box, so `shore` pinned
to 1.0, `shoal` to 0.9, and `breaking` (which triggers at shoal > 0.55) was
**permanently true**. Whole rivers were being drawn as a wave in the act of
breaking, forever. Narrow water now takes the flowing-ripple path whatever
the height gradient says, and the shore ramp starts where a beach actually
is (2..13 of 24 neighbours, not 6). Pale flat water in a tropical frame:
239 cells down to 35.

### Palette: less abrasive, more lovely
- **A harmony grade over the whole frame**, applied last so nothing has to
  know about it: a soft chroma ceiling that only bites on the loudest cells
  (a flat saturation multiply drags the quiet 80% down with the loud 20% and
  reads as a faded photograph), shadows-cool/highlights-warm split tone, and
  a black lift — colour hard against true black is what makes an edge buzz.
  Live knob at `~/.terrarium-harmony`, 0..1, same polling idiom as
  `swell`/`brightness`, because how much is a matter of taste and taste is
  judged on the panel. **Water is exempt from the ceiling**: that ramp was
  built as one deliberate navy→turquoise scale, and grading it was what
  turned the shallows into grey sheets.
- **Autumn was a coat of brown paint.** +14 red / -6 green on the terrain
  stacked on top of the canopy turn and took the whole world to chocolate —
  and on alpine's blue-grey scree the two together came out lilac. It is a
  warm light over the ground now, and **grass turns too** (tawny, like a
  hayfield in October, not gold like a maple), because in a meadow the trees
  are far too sparse to carry a season alone.
- **Snow drifts instead of dithering.** A per-cell coin flip against a
  coverage fraction is white noise, and white noise at 1px/cell is
  indistinguishable from a failing panel — it was the loudest thing in a
  winter frame. Snow now banks against a smooth depth field, and takes a
  blue shade in its hollows.
- **Alpine** stops going periwinkle, **desert** and **tropical reef water**
  keep some blue rather than clashing at full chroma, and **accents**
  (flowers, mushrooms, coral) keep their chosen hue but take a fifth of the
  biome grade — an ungraded full-chroma cell alone on a field of sand reads
  as a stuck pixel, not a flower.
- **The tropical floor pools its shade.** Bare loam was the second most
  common thing in a tropical frame (670 cells in 12100) and all of it sat
  near luminance 45 with reef water at 130 beside it, which is why the world
  looked like it had holes punched in it. The dark is worth keeping — it now
  runs from sunlit leaf litter to deep shade across a smooth field, so the
  gloom gathers into patches you read as depth.

### Two parsers that silently lied
`--biome sky` ran a MEADOW. Both pico and the standalone matched biome names
with a hand-written if-chain that fell through to the default for anything
it did not list, so a new biome parsed as meadow without a word of
complaint — and the kiosk showed rivers, plants and flowers in what it
cheerfully reported as the "sky". Both now match against `biomeName()`, so
the parser cannot drift from the enum, and pico *exits* on an unknown name:
a typo you cannot see on a wall-mounted panel is worse than a hard failure.
`tools/terrarium_contact --selftest` covers the round-trip.

### Nothing in the sky may wink out
Two flyers vanished in mid-air rather than leaving. The UFO's waypoints were
all interior, so when its dwell elapsed it simply stopped existing wherever
it was hovering; it now arrives from off-panel and darts off-panel to go,
dragging a speed-dependent streak so a fast leg reads as travel rather than
a teleport. The balloons squashed their heading toward the horizontal
(`sin(a) * 0.45`) but never renormalised it, so a near-vertical heading
covered less than half the intended distance and began and ended its
crossing inside the disc. Both are now covered by a self-test that walks
4000 seconds and asserts every flyer is outside the visible disc on the
first and last frame of every crossing.

### The sky biome
A ninth biome, and the only one you look UP at. No ground: `height` carries
cloud body instead of altitude and the renderer supplies the whole picture —
a radial zenith→horizon ramp that takes the same daylight as everywhere else
(golden hour, deep blue night, stars), and **three cloud decks at different
scales drifting at different speeds**, because the parallax between them is
the entire illusion of depth. Clouds are shaded by resampling the field
sunward, so they have tops and undersides rather than being white blobs.
Crossing them: hot air balloons (gored envelopes, six liveries, basket and
rigging), airliners with contrails that widen and fray behind them and nav
lights at night, wheeling birds, and — one epoch in three, every four
minutes or so — a unicorn, cantering, with a rainbow tail and a trail of
sparks. Sizes and speeds differ by altitude, which is the only depth cue
available when there is no ground to judge against. It has its own musical
identity too (highest register, longest phrases, open fourths, mostly rests)
and it is a stop on the voyage.

### Voyage crossings dissolve
`--drift` used to slide the new world in from the right, which put a hard
vertical seam — the one straight line in a world that has none — travelling
across the disc at constant speed. Both worlds now render in place and a
soft threshold sweeps a noise field, so the boundary is a ragged front that
fingers and pools like weather coming in. Each cell still crosses exactly
once.

### Mod matrix: MOD_N 68 -> 70
Appended (never inserted — saved patches address slots by index):
`sky_traffic` and `sky_wonder`. The sky was musically inert: it read the
floor on all ten of the city/ocean/alien identity sources, so nothing about
it modulated anything. Traffic is computed from the **shared clock in core**,
not from the renderer — the flyer schedules moved into `skyFlyerUp` and the
renderer now calls the same function for its geometry, so the music and the
picture cannot disagree about what is up there, and the source stays true in
the plugin with no editor open. Verified with `tools/terrarium_modcheck`:
57/70 sources now vary by biome, sky_traffic 0.761 / sky_wonder 1.000 in SKY
and at the floor everywhere else. SKY also has a musical identity in all
seven biome switches (highest register, longest and sparsest phrases, open
fourths, mostly rests).

### tools/terrarium_contact.cpp
A headless contact sheet: renders any set of biomes x seasons to a BMP with
no window, no panel and no Pi. Colour work cannot be done by reading
arithmetic, and every finding above came out of it — `--dark` and `--grey`
report which terrain glyph is responsible for a bad patch, which is how the
tropical "holes" turned out to be bare loam and the grey rivers turned out
to be permanent surf.

## 2026-07-22 — plugin UI: see the vat (+ Windows build)

- **The plugin shows the environment now.** A resizable editor window renders
  the living world 1px-per-cell (the pico renderer, factored into a shared
  `terrarium_pixelview.hpp`) — nearest-neighbour scaled, cloud shadows,
  day/night, wildflower colors and all. The DSP renders the frame after each
  sim tick, only while an editor is open; the UI just uploads a texture, so
  tps stays the repaint rate. Works in VST3 and CLAP (single-binary formats);
  LV2 splits UI and DSP into separate modules and stays dark for now.
- Whole repo now builds on Windows/MSVC (standalone, pico, and all three
  plugin formats): `NOMINMAX` + legacy `near`/`far` macro undefs, `_mkdir`
  include, SDL2 via CMake config package instead of pkg-config, and
  `SDL_MAIN_HANDLED` for pico.

## 2026-07-18 — nature-vivid color pass (standalone, plugin, pico)

Ported from Deckboy's embedded terrarium (the owner: scenes read faded/pastel,
pinks read Lisa Frank — should be vibrant and life-evoking, and read as
*nature*):

- **Flowers** draw from wildflower tones instead of bubblegum: meadow gets
  poppy/marigold/orchid/thistle/white/cornflower; tropical trades hot pink
  for hibiscus red; wetland's pale lavenders deepen to iris and marsh-orchid
  violets. Alpine keeps its edelweiss whites.
- **Mushrooms** are forest-floor caps (cream, tan, fly-agaric red) instead of
  candy pink / lilac / baby blue.
- **Vivid pass pushes harder**: `VIVID_SAT` 1.18 → 1.32, `VIVID_VAL`
  1.08 → 1.10.
- **Pico** (1 px/cell): flowers were two flat pinks; now a per-cell hash
  picks from five wildflower colors, and mushrooms rotate cream/tan/red-cap.

Standalone and the DPF plugin share `terrarium_visuals.cpp`, so both get the
palette; pico's inline palette updated to match.

## 2026-07-16 (night) — patch persistence + Terrarium as a plugin

### Patch persistence
- New SDL-free module `src/terrarium_patch.{hpp,cpp}`: saves/loads the whole
  sonic patch — all 12 mod-matrix slots (src/dest/amt/smooth/enabled/cc),
  chaos weights, voice settings (program/range/transpose/velMul/manual flag),
  mixer faders+mutes, root key and scale — to
  `~/.config/terrarium/patch.txt` (override with `--patch <file>`).
- Autoloads at startup; autosaves 1.5s after any edit (crash-safe) and on
  quit. Round-trip covered by a test harness (all fields verified).
- Telemetry helpers (makeDefaultMidiParams/collectTelemetry/
  updateTelemetryParams/refreshMidiParamValues) moved from app.cpp into the
  patch module so plugin builds can link them without SDL.
- `MidiSink` abstraction: `g_midiMirror` is now an interface; the ALSA
  `MidiOut` implements it for the standalone, the plugin queues into the
  host. Removed the vestigial SDL include from `terrarium_core.hpp` — the
  whole engine (core+audio+patch) now compiles with no SDL at all.

### Plugin (CLAP / VST3 / LV2, via DPF)
- `plugin/TerrariumPlugin.cpp` + DPF checkout in `plugin/dpf` (gitignored;
  clone with `git clone --depth 1 https://github.com/DISTRHO/DPF.git
  plugin/dpf`). Built by default when present
  (`TERRARIUM_BUILD_PLUGIN=ON`); artifacts land in
  `build/bin/terrarium-vat.{clap,vst3,lv2}`.
- MIDI-generator plugin: runs the full ecosystem sim on a sample clock
  inside the host and emits the same notes + CC streams (melody/harmony/
  bass/drums + mod-matrix `MIDI CC` slots) into the host graph — route to
  Serum etc. on another track. Silent audio outs.
- 12 host-automatable parameters: sim speed, biome (reseeds), the 7 chaos
  weights, root key, scale, and a Reseed trigger.
- **Shares the standalone's patch file** — design the matrix in the app,
  perform with the plugin.
- Verified with a minimal CLAP host (dlopen + process loop): 20s of audio
  time produced 11 note-ons with 11 matching note-offs and 726 CCs.
- Known limitation: engine state is global — run one instance per host
  process for now. Also requires `LANGUAGES C CXX` in CMake (DPF has C
  sources; missing C caused "internal CMake variable" errors).

## 2026-07-16 (evening) — external MIDI: play any synth/VST with the vat

Goal: point Terrarium at an external instrument (e.g. Serum in a VST host)
and let the ecosystem play it and take over its parameters.

- **Real ALSA sequencer MIDI output** (`MidiOut`, guarded by
  `TERRARIUM_HAS_ALSA`, auto-detected in CMake). Creates client "Terrarium"
  with port "Terrarium MIDI OUT" — visible in aconnect/qjackctl/PipeWire and
  routable to any host or soft-synth. Enable with the `O` key or the new
  `--midi` flag.
- **Full mirroring**: every note on/off and CC the engine generates
  (melody ch0, harmony ch1, bass ch2, drums ch9, CC7/10/11/74/65/5 lines)
  is mirrored out the port via `g_midiMirror` inside `SynthOut`.
- **Synthless MIDI mode**: the note/CC engine now runs when only MIDI is
  enabled (`audioActive()`), so Terrarium can drive an external instrument
  with FluidSynth completely off (verified: notes + CC captured by aseqdump
  with no soundfont loaded).
- **Mod matrix → any external knob**: new `MIDI CC` destination with a
  per-slot CC number (5th MODMAP field, LEFT/RIGHT to reach it). Any of the
  50 ecosystem signals can drive any MIDI-learnable parameter. Verified
  end-to-end: water level drove CC74 through a real ALSA port (254 events,
  value tracking the wetland filling).
- Muted voices no longer leak velocity-1 ghost notes to external MIDI.
- MIDI clock (`C` key) and start/stop already existed and now actually emit.

Serum workflow: run `./build/terrarium --midi`, connect "Terrarium MIDI OUT"
to your host's MIDI input (PipeWire/qjackctl/aconnect), put Serum on that
track, then MIDI-learn Serum knobs from MODMAP slots set to `MIDI CC<n>`.
Mod-matrix slots are still session-only (not saved) — persistence is the
next obvious piece.

## 2026-07-16 (later) — clean UI hide + mod matrix takeover

- **UI can now fully disappear**: hiding the menu (`M`, or the new universal
  `F1` which works even on the MIXER page where M = mute) also collapses the
  bottom HUD strip — the world fills the whole window. `computeLayout()`
  takes a `showHud` flag; layout recomputes on toggle/resize/fullscreen.
- **Mod matrix has authority over its destinations** (verified end-to-end):
  - Animated automation no longer overwrites CC10 pan when an enabled slot
    targets Pan (`modMapControls()` helper in core.hpp).
  - When a slot targets CC11, the matrix takes over expression outright
    instead of only attenuating the automation value.
- **Data flow verified** by headless harness (wetland, 1800 ticks): water
  level drove CC11 across 0.12–1.00, wind drove pan 0.11–0.90, stress drove
  V0 portamento; disabling slots returned targets to neutral (1.0/0.5/0.0).
  MODMAP editing keys (UP/DOWN/LEFT/RIGHT/+/−/E) were fixed yesterday.

## 2026-07-16 — renderer cache + remaining audit smells

Note: the src/ tree's fork from the Feb 23 baseline (not remix 0.70.05) was
**intentional** — the owner was unhappy with the late remix versions. The remix
monoliths stay as reference; do not port their ecosystem unless asked.

- **World render cache**: the world pass (~2 SDL calls x 22400 cells) now
  renders into a target texture and is redrawn only when the tick, camera,
  or zoom changes or ripples are animating; quiet frames just blit it.
  Renderer is created with `SDL_RENDERER_TARGETTEXTURE`; falls back to the
  direct path if targets are unsupported. ~61% → ~48% of a core under the
  software renderer; bigger win on accelerated displays.
- **INSPECT selection survives deaths**: the inspected agent is re-found by
  id after the cull pass (indices shift on erase).
- **Channel-0 program unified**: auto instrument changes now write
  `g_voice[0].program` (single sender via the per-voice cache) and are
  skipped once V0's program has been set manually.
- **Agent motion history keyed by id** in `computeViewAudioMetrics` —
  index-keyed history attributed one agent's motion to another after deaths.
- **Species sprite colors**: the 8 abstract species (glyphs 0x80+) each get
  a distinct color instead of falling through to plain white.

## 2026-07-15 — audit fixes, perf pass, terrarium-pico

Full audit of the modular `src/` tree (see `docs/AUDIT_2026-07-15.md`).

### Fixed
- **Ecosystem was empty**: nothing ever spawned agents, so the world only
  contained the 2 legendary agents. Added `maybeImmigrateAgents()` — migrants
  (grazers/birds/predators/fish) arrive from world edges up to a cap of
  `(W*H)/300`.
- **Biome morph did nothing**: pressing `B` changed the biome label but
  `world.bw` kept the old biome's growth weights until reseed
  (`biomeMorphT` was never advanced). Weights now lerp `bwFrom → bwTo` over
  ~7 s in `advanceBiomeFade()`.
- **Ripples aged ~10x too fast**: `updateRipples()` was fed time since the
  last *sim tick* on every rendered frame (quadratic accumulation). Ripples
  now use their own frame-time clock.
- **MODS / MODMAP / INSPECT menu pages were dead**: no key handling existed
  for scrolling mods, selecting/editing/enabling mod-matrix slots, or
  selecting agents. The whole mod matrix was unreachable. Wired UP/DOWN,
  LEFT/RIGHT, `+/-` and `E` per page.
- **W/A/D fell through to "step"**: at zoom 1 (or with menu open) pressing
  W/A/D single-stepped the sim via case fallthrough.
- **`S` scale cycle skipped Whole-tone**: `% 6` → `% 7`.
- **FluidSynth pipewire driver had no `pw_init()`** (regression vs the
  0.70.05 monolith): CMake now links libpipewire when FluidSynth is enabled
  and `SynthOut::open()` calls `pw_init()` once. Also removed the
  `synth.chorus.type` setting (removed from FluidSynth in 2.3.x).
- **`SDL_INIT_AUDIO` removed** — FluidSynth owns audio (0.70.05 lesson).
- Ripple chaos could write water depth 8–9 (max everywhere else is 7).
- `g_stepEvents` grew without bound when the synth was disabled (its only
  consumer was the synth path); now drained every tick.

### Performance
- `stepTerrain` was 87% of tick time (gprof): 12 `countNeighborsChar()`
  calls (~96 probes) per cell replaced with one bucketing 8-neighbor pass;
  fire-spread scan skipped when nothing is burning. ~12 ms → ~5 ms per tick
  at 200x200 on an i5-5257U.
- `Rng` switched from mt19937 + per-call `uniform_*_distribution` to
  xorshift64* (same API, ~15% tick cost).
- Main app frame loop capped at ~60 fps (`SDL_Delay(6)` → `16`); it was
  rendering the full glyph pass at ~150 fps for a 6 TPS sim.

### Added
- **`terrarium-pico`** target: 200x200-pixel build for very low-power
  hardware (Raspberry Pi Zero). One pixel per world cell into a streaming
  texture, redrawn only on sim ticks. World is 200x200 cells (`TERRA_W/H`
  compile defines). Flags: `--biome --scale --tps --seed --fullscreen`.
  Optional `-DTERRA_PICO_PROF` compile define prints loop/tick/section
  timings.

### Known remaining issues at the time (all addressed 2026-07-16 above,
### except:)
- The remix line's audio watchdog (periodic resetAudio) has no equivalent
  in `src/` yet.
- `menuSel` is shared across menu pages; a page switch can leave a stale
  selection row highlighted until the next UP/DOWN.
