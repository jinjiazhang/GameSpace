"""Analytic exhaust and turbulent extinction fields for the UE effects."""

from surfaces import np, noise, save, rng, OUT, Image, ImageDraw, math


def rgba(name, r, g, b, a):
    save("VFX_" + name, np.stack([r, g, b, np.clip(a, 0, 1) * 255], 2))


def octave(n):
    return sum(noise(n, 5 * 2**k) * (0.62**k) for k in range(7))


n = 1024
y, x = np.mgrid[:n, :n].astype("f") / n
for k in ("J20", "Enemy"):
    flame = noise(n, 32, 140) * 0.07 + noise(n, 12, 54) * 0.1
    shock = np.exp(-(((np.mod(x**0.89 * 4.1 + 0.15, 1) - 0.5) * 5) ** 2))
    power = (0.46 + 0.52 * shock + flame) * np.maximum(0, 1 - x) ** 1.45
    core = np.exp(-x * 15)
    if k == "J20":
        rgba(
            "MachDiamonds_" + k,
            96 + 135 * core + 47 * shock,
            128 + 71 * core + 81 * shock,
            254 - 28 * core + flame * 7,
            power,
        )
    else:
        rgba(
            "MachDiamonds_" + k,
            255 + flame * 10,
            96 + 91 * core + 36 * shock,
            47 + 88 * core + 43 * shock,
            power * 0.86,
        )
r = np.hypot(x - 0.5, y - 0.5) * 2
a = octave(n)
c = octave(n)
extinction = np.clip(1 - r**1.6 + 0.19 * a + 0.076 * c, 0, 1) * np.clip((0.995 - r) * 4, 0, 1)
cloud = 166 + 32 * a - 23 * c + (x - y) * 62
rgba("RealisticSmoke", cloud * 0.964, cloud, cloud * 1.03, extinction)
temp = np.clip(1.1 - r + 0.183 * a + 0.123 * c, 0, 1)
rgba(
    "RealisticFireball",
    np.clip(temp * 528, 0, 255) + 16,
    temp**1.4 * 316 + 13,
    temp**3 * 226 + 11,
    extinction**0.6,
)


# Periodic capillary wave normals with a dominant wind direction.
def sea():
    # Directional wave spectrum. Both derivatives stay periodic across tile edges.
    ky, kx = np.meshgrid(np.fft.fftfreq(n) * n, np.fft.rfftfreq(n) * n, indexing="ij")
    k = np.maximum(1, np.hypot(kx, ky))
    wind = (0.88 * ky + 0.47 * kx) / k
    amplitude = np.exp(-0.5 * (6 / k) ** 2 - 0.5 * (k / 271) ** 2) * (0.19 + 0.81 * wind**4) / k**2
    spectrum = np.fft.rfft2(np.random.default_rng(117).standard_normal((n, n))) * amplitude
    a, b = [np.fft.irfft2(1j * q * spectrum) for q in (kx, ky)]
    norm = np.sqrt(np.mean(a * a + b * b)) / 0.23
    vec = np.stack([a, b, np.full_like(a, norm)], 2)
    save("Ocean_Waves_Normal", 128 + 127 * vec / np.linalg.norm(vec, axis=2, keepdims=True))
    # Keep downstream VFX random streams unchanged.
    for scale in [4, 9, 18, 36, 75, 150]:
        for _ in range(12):
            rng.integers(-scale, scale + 1)
            rng.integers(1, scale + 1)
            rng.uniform(0, math.tau)


sea()


def sprite(label, lum, alpha, tint, shape=(512, 512)):
    rgb = np.stack([lum * c for c in tint] + [alpha * 255], 2)
    img = Image.fromarray(np.clip(rgb, 0, 255).astype("uint8"))
    img.resize(shape, Image.Resampling.LANCZOS).save(
        OUT.parent / "VFX_Textures" / ("T_VFX_" + label + ".png")
    )


d = np.hypot(x - 0.5, y - 0.5)
angle = np.arctan2(y - 0.5, x - 0.5)
f = (
    np.exp(-d * 16)
    + 0.39 * np.exp(-d * (8 + 74 * np.abs(np.sin(angle * 3))))
    + np.exp(-abs(y - 0.5) * 290 - abs(x - 0.5) * 6)
)
sprite("FlareStarburst", 160 + f * 180, f, (1, 0.85, 0.56))
sprite("ExplosionFire_Radial", np.minimum(284, temp * 386), extinction, (1, 0.55, 0.21))
shock = np.exp(-(((r - 0.78 + a * 0.013) * 23) ** 2)) + 0.27 * np.exp(-(((r - 0.74) * 11) ** 2))
sprite("ShockwaveRing", 147 + shock * 128, shock, (0.78, 0.91, 1))
sprite(
    "SparkStreak",
    180 + x * 110,
    (x**4) * np.exp(-abs(y - 0.5) * 14) * (1 - np.exp(-75 * (1 - x))),
    (1, 0.74, 0.39),
    (512, 128),
)
sprite(
    "MissileTrail_Ribbon",
    196 + a * 21,
    np.exp(-(((y - 0.5 + a * 0.027) / (x * 0.29 + 0.032)) ** 2)) * (1 - x) ** 0.9,
    (0.95, 0.97, 1),
    (1024, 256),
)
rows = []
for i in range(4):
    l = octave(512)
    m = 159 + 35 * l
    alpha = np.clip(1 - r[::2, ::2] ** 1.8 + l * 0.23, 0, 1) * np.clip(5 * (1 - r[::2, ::2]), 0, 1)
    rows.append(np.stack([m, m, m * 1.04, 255 * alpha], 2))
folder = OUT.parent / "VFX_Textures"
Image.fromarray(
    np.clip(
        np.concatenate([np.concatenate(rows[i : i + 2], axis=1) for i in [0, 2]], axis=0), 0, 255
    ).astype("uint8")
).save(folder / "T_VFX_SmokePuff_SubUV_2x2.png")
fields = []
for j in range(3):
    layer = np.zeros((512, 512))
    for k in range(6):
        period = 4 * 2**k
        buf = rng.standard_normal((period, period), dtype="f")
        layer += (
            np.asarray(
                Image.fromarray(np.tile(buf, (3, 3))).resize((1536, 1536), Image.Resampling.BICUBIC)
            )[512:1024, 512:1024]
            * 0.64**k
        )
    fields.append(128 + 45 * layer)
Image.fromarray(np.clip(np.stack(fields, 2), 0, 255).astype("uint8")).save(
    folder / "T_VFX_Noise_TileableFBM.png"
)
img = Image.new("RGBA", (1024, 1024))
dr = ImageDraw.Draw(img)
for i in range(-1, 15):
    for j in range(-1, 10):
        dr.polygon(
            [
                (
                    round(i * 1024 / 14 + 1024 / 21 * math.cos(t * math.pi / 3)),
                    round(
                        (j + 0.5 * (i % 2)) * 1024 / 8
                        + 64 / math.sin(math.pi / 3) * math.sin(t * math.pi / 3)
                    ),
                )
                for t in range(6)
            ],
            outline=(132, 208, 241, 202),
            width=3,
        )
img.resize((512, 512), Image.Resampling.LANCZOS).save(folder / "T_VFX_HexShield_Pattern.png")
sheet = Image.new("RGB", (1536, 864), "#111b27")
for i, p in enumerate(sorted(folder.glob("*.png")) + sorted(OUT.glob("T_VFX_*.png"))):
    img = Image.open(p).convert("RGBA")
    img.thumbnail((371, 276))
    sheet.paste(img, (i % 4 * 384 + (384 - img.width) // 2, i // 4 * 288 + (288 - img.height) // 2), img)
sheet.save(OUT.parent / "Previews/vfx_textures_sheet.png")
