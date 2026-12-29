# Native showcase capture evidence

These assets were rendered from public Terrarium v0.70.05, commit
[`97ac41d0b50c2152a7b1953098ea7f1fc7ad32da`](https://github.com/Utopian-Academy/terrarium/tree/97ac41d0b50c2152a7b1953098ea7f1fc7ad32da).
They are software captures, not photos, AI illustrations, private palette revisions,
physical-display performance measurements, or evidence of a packaged release.
All worlds use seed 992, 300 warmup simulation steps, daytime and simulated weather.
The desktop menu examples are illustrative and are not persisted or sent to a MIDI device.

## Reproduce native captures

From the repository root, on Linux with GCC, SDL2 development headers, Python/Pillow
and FFmpeg installed:

```sh
mkdir -p showcase_work
g++ -std=c++17 -O2 -Isrc -DTERRA_W=200 -DTERRA_H=200 \
  -DTERRARIUM_PICO_FRAME_INPUTS=1 tools/terrarium_showcase_pico.cpp \
  src/terrarium_core.cpp -o showcase_work/capture_pico

g++ -std=c++17 -O2 -Isrc -DSDL_MAIN_HANDLED -DTERRA_W=200 -DTERRA_H=112 \
  $(pkg-config --cflags sdl2) tools/terrarium_showcase_desktop.cpp \
  src/terrarium_{core,render,visuals,glyphs,ui,audio,midi_names,patch}.cpp \
  $(pkg-config --libs sdl2) -o showcase_work/capture_desktop
for biome in meadow wetland alpine alien tropical desert city ocean sky; do
  showcase_work/capture_pico "$biome" 992 300 1 > "showcase_work/$biome.rgb"
done
for biome in meadow tropical ocean; do
  showcase_work/capture_pico "$biome" 992 300 60 > "showcase_work/$biome-motion.rgb"
done
showcase_work/capture_desktop tropical 992 300 1 > showcase_work/desktop-tropical.rgb
showcase_work/capture_desktop meadow 992 300 1 menu > showcase_work/desktop-modmap.rgb
python3 tools/terrarium_showcase_media.py
```

The Pico harness invokes the real ecosystem step and
`PixelviewFrameInputScope` / `pixelviewCellColor` for every pixel. Motion
uses one simulation step per sample, visual time 12 + sample/12, and illustrates
60 frames at 12 samples/s (five seconds). This is an explicitly chosen
capture cadence, not the device's ordinary speed. The gallery enlarges each
200 × 200 sample to 300 × 300 by nearest-neighbor and adds labels. The
animated GIF is palette-quantized (192 colors, Bayer dithering).
The desktop harness invokes the actual SDL glyph renderer on a software
surface (SDL2 2.32.4 used for the capture). The full scene is 1600 × 896;
the MODMAP example is cropped from the top 400 rows of a 1920 × 1080
native menu render (not an independently designed UI). Native mappings:
water to CC74 brightness, wind to pan, raininess to CC11 expression.

The desktop motion hero is 36 actual native glyph frames (one world step
per sample), presented at 9 samples/s for four seconds. The following
command scales the 1600 × 896 captures to 960 × 538 and palette-quantizes
the GIF for GitHub. It is not a hardware cadence benchmark.

```sh
showcase_work/capture_desktop tropical 992 300 36 | ffmpeg -v error \
  -f rawvideo -pix_fmt rgb24 -s 1600x896 -r 9 -i - \
  -filter_complex "[0:v]scale=960:538:flags=neighbor,split[a][b];[a]palettegen=max_colors=160:stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=3" \
  -loop 0 -y docs/media/terrarium-desktop-motion.gif
```

These are deterministic visualization fixtures, not modified simulation code.
No additional musical material, MIDI recording, or audio is included.
