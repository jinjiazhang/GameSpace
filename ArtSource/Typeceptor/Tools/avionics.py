"""Vector masks with transparency for runtime tinting by lock state."""

from PIL import Image, ImageDraw, ImageFilter
from pathlib import Path
from math import sin, cos, pi

root = Path(__file__).resolve().parents[1]
white = (245, 255, 254, 255)
thin = (213, 242, 251, 168)


def line(p, w=12, col=white):
    draw.line(p, col, w, joint="curve")


def ring(r, w=10, col=white):
    draw.ellipse((256 - r, 256 - r, 256 + r, 256 + r), outline=col, width=w)


def point(deg, r):
    return (256 + r * sin(deg * pi / 180), 256 - r * cos(deg * pi / 180))


def export(img, folder, n):
    mask = img.getchannel("A")
    shadow = Image.new("RGBA", img.size, (0, 9, 15, 0))
    shadow.putalpha(mask.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(4)))
    result = Image.alpha_composite(shadow, img)
    result.save(root / folder / (n + ".png"))
    return result


sheet = Image.new("RGB", (1600, 975), "#0e1b27")
for i, n in enumerate(
    [
        "Scanning",
        "Matching",
        "Locked",
        "HeavyHex",
        "MissileChevron",
        "Bar",
        "Flare",
        "Focus",
        "Repair",
        "Salvo",
        "Barrage",
        "CIWSDefense",
        "HighExplosive",
        "Overdrive",
    ]
):
    img = Image.new("RGBA", (512, 512) if i != 5 else (1024, 256))
    draw = ImageDraw.Draw(img)
    if i <= 3:
        for a in range(0, 360, 90):
            line([point(a, 178), point(a, 222)], 11)
            for v in [-9, 9]:
                line([point(a + v, 199), point(a + v, 222)], 6, thin)
        if i < 2:
            for x in [-1, 1]:
                for y in [-1, 1]:
                    line(
                        [
                            (256 + 91 * x, 256 + 182 * y),
                            (256 + 153 * x, 256 + 182 * y),
                            (256 + 182 * x, 256 + 153 * y),
                            (256 + 182 * x, 256 + 91 * y),
                        ],
                        16,
                    )
            if i == 1:
                for a in range(0, 360, 90):
                    draw.arc((123, 123, 389, 389), a + 12, a + 78, white, 9)
        if i == 2:
            line([point(a, 189) for a in range(0, 361, 90)], 16)
            ring(104, 8, thin)
            for a in range(0, 360, 90):
                line([point(a, 58), point(a, 103)], 9)
        if i == 3:
            for a in range(0, 360, 60):
                line([point(a - 26, 198), point(a + 26, 198)], 16)
                line([point(a - 18, 162), point(a + 18, 162)], 7, thin)
    elif i == 4:
        for y in [86, 175]:
            line([(62, y + 148), (256, y), (450, y + 148)], 38)
        line([(256, 273), (256, 385)], 32)
        line([(256, 404), (256, 442)], 32)
    elif i == 5:
        for x, t in [(18, 1), (1006, -1)]:
            line([(x + 42 * t, 19), (x, 60), (x, 196), (x + 42 * t, 237)], 6)
            for j in range(3):
                line([(x + t * 11, 95 + j * 31), (x + t * 22, 95 + j * 31)], 5)
    else:
        for a in range(0, 360, 90):
            draw.arc((37, 37, 475, 475), a + 10, a + 78, thin, 9)
            line([point(a, 194), point(a, 235)], 14)
        if n in ["Salvo", "Barrage"]:
            for j in [-1, 0, 1]:
                x = 256 + j * 99
                y = 91 + 63 * abs(j)
                if n == "Barrage":
                    line([(x, 386), (x + j * 34, 231), (x + j * 31, y)], 14)
                    draw.polygon(
                        [(x + j * 31, y - 20), (x + j * 31 - 32, y + 66), (x + j * 31 + 32, y + 66)],
                        white,
                    )
                else:
                    draw.polygon(
                        [
                            (x, y),
                            (x - 21, y + 65),
                            (x - 21, y + 152),
                            (x - 41, y + 196),
                            (x + 41, y + 196),
                            (x + 21, y + 152),
                            (x + 21, y + 65),
                        ],
                        white,
                    )
                    line([(x, y + 212), (x, y + 264)], 13)
        elif n == "Repair":
            line([(256, 143), (256, 369)], 57)
            line([(143, 256), (369, 256)], 57)
            line([(256, 81), (392, 131), (384, 309), (256, 431), (128, 309), (120, 131), (256, 81)], 15)
        elif n == "Flare":
            for a in [0, -43, 43]:
                x, y = point(a, 155)
                line([(256, 386), (256 + (x - 256) * 0.4, 263), (x, y)], 15)
                for t in range(4):
                    line(
                        [
                            (x - 50 * cos(pi * t / 4), y - 50 * sin(pi * t / 4)),
                            (x + 50 * cos(pi * t / 4), y + 50 * sin(pi * t / 4)),
                        ],
                        10,
                    )
        elif n == "Overdrive":
            for j in [115, 209, 303]:
                line([(135, j + 74), (256, j), (377, j + 74)], 34)
        elif n == "HighExplosive":
            draw.polygon([point(a * 22.5, 168 if a % 2 == 0 else 68) for a in range(16)], white)
        elif n == "CIWSDefense":
            draw.arc((112, 160, 400, 448), 180, 360, white, 19)
            line([(155, 333), (353, 333)], 30)
            line([(256, 313), (338, 102)], 28)
        else:
            ring(141, 16)
            ring(42, 42)
            for a in range(0, 360, 90):
                line([point(a, 67), point(a, 166)], 15)
    name = (
        ("T_HUD_" + ("Reticle_" + n if i < 4 else "Warning_" + n if i == 4 else "CenterFCS_Bar"))
        if i < 6
        else ("T_Icon_" + ("Skill_" if i < 10 else "Build_") + n)
    )
    a = export(img, "UI_HUD" if i < 6 else "UI_Icons", name)
    a.thumbnail((270, 270))
    sheet.paste(a, (i % 5 * 320 + (320 - a.width) // 2, i // 5 * 320 + (320 - a.height) // 2), a)
sheet.save(root / "Previews/ui_hud_icons_sheet.png")
