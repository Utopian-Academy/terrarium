# Voyage dissolve time freezes during pause

A long pause while Pico was between biomes stopped both simulations but
did not stop the 28-second dissolve clock. Pressing single-step after a long
pause, or simply resuming, instantly committed the incoming world instead
of continuing the visible crossing. This is a whole-world visual jump even
though cloud and wave samplers individually preserve their phase.

Actual Pico software-renderer accelerated-clock reproduction: sky→tropical
voyage starts at wall 60 seconds, pause at 67.5 seconds (last displayed
frame at 66 s), optional manual step while paused at 103.5 s, resume at
111.5 s. Measured mean absolute RGB difference across the entire 140-cell
round-panel framebuffer:

| Scenario | Baseline | Candidate |
|---|---:|---:|
| Manual step after pause | 48.257585/255, commits tropical at 103.5s while paused | 1.011820/255, keeps sky |
| Resume without manual step | 48.256003/255, commits at 111.5s | .990187/255, continues crossing |

Both candidate cases complete naturally at 134 s (22.5 seconds after
resume, matching remaining displayed crossing). Fix: retain the dissolve
clock from the last rendered frame during pause; on resume shift its
origin by the elapsed time since that frame. Manual steps still evolve
both worlds as before. No change to unpaused voyage duration, transport
clock, visual phases, reseed, simulation or plugin logic.

Unpaused actual voyage comparison across round/square/fullscreen: 192
entire-frame hashes exactly identical; normal-play comparison across
meadow/sky/ocean including pause, step, resume, B, R, quit: 63 frame
hashes, key and title traces identical. Three real-time SDL smokes pass.

Additional long-uptime synthetic time stress uses the real wave/sky
samplers, not accumulated wall waiting:
- Wave common-period boundaries at 1.75, 17.45, 174.53 and 1221.73 hours:
  mean field jump .004416, max .018222 in all cases (normalized).
- Sky cloud reversal after represented travel at 1, 24 and 1193 hours:
  mean .001141/.001048/.000930, max .010008/.008253/.008204.
No further discontinuity detected in these tested sampler ranges.

Repeat paused regression with Linux actual Release binaries:
`tools/run_pico_voyage_pause_compare.sh BASE_PICO CANDIDATE_PICO`.
Run the independent long-phase stress by compiling
`tools/terrarium_pico_long_phase_check.cpp src/terrarium_core.cpp`
with C++17 and the matching world dimensions. These are accelerated
synthetic-clock software-renderer tests; physical panel and very-long
real-time hardware validation remain separate.
