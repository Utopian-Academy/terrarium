# MIDI host output exhaustion (native ABI acceptance)

Actual CLAP and VST3 host callbacks legally rejected a note-off for a note
already accepted by a downstream instrument. The previous DSP ignored the
false return from `writeMidiEvent`, attempted eight more writes in that
block and discarded the release. The host's three-note ledger still had
unreleased pitches after sixteen partially writable blocks. LV2 likewise
lost all three releases when its atom buffer was too small.

The new local fixed-size MIDI delivery ledger records only successfully
accepted notes, stops sending after the first refusal in a processing block,
drops stale musical events, and retries only exact note-offs for accepted
pitches at the start of subsequent nonzero processing blocks. If only part
of the releases fit, no new music is sent until all remaining releases fit.
The ledger has 16 x 128 bits, bounded scanning, no new heap allocation or
lock. It does not send global all-notes-off messages that could affect a
separate source on shared MIDI channels. Existing simulation processing and
normal MIDI output are unchanged. The original engine is not RT-safe.

Verified using actual plugin entry points, original pinned DPF:
- CLAP baseline ch1 pitch67, 3 held, 8 invalid repeat writes; patched 0,
  all held notes released before resuming normal output.
- VST3 baseline same held/retry pattern; patched 0 and pending=0.
- LV2 default split baseline lost three note-offs on small atom buffers;
  the rebuilt corrected default split module drains all three with constrained
  atom capacity. No optional direct editor required.
- Strict native delivery primitive tests (zero capacity, zero frames, partial
  acceptance, no new events before recovery), all existing format smokes,
  and actual CLAP sample-rate resume (48/96/48 kHz, 30 TPS; equivalent real
  time and 512/1024/512 samples per block) identical event digest.

Transport stop is deliberately not claimed fixed. DPF permits MIDI writes
only inside `run()`; no process callback means no outgoing note-off, and
hosts must handle downstream note cleanup when they stop processing. This
plugin is intentionally free-running on processed samples; it does not
currently request host song transport. Enabling DPF WANT_TIMEPOS adds an LV2
input event port (published port-index/ABI change), and shared DSP build
configuration means it cannot be enabled per-wrapper casually. A future
explicit transport-follow mode needs compatible host-specific delivery,
retained port layout/migration, and real DAW acceptance. CLAP host reset
also requires a separate DPF integration; reset designation would hide the
existing Reseed parameter from CLAP, changing published parameter topology.
No ABI, parameter IDs or state formats changed here.
