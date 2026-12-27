"""Encode CroPad's recorded RGBA frames for the GitHub Actions preview."""
from pathlib import Path
import sys

from PIL import Image

WIDTH, HEIGHT = 320, 180
FRAME_BYTES = WIDTH * HEIGHT * 4
MOTION_FRAMES = 90


def read_frame(index):
    pixels = sys.stdin.buffer.read(FRAME_BYTES)
    if len(pixels) != FRAME_BYTES:
        raise SystemExit(f"Incomplete RGBA frame {index}: {len(pixels)} bytes")
    return Image.frombytes("RGBA", (WIDTH, HEIGHT), pixels)


frames = [read_frame(i).convert("RGB") for i in range(MOTION_FRAMES)]
colors = Image.new("RGBA", (3 * WIDTH, 4 * HEIGHT))
for i in range(12):
    colors.paste(read_frame(MOTION_FRAMES + i), (i % 3 * WIDTH, i // 3 * HEIGHT))
if sys.stdin.buffer.read(1):
    raise SystemExit("Unexpected data after the 12 palette frames")

# A shared palette keeps the slow gradients stable between frames.
samples = Image.new("RGB", (80, 45 * MOTION_FRAMES))
for i, frame in enumerate(frames):
    samples.paste(frame.resize((80, 45), Image.Resampling.BOX), (0, 45 * i))
palette = samples.quantize(colors=256)
motion = [f.quantize(palette=palette, dither=Image.Dither.NONE) for f in frames]

dist = Path("dist")
dist.mkdir(exist_ok=True)
# GIF uses 10 ms ticks. Three frames every 200 ms gives exactly 15 fps.
motion[0].save(dist / "waves.gif", save_all=True, append_images=motion[1:],
               duration=[70, 60, 70] * (MOTION_FRAMES // 3), loop=0,
               palette=palette.getpalette(), optimize=False)
colors.save(dist / "colors.png")
