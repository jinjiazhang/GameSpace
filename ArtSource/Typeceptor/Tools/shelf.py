"""Bake shoal depth, tidal foam and current variation at the ocean tile's original UV scale."""

from surfaces import Image, np, save, noise, normals

# Sample the same heightfield as Blender, without depending on its Python environment.
from relief import terrain

x, y, h = terrain()
assert np.isfinite(h).all() and np.array_equal(h[:, 0], h[:, -1]), "Invalid terrain seam"
assert h[np.abs(y) < 68].max() < 0, "Land entered the open water corridor"
height = Image.fromarray(h.astype("f"))
depth = height.resize((2048, 2048), Image.Resampling.BILINEAR)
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
del mask, crest, shoal, tide, foam, h, depth

# Terrain UV1. Recover sub-grid slope variation and the occlusion of ravines.
# All X samples wrap in the direction of flight.
z = np.asarray(height.resize((2048, 2048), Image.Resampling.BICUBIC))[::-1]


def shift(a, x, y):
    return np.roll(a, (y, x), (0, 1))


shade = 0
for r in [3, 9, 28, 86]:
    lap = sum(shift(z, i * r, j * r) - z for i, j in [(0, 1), (0, -1), (1, 0), (-1, 0)])
    shade += np.clip(lap / r, -1.7, 1.7)
dy, dx = np.gradient(z, 2200 / 2048, 1320 / 2048)
steep = np.hypot(dx, dy)
rock = np.clip((steep - 0.53) * 1.7, 0, 1)
scree = swell(284) * 0.32 + swell(689) * 0.24 + swell(1155) * 0.19
canopy = np.maximum(0, swell(402) + swell(830) * 0.71)
folds = swell(19) + swell(65) * 0.56 + swell(142) * 0.33
forest = np.clip(0.84 + folds * 0.18 - rock - np.clip((10 - z) / 10, 0, 1), 0, 1)
occlusion = np.clip(
    0.73 - shade * 0.097 + folds * 0.072 + scree * 0.24 + forest * (canopy - 0.6) * 0.33, 0.15, 1
)
shore = np.clip(1 - abs(z - 1 + scree * 3) / 6, 0, 1)
save("Land_Relief", np.stack([occlusion, forest, shore], 2) * 255)
micro = forest * canopy * 0.74 + scree * (0.21 + 0.38 * rock) + folds * 0.54
save("Land_Canopy_Normal", normals(micro, 0.94))
