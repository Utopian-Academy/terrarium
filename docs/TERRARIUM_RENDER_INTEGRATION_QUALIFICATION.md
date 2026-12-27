# Terrarium render integration qualification (private)

Base verified public main c8ab2f6. Two existing private tracks are
reconciled, not published:
- Main-only: independently verified Pico retry (1af57f8) + foam (42a0006).
- Optional: previously verified Waterglass/Sky Relief, keyboard and file
  detail control, native display retry + the identical foam change.
No topology, microclimate, direct-LV2 or modified-DPF experiments are
pulled back in. Production plugin, audio, core, patch files are byte
identical to public main. DPF b2db699be0a10fb06690313ac5e097bfb4fe5d66
and its Pugl submodule 0d2d0342b9921f1bbd988d53ed5e65bc1cb95213 unchanged.
No parameter count/index, state layout, plugin symbol or MIDI ABI change.

**Scope:** Pico and the plugin editor's real pixelview frame producer
use pixelviewCellColor. Foam/spray is shared there; default plugin
editor intentionally receives that smoother water. The optional detail
arguments default off in plugin calls; the Nuance toggle and keyboard/
remote file are Pico-only. The desktop glyph renderer is a distinct
presentation path, not the same one-cell pixelview. Display retry is a
Pico SDL texture/clear/copy change only. No new UI or plugin scheduling
worker; unchanged simulation state; no new allocation in foam/spray.
The existing plugin publishes frames from its DSP when a lease is open;
this is not a hard realtime performance certification.

## Actual desktop and plugin evidence

Native Release Linux SDL2 2.32.4 desktop built with the same compiler:
binary SHA256 3e4af374d4525d697e5c0e8f771bdf1a5000e176a07ae5ccd3aa9e22e5debc05,
byte-for-byte identical to the archived verified public-main desktop.
The candidate actual SDL smoke for meadow/sky/ocean and B-key pause,
biome morph, single-step/resume passed, as did corresponding Pico smoke.

Actual pinned DPF PluginExporter, 96 512-sample blocks per biome at
48k/30tps:
- 279 real frame-bridge hashes per tree, all nine biomes.
- Main-only vs optional: all 279 default plugin hashes and all frame
  tick/biome/weather identities exact. Optional Pico detail does not
  leak into the plugin.
- Compared to public-main historical shared header, water-containing
  alpine2/31, tropical26/31, city10/31, ocean3/31 changed. Meadow,
  wetland, alien, desert, sky 155/155 identical.
- Identical MIDI event/block digest, event counts, host parameter
  readbacks, silent audio across all three trees; inside each, editor
  closed vs open identical, lease teardown safe. Core/audio/patch
  compiled objects reused unchanged; old and main-only real plugin
  translation units recompiled with exact header variants, linked into
  the same actual DPF static exporter harness.
- Actual dynamic CLAP/VST3/LV2 DSP artifacts and split LV2 UI built from
  optional composition. Existing public-main ABI smoke output multiset
  exactly preserved (1200 blocks, CLAP 4ae96accda0bc8ca, VST3
  a0f44954f9d1439c; LV2 counts; concurrent/migrated instance digests
  745c6078ba42ab78 / baff8082ad80a103; ordinary 11-parameter state,
  suspension). Bounded host MIDI note-off/backpressure and CLAP rate
  resume 1bc77362d64bd6a5 exact archived outputs.
- Focused CTest 4/4: foam, editor routing, actual DPF editor lifetime,
  actual all-biome exporter parity. Native software SDL 7/7.
- Original pinned DPF legal-short-read state-framing limitation remains
  documented and explicitly not fixed by this patch. Prior short-read
  tests rejected speed restore in CLAP/VST3. No claim of physical DAW,
  native visible editor windows, realtime callback budget or physical Pi.

Test harnesses:
```sh
# Normal CMake build configured with plugin ENABLED, exact pinned DPF.
# Use -DCMAKE_EXPORT_COMPILE_COMMANDS=ON on a Linux Makefiles build.
cmake --build BUILD --target terrarium-plugin-render-parity-check
# Historical c8ab2f6 renderer header at OLD_INCLUDE/terrarium_pixelview.hpp
python3 tools/terrarium_plugin_render_variant_relink.py BUILD OLD_INCLUDE /tmp/old
python3 tools/terrarium_plugin_render_variant_relink.py BUILD MAIN_ONLY_SRC /tmp/main
python3 tools/terrarium_plugin_render_parity_compare.py \
 /tmp/old/terrarium-plugin-render-parity-check \
 /tmp/main/terrarium-plugin-render-parity-check \
 BUILD/terrarium-plugin-render-parity-check /tmp/evidence
# Candidate ABI
bash tools/run_plugin_smokes.sh BUILD plugin/dpf
# Existing original DPF short-read limitation remains outstanding.
```

No deploy or changes to actual on-device web remote: source absent; use
existing verified callback/file adapter only with the real authenticated
host once available. Physical board acceptance retained in
PICO_NUANCE_BOARD_ACCEPTANCE.md in the optional branch. No tag, merge or release.
