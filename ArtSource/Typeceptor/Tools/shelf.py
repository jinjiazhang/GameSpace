"""Bake shoal depth, tidal foam and current variation at the ocean tile's original UV scale."""

from surfaces import Image, np, save, noise

# Sample the same heightfield as Blender, without depending on its Python environment.
from relief import terrain

x, y, h = terrain()
depth = Image.fromarray(h.astype("f")).resize((2048, 2048), Image.Resampling.BILINEAR)
h = np.array(depth)[::-1]
h = np.roll(h, (round(2048 * 0.53), 1024), (0, 1))


def swell(freq):
    from surfaces import rng

    cell = rng.standard_normal((freq, freq), dtype="f")
    return np.array(
        Image.fromarray(np.tile(cell, (3, 3))).resize((6144, 6144), Image.Resampling.BICUBIC)
    )[2048:4096, 2048:4096]


tide = swell(10) * 0.35 + swell(33) * 0.21 + swell(140) * 0.14
foam = swell(384) * 0.38 + swell(730) * 0.29 + noise(2048, 1700) * 0.2
shoal = np.clip((h + 37) / 37, 0, 1)
crest = np.clip(1 - np.abs(h + 3 + tide * 3 + foam * 2) / 4, 0, 1)
mask = np.stack(
    [
        np.clip(shoal**1.6 + 0.068 * tide, 0, 0.92),
        np.clip(crest * (0.22 + foam * 0.52), 0, 0.7),
        np.clip(0.49 + tide * 0.4 + foam * 0.11, 0, 1),
    ],
    2,
)
save("Ocean_Shelf", mask * 255)
