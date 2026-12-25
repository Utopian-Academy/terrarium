# Draft integration candidate: Terrarium release bench

Separate candidate against unchanged main `6133297adb1f7a7af87385dc9301322c0fabbdf0`, not a merge or tagged release.

Included in dependency order:
1. Watersheds draft #1 (`0a57f80e`).
2. Microclimate draft #2 (`4ba17d6c`, previously stacked on #1).
3. Independent patch/MIDI/editor hardening #3 (`9b1605d8`).
4. Independent wave/cloud continuity #4 (`1391c7c`).

Only CMake test registrations and changelog edits conflicted; both were
retained. All code patches applied cleanly. Integration adds a cross-feature
test and reproducible Linux SDL/ABI smoke tools. During the actual desktop
build, the UI biome-name switch omitted SKY and the desktop CLI silently
fell back on unknown names while pico rejected them; both now match the
nine-biome contract. No old source indices changed.

## Native Linux cloud bench

Release CMake build of desktop, pico, contact, modcheck, 7 regression
executables; SDL 2.32.4 runtime plus corresponding official headers;
DPF official `b2db699be0a10fb06690313ac5e097bfb4fe5d66` including its pugl
submodule, Debian GL/X11 development packages staged under a temporary
prefix. No system-level installs, no user hardware or private projects.

- Six original draft suites passed; integrated 36 cases across all nine
  biomes, island/non-island, both flags enabled; exact seed reproducibility,
  rendering leaves sim RNG/state alone, all 72 mod outputs finite/bounded,
  patch v1 round-trips indices 69, 70, 71. Existing contact sky exits and
  biome self-test passed. Existing modcheck still reports 56 varying legacy
  sources; the two new opt-in sources remain neutral by default and vary
  under the dedicated climate regression.
- Actual SDL dummy/software-renderer entrypoints, isolated HOME and patch,
  both options enabled, meadow / sky / ocean, exit via real SDL_QUIT.
  Desktop 102/93/43 presented frames, pico 62/47/40, all sampled frames
  changed over time, all exit status 0. Valid desktop patch files persisted.
  Counts depend on cloud load, not panel frame rate.
- Full CLAP, VST3, LV2 DSP and LV2 UI binaries built. Actual DSO ABI hosts
  loaded plugin factory/descriptor, instantiated, activated and processed
  1200 × 512 samples at 48 kHz, automated speed and reseed, ran after
  reseed, then cleanly shut down. Real MIDI outputs and silent audio:
  CLAP 49 note-ons / 47 note-offs / 2242 CC; LV2 exactly the same;
  VST3 40 / 39 / 2253 with its normalized parameter transport. All hosts
  sent valid event timestamps; no final framework assertion logs. A few
  gates may still be active at the end of a finite processing sample;
  transport-stop note release is still a real-host acceptance item.
- Hardware unavailable: environment inventory contains only cloud computer.
  Real DAW project state, UI lifecycle and physical Pi performance remain
  unverified. Virtual Xvfb could not create a local display socket in this
  environment; UI binaries compile but GUI rendering was not run. LV2
  editor is still documented as unfed across DSP/UI modules. Engine remains
  non-RT-safe and one-instance-per-process; a successful short DSO test
  doesn't remove these known architecture limits.

## Reproduce on a Linux development machine

Build the normal source tree with SDL2 development files and DPF checkout:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
build/terrarium-modcheck
build/terrarium-contact --selftest
tools/run_sdl_smokes.sh build
tools/run_plugin_smokes.sh build plugin/dpf
```

The Linux smoke scripts compile minimal native test clients and run
against the built entrypoints/artifacts; temporary HOME is cleaned on exit,
never use production patch files, and no actual speakers or DAW required.
SDL smoke verifies presented frames actually change and posts quit. ABI
smokes verify real event delivery, sample offsets and zero audio, not just
filesystem existence. The VST3 artifact path currently targets Linux x86_64.

Before any owner-authorized merge/release, bench actual Windows/Linux/macOS
desktop, physical Pico in all supported biomes (long run with wind changes
and voyage), at least one real DAW per plugin format, UI opening/closing/
reopening, plugin suspend/resume/transport stop/MIDI gates, automation and
project reopen, and latency/overrun statistics. Never label this candidate
real-time-safe until the shared-global architecture is replaced and tested.
