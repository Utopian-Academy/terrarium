# Gentle seasonal light and stable flora identity

The integrated bench revealed two visual discontinuities independent of
simulation dynamics:

1. A fixed meadow canopy changed normalized RGB by **0.1513** at autumn →
   winter and **0.2216** at winter → spring in a single tick. Bare wood,
   settled snow and frost were painted on/off by season branch, and the
   desktop scene dim factor reset from 0.45 to 1.0 every season. Daylight
   warmth also jumped by 0.6000 at dawn and 0.6015 at dusk.
2. Desktop flora hue was selected by `tick/12`, glyph variants by
   `tick/6`, and highlights by `tick/3`. This randomized large portions
   of the vat in lockstep; palette coordinates were viewport rather than
   world coordinates, so camera motion could also change plant identity.

## Refinements

- The original seasonal vegetation and snowfall recipes are preserved
  outside a short transition. The first 18% of a new season blends in from
  the previous season's actual end palette. Winter ice freezes gradually
  and survives early spring as a thaw; autumn leaves and spring petals
  fade in/out instead of appearing instantly.
- Desktop seasonal tint follows the same entry blend; a subtle continuous
  annual light curve (0.8 winter to 1.0 summer) replaces the sawtooth
  brightness reset. Daylight retains the existing brightness curve and
  positive golden-hour peaks; moonlight eases through blue hour instead
  of changing color abruptly. No effect on the existing modulation slot
  IDs or standard tick-based season phase.
- The four-day wall-clock season now flips at **local midnight**, matching
  its phase rather than using the UTC date. Calendar mode tracks actual
  month length (including leap February) and time-of-day, and cached
  local-time conversion happens once/second/thread. Sim-clock semantics
  stay the same. The wall-clock corrections intentionally apply when
  those existing optional modes are selected.
- Desktop colors/glyph variants use a stable world-seeded cell identity,
  including when panning. Slight highlights flow coherently across grass
  with the already integrated wind motion, replacing random full-field
  changes. The native seasonal light factor is calculated once per frame.
- No world-generator, saved patch format, routing, audio scheduler or mod
  index changes. Remaining desktop B-key biome/cloud reinitialization
  is a separate deliberate transition issue; not part of this patch.

## Tests

Build/run `terrarium-elegance-check` in CMake/CTest. At 200×200 native
render resolution, it exercises actual shared pixel RGB frames, shallow
ice continuity, desktop glyph colors at tick and season boundaries,
wind reversal, dawn/dusk over the full day, local midnight, month end and
leap year. Patched mean autumn/winter normalized RGB change 0.00001,
winter/spring 0.00171; ice edge 0.00000; maximum warm step through the
whole day 0.00300. Zero sampled desktop colors change across the former
tick-based recolor; desktop seasonal boundary color-step max zero.

No physical Pi/DAW acceptance is claimed. Build and run the entire
Terrarium integration bench for final device acceptance.

Native SDL Release entrypoint smoke on the cloud computer: meadow, sky
and ocean ran through both standalone and pico with the existing isolated
software renderer harness, all six presented changing frames, posted real
SDL_QUIT and exited cleanly. Native contact-sheet visual inspection of
adjacent autumn/winter and winter/spring frames showed the original
palette and snow retained seamlessly across both edges. These are not
physical panel or DAW benchmarks.
