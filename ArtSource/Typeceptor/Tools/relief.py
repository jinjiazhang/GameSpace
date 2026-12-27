import numpy as np
from math import tau

rng = np.random.default_rng(281)


def ridges(nx, ny, octaves):
    # Periodic value noise in flight direction, squared ridges and warped valleys
    j, i = np.mgrid[:ny, :nx]
    field = np.zeros((ny, nx))
    wind = 0.0
    for k in range(octaves):
        fx = 3 * 2**k
        fy = 5 * 2**k
        a = rng.standard_normal((fy, fx))
        x = i * fx / nx + wind
        y = j * fy / ny
        l = np.floor(x).astype(int)
        m = np.floor(y).astype(int)
        u = x - l
        w = y - m
        u = u * u * (3 - 2 * u)
        w = w * w * (3 - 2 * w)
        t = ((1 - u) * a[m % fy, l % fx] + u * a[m % fy, (l + 1) % fx]) * (1 - w) + (
            (1 - u) * a[(m + 1) % fy, l % fx] + u * a[(m + 1) % fy, (l + 1) % fx]
        ) * w
        field += (1 - abs(t)) * (0.55**k)
        wind = t * 0.53
    return (field - field.mean()) / field.std()


def terrain():
    ny, nx = 236, 148
    y, x = np.mgrid[-1100 : 1100 : complex(ny), -660 : 660 : complex(nx + 1)]
    r = ridges(nx, ny, 6)
    r = np.column_stack([r, r[:, 0]])
    a = x * tau / 1320
    coast = np.abs(y + 49 * np.sin(a * 2) + 23 * np.cos(a * 5)) - (
        143 + 79 * np.sin(a + 0.55) + 33 * np.sin(3 * a + y / 83)
    )
    gain = np.clip((np.abs(y) - 65) / 480, 0, 1)
    h = np.clip(coast * 0.38, -58, 105) + (19 + gain * 57) * r - 19
    h = np.minimum(h, 22 + np.maximum(0, np.abs(y) - 72) * 0.65)
    h = (
        np.maximum(-50, h) * (np.clip((1080 - np.abs(y)) / 240, 0, 1))
        - np.clip((np.abs(y) - 850) / 220, 0, 1) * 35
    )
    return x, y, h
