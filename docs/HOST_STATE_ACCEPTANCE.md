# Host state and suspension acceptance (Linux native ABI)

The host controls the processing clock. Suspending/reactivating at the same
sample rate previously reset the remaining samples until the next vat tick,
advancing event times and potentially the simulation. Preserve the remainder;
scale it only if the sample rate changes during suspension. First activation
still begins with the first tick. No changes to plugin parameter IDs, wrapper
ABI, simulation rate, transport policy, or normal MIDI timeline.

- Actual CLAP: eleven saved project parameters restored in a fresh instance;
  7-byte short writes, ordinary reads. Identical 600-block MIDI digest with
  uninterrupted processing and two suspend/reactivate cycles after the fix.
- Actual VST3: component state restores speed into existing separate controller;
  1,200-block resume and uninterrupted event-offset/type/channel/value digests identical.
- Actual default split LV2: host CV parameter ports and 1,200-block resume
  digest identical; solo/interleaved/concurrent/migrated instance MIDI exact.
  Default separate UI module built, but its frame transport remains unconnected.
  The optional monolithic editor is not part of this integration.

## Saved settings restored wrongly in Installer Preview 1: fixed

A host may return saved state in pieces of any size. The CLAP `stateLoad` and
VST3 `setState` of the pinned DPF (`b2db699b`) put a null after the bytes they
got, measured the string, put the old byte back and then tested that byte,
although it was never part of the read. A piece that ended inside a name or a
number could be taken for a whole one. The host was told the load succeeded.

- Preview 1's published Linux files: 557 of 721 restores wrong in CLAP and in
  VST3, up to all eleven settings back at their defaults. One read of the whole
  state was always right. The published Windows files and the plugins Preview
  1's Mac installer builds fail the same check. LV2 is not affected; its host
  stores the settings.
- Saving was always right, so projects saved by Preview 1 open correctly now.
  `tools/fixtures` holds states written by the published binaries. A project
  that opened wrongly and was then saved again holds the wrong values.
- CLAP also reported a state that was cut short as loaded. It is now refused.

The fix is `plugin/patches/dpf-state-short-reads.patch`. CMake refuses to build
the plugins without it. `tools/terrarium_state_roundtrip_check.cpp` restores
four sets of settings in every possible piece size, compares the host's view
and the engine's own, plays, and compares again. It runs in CTest and, in the
Plugins workflow, on the installed files on Linux, Windows and macOS.

Host state contains 11 non-trigger parameter settings, not a serialized
live ecosystem, RNG state, or user-global patch (the latter is shared by
standalone and plugin on construction). LV2 host normally stores control
ports. CLAP host reset and stopped-transport all-notes-off remain separate
acceptance items: plugin currently runs on elapsed processed samples, not
song transport; the pinned DPF CLAP reset requests a host restart when no
reset-designated parameter exists. This validation makes no claim about physical
DAWs, stopped-transport release or hard RT safety. The independent native
CLAP 48/96/48 kHz resume regression is documented in
[MIDI host backpressure](MIDI_HOST_BACKPRESSURE.md).
