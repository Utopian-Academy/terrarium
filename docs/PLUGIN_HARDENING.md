# Shared patch, MIDI and editor hardening

Reproduced in a native headless harness:
- The previous patch writer reports success on Linux `/dev/full`. It now
  writes an exclusive sibling, checks flush/sync/close, and atomically replaces
  the regular destination. A failed write leaves the previous patch intact.
  Autosave retries failure. The text v1 fields and source indices are unchanged.
  Nonfinite/partial lines no longer poison the active settings; future unknown
  patch versions are rejected, not interpreted as v1.
- The MIDI engine previously retained absolute scheduled times after reseed or
  long-running clock wrap: an old future deadline kept the new vat silent.
  Reset detection releases active channel gates, resets the next music/timbre
  deadlines, and makes the gate scheduler the only MIDI note-off owner.
  Previously the harmony marker could issue note-off on the melody channel.
- All nine biomes now have distinct bounded MIDI biome telemetry. The previous
  denominator 5 aliased later biomes; the normalized CC positions for the first
  six necessarily change to accommodate all nine.
- DSP tries rather than waits for the editor bridge lock; a busy editor drops a
  visualization frame, not a callback. Frame storage is allocated before
  callback activity, each editor tracks its own generation, and GL uses
  subimage updates rather than allocating the texture every frame.

Tests: fresh Linux Release default CLAP/VST3/split-LV2 DSP and UI modules
built with DPF `b2db699b` and Pugl `0d2d0342`. All eight native CTests
passed, including patch/MIDI, editor routing/lifetime, mailbox and natural
visual continuity. Actual CLAP/VST3/LV2 ABI smokes, independent CLAP/LV2
instrument callbacks, suspend/resume, bounded host MIDI output, and CLAP
48/96/48 kHz phase tests passed. Seven native SDL desktop/Pico entrypoint
smokes and exact archived default framebuffer traces remained unchanged.
See [host state](HOST_STATE_ACCEPTANCE.md) and
[MIDI backpressure](MIDI_HOST_BACKPRESSURE.md) for scope and results.

Remaining important architecture barriers:
1. The engine still executes ecology and optional visual calculation on the
   host callback and makes allocations. It is not declared hard-RT-safe.
   Instrument-owned DSP and pixel caches isolate independently processed
   worlds; actual CLAP/LV2 solo/interleaved/concurrent/migrated tests matched.
   CLAP editors bind the exact DSP instance; VST3 retains the published
   separate-controller ABI and single-instrument legacy preview (blank when
   ownership is ambiguous). The split LV2 editor is unconnected. A real
   DAW GUI, physical realtime deadlines and allocation bounds remain untested.
2. The pinned DPF wrapper has a known legal-short-read state parser defect.
   Ordinary host state restores and 7-byte writes passed; short reads still
   fail the saved speed restoration in CLAP/VST3. Do not claim universal
   project state acceptance or substitute an unreviewed framework.
3. Transport-stop/reset output, actual DAW unload/reload and graphics context
   lifecycle, desktop GPU renderers and long-loop physical Pico testing remain
   necessary. Experimental watershed, microclimate, direct LV2 editor and
   optional detail variants are not part of this default source integration.
