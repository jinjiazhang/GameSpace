"""Rasterise four groups of coastal pines with layered boughs for the terrain cutouts."""

from PIL import Image, ImageDraw
from pathlib import Path
import random
import math

rng = random.Random(213)
atlas = Image.new("RGBA", (1024, 1024), (46, 65, 42, 0))
d = ImageDraw.Draw(atlas)
for row in range(4):
    for layer in range(3):
        for i in range(8):
            x = 24 + i * 136 + rng.uniform(-23, 23)
            y = row * 256 + 245
            height = rng.uniform(144, 228) - layer * 29
            width = rng.uniform(0.21, 0.41)
            tilt = rng.uniform(-0.09, 0.09)
            hue = rng.uniform(0.82, 1.35)
            d.line((x, y, x + tilt * height, y - height), (47, 42, 30), 4)
            for j in reversed(range(135)):
                length = j / 135
                a = j * 2.39996
                b = height * (0.98 - 0.80 * length)
                u, v = x + tilt * b, y - b
                extent = width * height * (0.025 + length**0.79) * rng.uniform(0.53, 1.18)
                dx = math.cos(a) * extent
                dy = extent * (0.26 + 0.22 * math.sin(a))
                lit = hue * (0.57 + 0.22 * math.cos(a) + 0.54 * (1 - length) + rng.uniform(-0.2, 0.2))
                for k in range(14):
                    f = k / 14
                    r = 1.3 + extent * 0.12 * (1 - f)
                    cx = u + dx * f + rng.uniform(-r, r)
                    cy = v + dy * f + rng.uniform(-r, r)
                    value = lit * (0.5 + 0.84 * f + rng.uniform(-0.17, 0.17))
                    rgb = tuple(int(c * value) for c in (70, 93, 50))
                    d.polygon([(cx - r, cy + r), (cx + r, cy + r), (cx + dx * 0.09, cy - r * 1.6)], rgb)
atlas.save(Path(__file__).resolve().parents[1] / "RealisticTextures/T_Land_Pines.png")
