# Pico presentation retry

A failed SDL texture lock means the texture must not be presented. Likewise,
a failed clear or draw-copy leaves a backbuffer which must not be presented.
Retry at the normal event-loop interval, without advancing a paused visual
clock or acknowledging geometry/title as displayed. SDL_RenderPresent has
no result in SDL2; this is not a monitor scanout guarantee.

Independent reproduction against main c8ab2f6 (Linux SDL software renderer):
a failed lock while editing paused crop and failed copy on restoration were
both presented; lock retry marked the world dirty and advanced a frozen
cloud clock, so restored/exposed pixels no longer matched the original.
The same defect reproduced on the private Nuance variant.

The fix keeps retry state independent from simulation dirty state. Last
successful geometry and animation time update only after the complete
upload/clear/copy succeeds and SDL_RenderPresent is called. No new worker,
allocation, simulation or optical model; normal loop delay unaffected.

Native fault injection (not physical scanout): each of main-only and
optional Nuance verified four scenarios: ordinary paused sky window,
fullscreen sky with failed clear and expose-only copy, paused mid-voyage
sky, fullscreen tropical. In total 126 normal and 126 fault-recovered
frames hash identical (timestamps of retried presentations may differ),
20 failed operations not presented (all 20 were presented by old binaries).
Both control and recovered geometry/expose retain exact paused pixels.

Compile the small interposer and run with separately built OLD and NEW
native Pico (same dimensions/compiler):
```sh
c++ -std=c++17 -shared -fPIC $(pkg-config --cflags sdl2) \
  tools/terrarium_pico_paused_geometry_probe.cpp \
  $(pkg-config --libs sdl2) -ldl -o /tmp/pico-display-probe.so
python3 tools/terrarium_pico_display_retry_compare.py \
  /path/to/OLD /path/to/NEW /tmp/pico-display-probe.so /tmp/display-evidence
```
Optional variant accepts `--nuance` if both binaries support that option.
Physical Pi/SDL graphics-reset driver and scanout still need board testing.
An externally reported Codex fix had no accessible exact patch; this is
an independent implementation verified against actual current source.
