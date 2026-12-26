# Explicit selections during a Pico voyage

An automatic voyage owns an outgoing world and an already-seeded incoming
world. Previously, a manual reseed or biome choice replaced only the outgoing
world. The stale destination continued its crossing, then silently overrode
that deliberate selection. The four keyboard and POSIX signal entrypoints
now share a selection helper: when a crossing is active, cancel it and start
a fresh voyage interval, then select the requested world as before. Outside
an active crossing, timing and seed behavior are unchanged.

## Actual native SDL reproduction and regression

Build the old and candidate Pico targets with the same SDL2 and native Release
configuration, and run `tools/run_pico_voyage_manual_compare.sh OLD NEW` on Linux.
The test uses an accelerated clock, deterministic seed 992, 140-cell round
panel, and actual software-rendered framebuffer/title readbacks. Sky starts a
voyage at 60 s; intervention is at 67.5 s. The previous destination (tropical)
committed at 88.5 s in every baseline case, erasing the selection. In all four
candidate cases the selected biome remained meadow (B/SIGUSR2) or sky
(R/SIGUSR1) at 118.5 s. Signal selections are processed at 69 s, the next loop.
All 45 pre-intervention pixel hashes per scenario are exactly equal. The next
leg of the candidate voyage still completed at 156 s (alien), i.e. the new
drift interval plus crossing time. This is not removal of automatic travel.

Uninterrupted voyage: 192 exact frame hashes across three window/panel
configurations. Ordinary play: 63 identical full-frame hashes and control/title
traces across meadow, sky and ocean. Prior pause/single-step regression remains
green (same completion at 134 s and under 1.02 RGB step delta). No ecology,
phase formula, plugin, or preset schema changes. Actual Raspberry Pi hardware,
physical LED panel and remote deployment remain untested.
