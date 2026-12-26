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

Known pinned DPF (`b2db699b`) state-reader defect: legal 7-byte short reads
of the same valid state bytes lose the first parameter despite returning
success. Both CLAP and VST3 reproduce this. Both wrapper `stateLoad`/`setState`
implementations temporarily append a null to a 512-byte buffer and use
`strlen`, then restore the old boundary byte and inspect it as a delimiter;
this conflates a chunk boundary with a real delimiter. `--short-read` on
`terrarium_clap_state_check` and `terrarium_vst3_smoke` reproduce the failure;
not silently waived or counted as passing. The pinned third-party framework
needs an independent stream-parser correction before claiming universal state
acceptance. No third-party code/ABI changed here.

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
