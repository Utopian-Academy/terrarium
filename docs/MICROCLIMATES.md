# Experimental terrain microclimates

Pass `--microclimates` to desktop, pico or contact sheet, on its own or
alongside `--watersheds`. Legacy worlds are unchanged with the flag off.
City, ocean and sky are outside the current land-climate model. The plugin
retains its legacy default; do not enable extra reseed work in a host until
a real-time-safe simulation/parameter handoff and host tests are complete.

- 8-bit elevation gives a bounded ±6 simulated-degree temperature offset
  (not a forecast or real Celsius). Warm lowlands dry faster; cool uplands
  retain more moisture.
- Each of eight wind directions has an independently computed, signed
  orographic exposure map. Four distances (1, 3, 6, 10 cells) approximate
  uphill precipitation enhancement and lee-side shelter. Actual wind
  direction and strength plus the existing weather control rainfall.
  A seed-derived direction establishes initial soil moisture only.
- Existing rain hits recharge soil and adjust surface-water probability.
  Local soil moisture weights bare-earth regrowth; the water homeostat,
  biodiversity, streams and music engine remain in control.
- Climate maps are 8 bytes per cell, calculated only on opt-in seed and
  indexed directly by discrete wind direction. No per-tick map tracing,
  allocation or extra full-grid scan. Costs apply to the simulation path
  only; the plugin remains off.
- Two appended mod slots (numeric 70 `soil_moisture`, 71 `rain_shadow`)
  use sampled visible soil wetness (120/255 saturates) and current rainfall
  times aggregate terrain shelter and current wind. Off means exactly neutral
  for both new sources. Old saved slot numbers 0–69 retain their meaning.
- Diagnostic contact sheets: `--climate-map soil` (ochre dry, blue moist),
  `rain` (west-to-east diagnostic: rose sheltered, cyan lifted), or
  `temperature` (blue cool, red warm), with water rendered naturally.
  These are debug overlays, not the show palette.

Run the SDL-free `terrarium-microclimate-check` CMake/CTest target or
```sh
g++ -std=c++17 -O2 -DTERRA_W=200 -DTERRA_H=112 -Isrc \
  tools/terrarium_microclimate_check.cpp src/terrarium_core.cpp -o microcheck
./microcheck
```
Checks include a controlled ridge with wind reversal, calm/flat neutrality,
thermal gradient, deterministic seed, unchanged special-biome worlds,
bounded dynamic water and real variation of both new modulation sources.
The actual Pi, full desktop and host/plugin build still need validation.
