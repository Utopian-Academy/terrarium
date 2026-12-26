# B-key cloud continuity

The desktop B key changes the current biome without reseeding the map. Previously
it also called `initClouds`: the existing cloud field and its two periodic
offsets were immediately replaced and the ecosystem RNG advanced. In the
original #6 code, seed 992, meadow to wetland, changed 5,149 of 5,184 cloud
cells, moved offsets from (79.57,39.25) to (58.60,42.89), and shifted the
sampled cloud picture by a mean of 29.292/255 on a four-cell grid.

This narrow change preserves the actual field, offsets, visual-motion state,
current wind, and RNG when B is pressed. Cloud density, opacity, the
desktop's biome-specific thin-cloud threshold and existing growth weights
approach their targets by smoothstep over 42 **simulation** ticks (seven
seconds at default 6 TPS). Rendering more frames cannot speed the morph up;
pause stops it, a manual step advances it once, and a second B press
retargets from the current interpolated climate instead of jumping. If live
weather is valid it continues to own cloud opacity. The cloud field evolves
normally throughout, and only the small climate mean correction touches
all coarse cloud cells, on the ticks where an integer density increment
is necessary. No per-pixel new work, no audio callback new work, no new RNG
stream, patch schema or modulation IDs.

Scope: this does not redesign the existing B-key topology/biome identity
behavior (city, sky and ocean use distinct seeded terrain); use explicit
reseed for a new geography. It does not alter live forecast transitions
or existing spontaneous weather simulation. Fresh worlds use the exact
same initial cloud base, opacity and desktop threshold as before.

Tests: `terrarium-elegance-check` covers keypress identity of every sampled
desktop cloud, density/opacity bounds through all nine biomes, deterministic
pause/render independence, rapid retarget and the real core step.
`tools/run_sdl_smokes.sh` drives native SDL key events for B while paused,
single-step and resume on the real desktop binary, in addition to the
desktop/Pico software-renderer entrypoint smokes. Physical Pi, plugin host
and GUI hardware remain separate acceptance tests.
