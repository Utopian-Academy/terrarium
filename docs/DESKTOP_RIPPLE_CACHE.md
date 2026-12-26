# Desktop ripple cache expiry

The desktop caches its world raster on idle simulation frames. A running
ripple forces a redraw while it exists, but previously the final distorted
cached frame could remain after the ripple expires when the simulation is
paused. Track whether the cached frame contains ripples and invalidate it
once when they all disappear; this requires just one additional redraw when
needed and no additional steady-state allocations or simulation work.

Actual Linux desktop SDL software renderer, deterministic test clock, fixed
startup seed, meadow 200x112 world at tick zero, 1280x720 paused display. Click
at 100 ms, final active ripple frame at 3000 ms. The baseline retains 91
incorrect pixels at 3100–3800 ms. The candidate restores the exact initial
frame hash `a2963a0f3bf23e47` on the first expired frame and retains it. All 31
pre-expiry active/initial frames, all 39 no-click paused frames, and all 39
frames in a separate existing biome morph/reseed/pause sequence are identical
between baseline and candidate, as are the latter title/control traces. That
sequence also confirms the selected wetland persists after reseed; Desktop
uses a tick-driven morph and has no Pico-style pending voyage destination.

Run `tools/run_desktop_ripple_compare.sh OLD NEW` against same-configuration
native builds. No physical display, desktop GPU backend or plugin tested
here. This is renderer cache invalidation only; shared simulation, shader
palette, pixelview renderer, plugins and saved formats are unchanged.
