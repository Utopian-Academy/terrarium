<div align="center">

# Terrarium

**A little world that lives, changes, and plays music.**

Open-source living ecosystem · detailed glyph art · generative MIDI instrument<br>
Desktop standalone and CLAP / VST3 / LV2 · compact Pico display variant

<img src="docs/media/terrarium-desktop-motion.gif" alt="Animated full native desktop Terrarium tropical ecosystem composed of detailed colorful glyphs showing terrain, plants, water and animals." width="960">

<sub>Four seconds of the full desktop glyph renderer in motion, captured at 1600 × 896 and scaled for web. [See full-resolution still](docs/media/terrarium-desktop-glyphs.png).</sub>

[Explore the world](#a-tiny-glyph-universe) · [Make music](#your-world-is-an-instrument) · [Try it](#build-and-run) · [Pico variant](#pico-a-living-pixel-garden)

</div>

Terrarium is a Dwarf-Fortress-inspired ecosystem simulator and musical instrument.
It grows a miniature world where water flows, weather changes, flora grows and
fauna moves. The world keeps evolving rather than replaying a prerecorded
animation. 70 live ecosystem signals can feed a modulation matrix, turning
conditions such as water, wind, stress, swarm cohesion and stranger events into
generative melody, expression and MIDI CC.

Watch the ecosystem alone, let it play through a SoundFont, or route its notes
and modulation to your own synthesizers.

> **Project status:** v0.70.05, an installer preview. Downloads for Linux,
> Windows and macOS are on the
> [releases page](https://github.com/Utopian-Academy/terrarium/releases).
> See [changes](CHANGES.md) and the test notes linked below.

## A tiny glyph universe

Terrarium's primary desktop experience is a richly detailed, evolving
glyph world. Its native 8 × 8 glyphs distinguish plants, animals, water,
terrain and weather. Simulation controls, menu pages, mixer and modulation
matrix are available on demand. Hide the interface to watch the ecosystem;
bring it back when you want to shape its behavior.

There are nine biomes: meadow, wetland, alpine, alien, tropical, desert,
city, ocean and sky. Each has its own palette, inhabitants and visual
character. Weather, water, seasons and ecology continue developing over time.

*All showcase media is captured directly from public v0.70.05 source,
not illustrations, private palettes or physical-display photos.
[Capture methods and exact source](docs/media/README.md).*

## Your world is an instrument

<img src="docs/media/terrarium-desktop-modmap.png" alt="Actual desktop MODMAP menu with three example mappings configured from water, wind and raininess to expression, brightness and pan, plus empty slots." width="100%">

Terrarium's 70 modulation sources expose living conditions and events from the
world. Twelve assignable matrix slots let you choose a source, destination,
amount and smoothing. Use its built-in SoundFont engine or send external MIDI
to a synth or DAW; the plugin builds are MIDI generators, not bundled synths.

A few examples to try in the MODMAP page:

| World signal | Map it to | What to listen for |
| --- | --- | --- |
| `water_view` (00) | CC74 brightness | Water changes the destination's timbre if it responds to CC74 |
| `wind_mag` (16) | Pan | Wind moves the world’s musical expression across stereo |
| `raininess` (19) | CC11 expression | Rain gently changes expression on a compatible instrument |

Choose your own instrument and adjust the amount and smoothing to taste.
The above is an **example mapping**, not a shipped patch. No audio or
MIDI delivery is implied by the screenshot.

## Pico: a living pixel garden

Pico is a compact, silent **subvariant** of the full Terrarium desktop
experience. It uses one pixel per world cell instead of detailed glyphs,
preserving the living simulation while fitting very low-power displays.

<img src="docs/media/terrarium-pico-motion.gif" alt="Terrarium's native Pico meadow, tropical and ocean worlds moving in parallel; plants, water and weather evolve." width="924">

<sub>Five seconds of real native Pico simulation output, sampled at 12 fps.
Native 200 × 200 pixel worlds enlarged for viewing; not a hardware performance benchmark.</sub>

<img src="docs/media/terrarium-biomes.png" alt="Nine labelled native compact Pico captures: meadow, wetland, alpine, alien, tropical, desert, city, ocean, sky." width="960">

Build at a size that suits a square or circular panel. The default is
200 × 200; a 140-cell circular panel can be configured separately.

A bounded comparison on one Raspberry Pi Zero 2 W with a real 140 × 140
circular panel measured 30.306 completed presentation calls per second
over 29m41s on the exact tested combined pacing/render-input candidate.
That is **application cadence**, not panel scanout or a general frame-rate
guarantee. Other hardware and modes require their own qualification.
[Physical test details and limits](docs/PICO_OPTIMIZATION_ACCEPTANCE.md).

## Build and run

| Target | What it is |
|---|---|
| `terrarium` | Desktop app (SDL2): 200-cell-wide glyph world, menus, mixer, modulation and optional FluidSynth + ALSA MIDI |
| `terrarium-pico` | Silent one-pixel-per-cell build for low-power displays; default 200 × 200, configurable world size |
| `terrarium-vat` | CLAP / VST3 / LV2 plugin: independent simulation MIDI generators for a DAW |

**Quick install on Debian or Ubuntu**

Extract the source archive or clone this repository.
Open a terminal in the extracted folder and run:

```sh
sh install.sh
```

The installer uses sudo only for missing build dependencies through APT.
It builds both apps and replaces any previous copies with the same names in
`~/.local/bin`. Run it again after updating the source. On a low-memory Pi,
use `JOBS=1 sh install.sh`. For synth support or DAW plugins see below.

```sh
~/.local/bin/terrarium --windowed --biome tropical
~/.local/bin/terrarium-pico --biome ocean --scale 3
```

**Manual build for custom options**

```sh
sudo apt install cmake g++ make pkg-config libsdl2-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DTERRARIUM_BUILD_PLUGIN=OFF
cmake --build build --target terrarium terrarium-pico -j2

# Match a round 140-pixel panel (preview first; calibration is available).
./build/terrarium-pico --biome meadow --panel 140 --circle --scale 3
```

To compile a smaller 140 × 140 world, configure a separate build with
`-DTERRA_PICO_SIZE=140`. Panel crop size and world size are separate.
Use `--calibrate` to see the round alignment target. On a low-memory Pi,
build one job at a time (`-j1`) and test windowed before enabling fullscreen.

**Audio:** install the optional libraries for the output you actually use:

```sh
sudo apt install libfluidsynth-dev libasound2-dev
cmake -S . -B build -DTERRARIUM_BUILD_PLUGIN=OFF -DTERRARIUM_USE_FLUIDSYNTH=ON
cmake --build build --target terrarium -j2
./build/terrarium --windowed --synth --sf2 path/to/font.sf2
# Linux ALSA MIDI output, to a synth/host you connect yourself:
./build/terrarium --windowed --midi
```

PipeWire (`libpipewire-0.3-dev`) is optional. SoundFonts are not distributed;
choose your own and check its license.

### Plugin in a DAW

Build the plugins with the tested framework, DPF, and our fixes to it:

```sh
# Fetches DPF at the tested commit and applies the fixes in plugin/patches.
tools/prepare_dpf.sh
cmake -S . -B build-plugin -DCMAKE_BUILD_TYPE=Release -DTERRARIUM_BUILD_PLUGIN=ON
cmake --build build-plugin -j2
# plugin artifacts: build-plugin/bin/terrarium-vat.{clap,vst3,lv2}
```

Route generated MIDI to the instrument of your choice. Multiple plugin DSP
instances have independent simulation controls, MIDI gates and composition
state. CLAP uses DPF's exact DSP-instance pointer for independently routed
editor frames. VST3 retains its existing controller ABI and legacy
single-instrument editor; LV2's separate editor is unconnected.

**Known limits:** The engine is not hard-realtime-safe. A project keeps the
eleven plugin settings; the modulation matrix, voices and mixer come from the
shared patch file on that computer. Every push builds, installs and validates
the plugins on Linux, Windows and macOS ([how](docs/HOST_STATE_ACCEPTANCE.md)),
which is not the same as a session in every DAW.

## Controls

| Key | Action |
| --- | --- |
| SPACE / `.` | Pause / single step |
| `[` / `]` | Slow down / speed up |
| `r` / `b` | Reseed / biome morph |
| TAB / M or F1 | Change desktop menu page / hide interface |
| O / K / S | Desktop MIDI out / key / scale |
| MODMAP: arrows, +/- , E | Select and edit a mapping; enable |
| F11 / ESC | Fullscreen / quit |

Patches (mod matrix, chaos weights, voices, mixer, key/scale) autosave to
`~/.config/terrarium/patch.txt` and are shared by the standalone and plugin.

## Behind the glass

- [Changes and project history](CHANGES.md)
- [Pico display optimization evidence and hardware limits](docs/PICO_OPTIMIZATION_ACCEPTANCE.md)
- [Biomes, clouds and visual continuity](docs/VISUAL_CONTINUITY.md)
- [Plugin hardening and host limitations](docs/PLUGIN_HARDENING.md)
- [Capture and media reproduction](docs/media/README.md)

`archive/monoliths/` holds the project’s single-file lineage
(`terrarium_0.1` → `terrarium_remix_0.70.05`), kept for reference; the
modular `src/` tree is canonical.

## License & legal

Terrarium is released under the **ISC License** (see [LICENSE](LICENSE)).

Third-party components:

- **DPF (DISTRHO Plugin Framework)** — ISC license. Not vendored in this
  repository; the build fetches/expects a checkout at `plugin/dpf`. DPF
  provides its own independently written VST3 interface headers, so the
  Steinberg VST3 SDK is not used or required.
- **CLAP** headers — MIT license (via DPF).
- **LV2** — ISC license (via DPF).
- **SDL2** (zlib license), **FluidSynth** (LGPL-2.1), **ALSA lib**
  (LGPL-2.1), **PipeWire** (MIT) — used as dynamically linked system
  libraries; their licenses apply to those libraries, not to this code.

*VST is a trademark of Steinberg Media Technologies GmbH, registered in
Europe and other countries. Ableton and Live are trademarks of Ableton AG.
Serum is a trademark of Xfer Records. This project is not affiliated with
or endorsed by any of them.*

SoundFont files are **not** distributed with this repository; supply your
own and check their individual licenses.
