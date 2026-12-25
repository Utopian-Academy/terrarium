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

Tests: `terrarium-patch-check`, `terrarium-midi-schedule-check`,
`terrarium-view-bridge-check` (native headless or CTest). The DSP translation
unit syntax-checked against official DPF b2db699b; no full host binaries or
DAW tests claimed. The environment lacks SDL2, GL development headers and
physical Pi/host access.

Remaining important architecture barriers:
1. The engine currently executes simulation and some visual calculation on the
   host callback, makes allocations, and has global mutable music, patch and
   renderer state. The plugin correctly declares itself not RT-safe, and the
   current README limits it to one instance per process. Never label it RT-safe
   until world ownership, controls, MIDI handoff, host-clock scheduling,
   allocation limits and per-instance state have been validated concurrently.
2. CLAP/VST3 link the current bridge within one module; LV2's separate UI gets
   no DSP frames. A proper LV2 atom/message transport and host-specific
   lifecycle tests are required. This is not fixed by replacing a mutex.
3. Host parameter and project-state roundtrip, plugin unload/reload, automation,
   suspend/resume, stopped transport and note release, graphics context teardown,
   desktop SDL, and long-loop physical Pico validation remain necessary.
