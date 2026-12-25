# Experimental watershed world generation

`terrarium --watersheds` and `terrarium-pico --watersheds` opt in to
topology-aware seeding for meadow, wetland, alpine, alien, tropical and desert.
The default world generator is unchanged; existing patches and plugin worlds
continue using legacy generation. The flag does not alter audio/MIDI or mod
matrix identities. Islands and the city, ocean and sky biomes deliberately fall
back to the old generator until dedicated coastline/outlet and biome policies
can be validated. Voyage mode carries the option into the new world.

At reseed only:
- Flood inward from open map edges at increasing spill elevations. A
  256-bucket queue uses the existing 8-bit terrain, with seed-derived tie
  ordering independent of simulation RNG.
- Each cell has one cardinal downhill escape parent (flats/rises drain at
  their minimum spill level). Reversing the traversal accumulates contributing
  upstream area; a uniform area threshold selects connected tributaries and
  outlets while capping water footprint.
- Carve modest channels and small connected depression basins; narrower river
  budgets in desert and alien. Choose spaced headwater springs on the network.
  Existing deeper ponds/lakes are not dredged.
- Release all routing data before ticks begin; the existing local water
  flow, groundwater, springs, evaporation and homeostat remain in control.
  This is a landscape seed, not a physically complete hydraulic or erosion
  solver. Over time the dynamic simulation can change the initial channel
  water levels.

Native headless regression:
```sh
g++ -std=c++17 -O2 -DTERRA_W=200 -DTERRA_H=200 -Isrc \
  tools/terrarium_watershed_check.cpp src/terrarium_core.cpp -o watershed-check
./watershed-check
```
Or build the `terrarium-watershed-check` CMake target and run CTest. It checks
the spill level at every cell against an independent minimax path oracle,
acyclic drainage, area conservation, channel closure/cap, deterministic
seeding, unsupported-biome fallback and bounded dynamic water. Contact-sheet
visual QA: add `--watersheds` to `terrarium-contact`.

Next slices, subject to validation: terrain-aware prevailing-wind rain
shadow/microclimate; dedicated coastline routing for islands; navigable valleys
and ecological corridors; append-only aggregate watershed/modulation identities
sampled on the simulation thread (never the audio thread). Compare sustained
pico performance on the actual panel hardware before enabling by default.
