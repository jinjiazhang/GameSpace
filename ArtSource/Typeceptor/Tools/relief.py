"""Periodic relief in metres. The shelf and material baker use the same grid as Blender."""

import numpy as np
from math import tau


def field(x, y, nx, ny, rng):
    # Periodic gradient noise avoids terraces at lattice boundaries.
    a = rng.uniform(0, tau, (ny, nx))
    x, y = x * nx, y * ny
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    u, v = x - i, y - j

    def dot(dx, dy):
        angle = a[(j + dy) % ny, (i + dx) % nx]
        return np.cos(angle) * (u - dx) + np.sin(angle) * (v - dy)

    s = u**3 * (10 + u * (6 * u - 15))
    t = v**3 * (10 + v * (6 * v - 15))
    return (
        (1 - t) * ((1 - s) * dot(0, 0) + s * dot(1, 0)) + t * ((1 - s) * dot(0, 1) + s * dot(1, 1))
    ) * 3.9


def ridges(nx, ny, octaves, seed=281):
    rng = np.random.default_rng(seed)
    j, i = np.mgrid[:ny, :nx]
    u, v = i / nx, j / ny
    scale_y = round(3 * ny / nx)
    x = u + 0.041 * field(u, v, 3, scale_y, rng)
    y = v + 0.029 * field(u, v, 4, scale_y, rng)
    total = np.zeros_like(x)
    weight = 1
    for k in range(octaves):
        freq = 2**k
        q = field(x, y, 3 * freq, scale_y * freq, rng)
        ridge = np.exp(-0.94 * np.sqrt(0.02 + q * q))
        total += (ridge + 0.085 * q) * weight * (0.53**k)
        weight = 0.57 + 0.62 * ridge
        x += 0.009 * q / freq
        y += 0.007 * ridge / freq
    return (total - total.mean()) / total.std()


def erode(h):
    # Split downhill runoff between four neighbours and cut channels in the talus.
    offsets = [(1, 0), (-1, 0), (0, 1), (0, -1)]
    for _ in range(4):
        neighbours = [np.roll(h, d, (0, 1)) for d in offsets]
        drops = [np.maximum(h - a, 0) for a in neighbours]
        slope = sum(drops)
        flux = [d / (slope + 0.001) for d in drops]
        rain = np.ones_like(h)
        for _ in range(14):
            rain = 1 + 0.95 * sum(
                np.roll(rain * f, (-x, -y), (0, 1)) for f, (x, y) in zip(flux, offsets)
            )
        h = 0.62 * h + 0.095 * sum(neighbours) - 0.095 * np.log1p(rain) * np.minimum(10, slope)
    return h


def terrain():
    nx, ny = 288, 480
    y, x = np.mgrid[-1100 : 1100 : complex(ny + 1), -660 : 660 : complex(nx + 1)]
    a = x[:, :-1] * tau / 1320
    d = y[:, :-1]
    r = ridges(nx, ny + 1, 6)
    coast = np.abs(d + 54 * np.sin(a * 2) + 19 * np.cos(a * 5)) - (
        142 + 69 * np.sin(a + 0.55) + 40 * np.sin(3 * a + d / 86)
    )
    gain = np.clip((abs(d) - 70) / 480, 0, 1)
    h = np.clip(coast * 0.51, -68, 120) + (17 + gain * 46) * r - 12
    h = np.minimum(h, -12 + np.maximum(0, abs(d) - 68) * 0.81)
    h = erode(np.maximum(-52, h))
    h *= np.clip((1080 - abs(d)) / 240, 0, 1)
    h -= np.clip((abs(d) - 850) / 220, 0, 1) * 41
    return x, y, np.column_stack([h, h[:, 0]])
