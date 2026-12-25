# Wind and water continuity

Reproduced the reported jump without any camera motion or simulation change:
at 1,500 s, switch an east wind (strength 4) to a west wind (strength 1)
10 ms later. Baseline normalized mean absolute differences: cloud field
0.1008, open-water swell 0.4422. The sky code evaluated absolute elapsed
time times the *current* wind and rotated the whole sampled field when the
wind changed; water snapped its heading as well. Desktop shallow-water
decoration similarly multiplied elapsed ticks by today's wind.

The renderer now keeps a per-world visual transport state:
- Integrate travel from bounded frame deltas; no absolute-time × current
  wind displacement. Smooth direction with a shortest-arc rate limit
  (0.11 rad/s) and strength/rain with a two-second response. Anchor cloud
  coordinates and wave direction at the center rather than the origin;
  cloud-noise translation is integrated independently of changing stretch.
- Wave phase is generated from the accumulated visual time, with a common
  periodic phase for long-running sinusoids. Foam, ripple and glitter use
  accumulated time too. A backward clock wrap preserves the last position,
  and a large pause is limited to a quarter-second of visual travel.
- Pico uses a double monotonic performance-counter clock for smooth frame
  timing beyond the 32-bit millisecond rollover. The plugin's tick-derived
  timestamp is double. Both use the same pixel renderer.
- Desktop shallow decoration advances its shift incrementally with simulation
  ticks. Both desktop and pico sample the periodic cloud field bilinearly
  including across the edge seam. Desktop cache tracks world seed.
- Each world retains its own motion, including both sides of a voyage
  dissolve. The cloud buffer cache includes world identity, seed and motion.
  Leaves use integrated drift instead of the same time×wind defect.
- No new simulation random draws or terrain changes. Presentation state
  does not add per-tick topology work or change music.

Native regression `terrarium-visual-motion-check` checks wind reversals,
strength and rain, same-frame repeat, both voyage worlds, backward clock
wrap, bounded time gaps, desktop per-tick shift, cloud seam and actual sky
and water color frames. At 200×112 the same 10 ms reversal reduced cloud
difference to 0.00108 (93× smaller) and swell to 0.00458 (96× smaller);
actual RGB sky and ocean differences were 0.00049 and 0.00308 respectively.

Builds validated natively with the SDL-free shared renderer. Real Pico,
desktop window and plugin host visual acceptance remain required; this
fix is not a claim that unrelated sky-traffic or other particle phases have
all been made continuous. A deliberate reseed changes the world as before.

Compared both source trees using 54 seeded worlds (all nine biomes, three
seeds, island on/off) and eight simulation ticks at 200×112. Terrain, water,
height, moisture, entities, springs, agents and simulation RNG digests
were byte-identical. The headless shared renderer produced normal
ocean/sky contact sheets after 120 simulation ticks.

Two interleaved release-build timing passes at 200×112 found sky
11.27–12.73 ms/frame (baseline 12.22–13.31), ocean 11.91–12.78
(baseline 11.29–12.03). Sky now skips the discarded ground/color pass;
ocean pays for bilinear cloud shadow sampling. These are cloud CPU
measurements, not actual Pi panel performance.
