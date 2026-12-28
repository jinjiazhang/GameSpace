"""Author aviation coatings, packed AO/roughness/metallic and tangent data from metre-space design lines."""

import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
from pathlib import Path
from profiles import FLEET, NAMES
import math, random

OUT = Path(__file__).resolve().parents[1] / "RealisticTextures"
rng = np.random.default_rng(286)
random.seed(41)


def save(name, a):
    Image.fromarray(np.clip(a, 0, 255).astype("uint8")).save(
        OUT / ("T_" + name + ".png"), compress_level=3
    )


def noise(n, f, g=None):
    a = rng.standard_normal((g or f, f), dtype="f")
    return np.asarray(Image.fromarray(a).resize((n, n), Image.Resampling.BICUBIC))


def normals(h, scale=1):
    y, x = np.gradient(h)
    v = np.stack([-x * scale, -y * scale, np.ones_like(h)], -1)
    return 128 + 127 * v / np.linalg.norm(v, axis=2, keepdims=True)


def font(size):
    return ImageFont.truetype("/System/Library/Fonts/Supplemental/DIN Condensed Bold.ttf", size)


def hull(k):
    n = 2048
    base = (
        FLEET[k][-1]
        if k in FLEET
        else {"B2": (65, 75, 85), "PL15": (215, 217, 210), "E2D": (179, 186, 187)}[k]
    )
    img = Image.new("RGB", (n, n), base)
    d = ImageDraw.Draw(img)
    groove = Image.new("L", img.size)
    h = ImageDraw.Draw(groove)

    def col(delta):
        return tuple(max(0, min(255, int(c + delta))) for c in base)

    def seam(p, w=2):
        h.line(p, 210, w)
        d.line([(x + 1, y + 1) for x, y in p], col(22), w + 1)
        d.line(p, col(-42), w)

    def xy(x, y):
        return (round((x + 10) * n / 21), round(1024 - y * n / 21))

    def ram(p, width=12):
        d.line(p, col(26), width, joint="curve")
        seam(p)

    # Angular low-visibility disruptive patches on operational fighters
    if k in FLEET:
        for j in range(20):
            x = random.randrange(0, 1800)
            y = random.randrange(260, 1660)
            a = random.randrange(54, 213)
            p = [
                (x, y),
                (x + a, y - a),
                (x + 2 * a, y - a),
                (x + 3 * a, y - 2 * a),
                (x + 4 * a, y - a),
                (x + 2 * a, y + a),
                (x + a, y + a),
            ]
            d.polygon(
                p, col(random.choice([-32, -22, 19]) if k == "Su57" else random.choice([-12, -8, 7]))
            )
    for y in range(24, n, 97):
        x = -70
        while x < n:
            r = random.randint(130, 320)
            p = [(x, y), (x + r, y), (x + r - 49, y + 96), (x - 49, y + 96), (x, y)]
            h.line(p, 75, 1)
            d.line(p, col(-16), 1)
            for j in range(10, r - 5, 11):
                d.ellipse((x + j, y + 3, x + j + 1, y + 4), col(-43))
            x += r
    if k in FLEET:
        _, nose, tail, sep, finH, cant, wing, stab, _ = FLEET[k]
        for sign in [-1, 1]:
            for stations in [wing, stab]:

                def at(t, u):
                    a, b = stations[0], stations[-1]
                    span = a[0] + (b[0] - a[0]) * t
                    le, te = [
                        np.interp(span, [s[0] for s in stations], [s[i] for s in stations])
                        for i in (1, 2)
                    ]
                    return xy(le + (te - le) * u, sign * span)

                for u in [0.045, 0.14, 0.76, 0.96]:
                    p = [at(t, u) for t in np.linspace(0.01, 0.99, 26)]
                    if u == 0.045:
                        ram(p, 18)
                    elif u == 0.76:
                        ram(p, 9)
                    else:
                        seam(p)
                for t in [0.09, 0.47, 0.72, 0.965]:
                    seam([at(t, 0.76), at(t, 1)], 3)
                    seam([at(t, 0), at(t, 0.14)])
                for t in [0.18, 0.37, 0.56, 0.79]:
                    x, y = at(t, 0.67)
                    d.ellipse((x - 6, y - 6, x + 6, y + 6), col(-17), col(-50), 2)
                    d.line((x - 3, y, x + 3, y), col(15), 2)
            for j in range(7):
                xx, yy = xy(-5.75 + j * 1.52, sign * (0.96 if sep else 0.47))
                r = 22 if j % 2 else 15
                d.rounded_rectangle((xx - r, yy - 12, xx + r, yy + 12), 5, col(-9), col(-58), 2)
                h.rounded_rectangle((xx - r, yy - 12, xx + r, yy + 12), 5, outline=155, width=2)
                d.text((xx - r + 5, yy - 6), "LIFT  " + str(31 + j), col(-65), font(9))
            # Formation strips, warning triangles, walkway stencil, service grilles
            for j in range(2):
                xx, yy = xy(-5 + j * 2.6, sign * (sep + 0.12))
                d.rounded_rectangle((xx, yy - 12, xx + 61, yy + 12), 4, col(-55), col(24), 2)
                for l in range(9):
                    d.line((xx + 6 * l + 4, yy - 9, xx + 6 * l + 7, yy + 9), col(-12), 3)
                d.text((xx + 68, yy - 6), "NO STEP", col(-64), font(14))
            xx, yy = xy(3.35, sign * 0.62)
            d.polygon([(xx, yy - 12), (xx + 11, yy + 9), (xx - 11, yy + 9)], (157, 65, 43), col(18), 2)
            d.text((xx + 15, yy - 7), "DANGER", col(-60), font(13))
            if k == "J20":
                x, y = xy(-4.46, sign * 4.67)
                d.polygon(
                    [(x - 17, y - 76), (x + 17, y - 76), (x + 17, y + 76), (x - 17, y + 76)],
                    (151, 54, 42),
                    (199, 164, 94),
                    3,
                )
                d.polygon(
                    [
                        (x + 36, y),
                        (x + 17, y + 25),
                        (x - 18, y + 25),
                        (x - 36, y),
                        (x - 18, y - 25),
                        (x + 17, y - 25),
                    ],
                    (153, 48, 34),
                )
                d.polygon(
                    [
                        (x + r * math.cos(i * math.pi / 5), y + r * math.sin(i * math.pi / 5))
                        for i in range(10)
                        for r in [11 if i % 2 else 26]
                    ],
                    (226, 180, 83),
                )
            # Fuselage shoulder and dorsal access panels
            seam(
                [
                    xy(x, sign * y)
                    for x, y in [(-7.5, 0.28), (-4.9, 0.28), (-4.5, 0.45), (-0.6, 0.45), (1.25, 0.31)]
                ]
            )
            ram(
                [
                    xy(x, sign * y)
                    for x, y in [
                        (-7.2, 1.42),
                        (-5.98, 1.75),
                        (-5.3, 1.45),
                        (-3.7, 1.45),
                        (-3.4, 1.64),
                        (-1.5, 1.64),
                        (-0.7, 1.31),
                    ]
                ],
                7,
            )
        x = xy(nose - 2.55, 0)[0]
        d.polygon([(x, 923), (x + 35, 1024), (x, 1125), (2048, 1125), (2048, 923)], col(-28))
        seam([(x, 923), (x + 35, 1024), (x, 1125)], 3)
        # Dedicated fin island, chord runs left to right
        d.rectangle((0, 1710, 1024, 2048), col(-16))
        d.polygon([(0, 1710), (1024, 1710), (1024, 1780), (0, 1850)], col(-54))
        d.line((0, 1810, 1024, 1740), (166, 61, 40) if k == "J20" else col(22), 10)
        for x in [96, 246, 862, 971]:
            seam([(x, 1710), (x, 2048)], 5)
        d.text(
            (356, 1808),
            {"J20": "78216", "F22": "AK 042", "F15": "LN 018", "F16": "WP 61", "Su57": "053"}[k],
            col(65),
            font(136),
        )
        d.text((390, 1954), "T C    /    F L I G H T     0 7", col(-53), font(30))
    elif k == "PL15":
        for x, w, color in [
            (200, 80, -140),
            (448, 28, -55),
            (1330, 43, -60),
            (1630, 10, -90),
            (1730, 318, -28),
        ]:
            d.rectangle((x, 0, x + w, n), col(color))
        for y in [800, 1190]:
            d.text((830, y), "PL-15    //    027", col(-145), font(82))
    else:
        for sign in [-1, 1]:
            for j in range(5):
                ram(
                    [
                        (1440 - 130 * j, 1024),
                        (1024 - 130 * j, 1024 + sign * 452),
                        (828 - 130 * j, 1024 + sign * 412),
                    ],
                    6,
                )
            d.text((840, 1024 + sign * 641), "TC   204", col(48), font(40))
    if k == "J20":
        shared = np.array(groove)
        for i, tint in enumerate([(37, 42, 45), (172, 172, 154), (18, 27, 32), (188, 138, 48)]):
            d.rectangle((225 * i, 0, 225 * i + 223, 218), tint)
            h.rectangle((225 * i, 0, 225 * i + 223, 218), 0)
        d.rectangle((0, 1710, 1024, 2047), col(-19))
        h.rectangle((0, 1710, 1024, 2047), 0)
        d.rectangle((0, 1710, 1024, 1773), col(-53))
        d.line((0, 1772, 1024, 1772), (151, 52, 37), 9)
        for i in range(0, 1024, 89):
            seam([(i, 1968), (i - 35, 2047)], 2)
        seam([(0, 1968), (1024, 1968)])
        d.text((512, 1825), "78216", col(63), font(78), anchor="mt")
        d.text((512, 1921), "T C    /    FLIGHT    07", col(-68), font(17), anchor="mt")

        def hatch(cx, cy, w, l, delta):
            x, y = xy(cx, cy)
            box = x - w, y - l, x + w, y + l
            d.rounded_rectangle(box, 7, col(delta), col(-66), 2)
            h.rounded_rectangle(box, 7, outline=207, width=2)
            for j in (-1, 1):
                for i in range(-w + 6, w - 2, 11):
                    a, b = x + i, y + j * (l - 5)
                    h.ellipse((a - 1, b - 1, a + 1, b + 1), 135)
                    d.ellipse((a - 1, b - 1, a + 1, b + 1), col(-50))
                    d.point((a, b + 1), col(29))

        # Service hatches, quarter-turn fasteners and perforations over both engine bays.
        for sign in [-1, 1]:
            for i, (pos, length) in enumerate(
                [(-7.56, 31), (-6.57, 51), (-5.73, 21), (-3.72, 46), (-2.97, 19), (-0.88, 43)]
            ):
                hatch(pos, sign * 0.66 + 0.05, length, 16, [-16, -6, 6, -11, 4, -7][i])
            for i in range(3):
                x, y = xy(-7.71 + i * 1.77, sign * 0.72 + 0.05)
                for offset in [-1, 1]:
                    seam([(x + 49 * j, y + offset * (32 + 8 * (j % 2))) for j in range(4)], 2)
                d.text((x + 3, y - 5), ["APU  02", "FUEL", "HYD"][i], col(-78), font(11))
            for i in range(2):
                x, y = xy(-6.63 + i * 3.09, sign * 0.67 + 0.05)
                d.rectangle((x - 24, y - 10, x + 24, y + 10), col(-41))
                for a in range(-22, 24, 4):
                    for b in range(-8, 10, 4):
                        d.rectangle((x + a, y + b, x + a + 1, y + b + 1), col(-114))
                        h.rectangle((x + a, y + b, x + a + 1, y + b + 1), 230)
            for t in (1.83, 2.45, 3.08, 3.71, 4.33, 4.93, 5.46):
                hatch(-5.25 - (t - 1.83) * 0.19, sign * t, 17, 12, -9)
            seam([xy(-6.31, sign * t) for t in (1.5, 6.29)], 3)
            for i in range(43):
                x, y = xy(-6.36, sign * (1.56 + i * 0.109))
                d.ellipse((x - 1, y - 1, x + 1, y + 1), col(-73))
                h.ellipse((x - 1, y - 1, x + 1, y + 1), 164)
            for j in range(4):
                x, y = xy(-4.9 + j * 1.31, sign * 1.24)
                d.line((x - 53, y, x + 53, y), col(-49), 2)
                d.text((x - 19, y + 3), "NO STEP", col(-77), font(12))
            for i in range(3):
                hatch(-2.6 + i * 1.39, sign * 0.245 + 0.06, 48, 12, 5 - i * 6)
        hatch(-5.48, 0.051, 64, 19, -13)
        hatch(1.48, 0.058, 57, 25, -7)
        x, y = xy(1.49, 0.058)
        for r in (20, 14):
            d.ellipse((x - r, y - r, x + r, y + r), col(-28), col(-67), 2)
            h.ellipse((x - r, y - r, x + r, y + r), outline=195, width=2)
        d.line((x - 7, y, x + 7, y), col(15), 3)

    g = np.asarray(groove, dtype="f") / 255
    ao = np.asarray(groove.filter(ImageFilter.GaussianBlur(5)), dtype="f") / 255
    grain = noise(n, n)
    wear = noise(n, 35) + 0.5 * noise(n, 173)
    streak = noise(n, 23, 720)
    val = grain * 3 + wear * 3.8 + streak * 2 - ao * 59
    if k == "J20":
        # Heat staining and runoff intensify towards the trailing edge.
        y, x = np.ogrid[:n, :n]
        engines = np.exp(-(((np.abs(y - 1019) - 69) / 49) ** 4)) * np.clip((415 - x) / 271, 0, 1)
        val += engines * (streak * 8 - 33) + wear * 1.3 - ao * 22
        rolled = np.asarray(groove.filter(ImageFilter.GaussianBlur(0.86)), dtype="f") / 255
        relief = 0.026 * grain + 0.019 * streak - 0.52 * g - 0.52 * rolled - 0.19 * ao
        save("Jet_J20_Normal", normals(relief))
    save("Jet_" + k + "_Albedo", np.asarray(img) + val[:, :, None])
    save(
        "Jet_" + k + "_ORM",
        np.stack(
            (247 - g * 74 - ao * 87, 154 + wear * 13 + g * 43 + streak * 6, 51 - g * 25 + wear * 5), -1
        ),
    )
    if k == "J20":
        # Common fastener relief. Per-profile seams are in the paint and ORM.
        micro = normals(grain * 0.016 + streak * 0.022 - (shared == 75) * 0.18, 1.35)
        save("Jet_Shared_Normal", micro)
    print(k, flush=True)


def titanium():
    n = 1024
    y, x = np.mgrid[:n, :n].astype("f") / n
    ribs = np.abs((x * 18) % 1 - 0.5)
    rings = np.cos(y * 92) * 3
    edge = np.clip((ribs - 0.42) * 13, 0, 1)
    heat = np.exp(-(((y - 0.67) * 6) ** 2))
    brush = noise(n, 16, 800)
    lum = 107 + noise(n, n) * 6 + noise(n, 47) * 5 + brush * 4 - 58 * edge + 14 * np.cos(13 * y) + rings
    save(
        "Jet_NozzleTitanium_Albedo",
        np.stack([lum + 17 * np.cos(10 * y), lum - 8 * heat, lum + 31 * heat], 2),
    )
    save("Jet_NozzleTitanium_Normal", normals(-edge * 1.75 + brush * 0.06 + noise(n, n) * 0.03))
    save(
        "Jet_NozzleTitanium_ORM",
        np.stack([246 - 80 * edge, 101 + 15 * brush + edge * 62, 218 - 75 * edge], 2),
    )
    r = np.hypot(x - 0.5, y - 0.5)
    theta = np.arctan2(y - 0.5, x - 0.5)
    flutes = np.sin(32 * theta + 6 * r) * 0.07 + np.cos(96 * theta) * 0.034
    hot = 0.17 + 0.33 * np.exp(-(((r - 0.33) * 11) ** 2)) + 0.12 * np.exp(-(((r - 0.16) * 37) ** 2))
    l = (hot + flutes + 0.032 * noise(n, 98)) * np.clip(14 * (0.49 - r), 0, 1)
    save("Jet_TurbineAndLights_Emissive", np.stack([l * 207, l * 100, l * 44], 2))


if __name__ == "__main__":
    for k in NAMES:
        hull(k)
    titanium()
