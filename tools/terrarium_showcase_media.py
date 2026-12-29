#!/usr/bin/env python3
"""Assemble native RGB capture streams into the README media; requires Pillow + FFmpeg."""
from pathlib import Path
import subprocess
from PIL import Image, ImageDraw, ImageFont

W = Path("showcase_work")
OUT = Path("docs/media")
OUT.mkdir(parents=True, exist_ok=True)
BIOMES = ["meadow", "wetland", "alpine", "alien", "tropical", "desert", "city", "ocean", "sky"]
BG, FG = (13, 22, 25), (196, 237, 217)
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"

def frame(raw, i):
    return Image.frombytes("RGB", (200, 200), raw[i*120000:(i+1)*120000]).resize(
        (300, 300), Image.Resampling.NEAREST)

gallery = Image.new("RGB", (960, 1020), BG)
draw = ImageDraw.Draw(gallery)
font = ImageFont.truetype(FONT, 20)
for i, biome in enumerate(BIOMES):
    x, y = 20 + i % 3 * 313, 20 + i // 3 * 334
    gallery.paste(frame((W / f"{biome}.rgb").read_bytes(), 0), (x, y))
    draw.text((x, y + 303), biome.upper(), font=font, fill=FG)
gallery.save(OUT / "terrarium-biomes.png")

font = ImageFont.truetype(FONT, 17)
motion = [((W / f"{biome}-motion.rgb").read_bytes(), biome)
          for biome in ("meadow", "tropical", "ocean")]
with (W / "motion-panel.rgb").open("wb") as stream:
    for i in range(60):
        panel = Image.new("RGB", (924, 330), BG)
        draw = ImageDraw.Draw(panel)
        for j, (raw, biome) in enumerate(motion):
            x = 4 + j * 308
            panel.paste(frame(raw, i), (x, 4))
            draw.text((x + 3, 308), biome.upper(), font=font, fill=FG)
        stream.write(panel.tobytes())
subprocess.run(["ffmpeg", "-v", "error", "-f", "rawvideo", "-pix_fmt", "rgb24",
                "-s", "924x330", "-r", "12", "-i", str(W / "motion-panel.rgb"),
                "-filter_complex", "[0:v]split[a][b];[a]palettegen=max_colors=192:stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=3",
                "-loop", "0", "-y", str(OUT / "terrarium-pico-motion.gif")], check=True)
Image.frombytes("RGB", (1600, 896), (W / "desktop-tropical.rgb").read_bytes()).save(
    OUT / "terrarium-desktop-glyphs.png")
Image.frombytes("RGB", (1920, 1080), (W / "desktop-modmap.rgb").read_bytes()).crop(
    (0, 0, 1920, 400)).save(OUT / "terrarium-desktop-modmap.png")
