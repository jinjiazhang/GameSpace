from PIL import Image, ImageDraw, ImageFont
from pathlib import Path

out = Path(__file__).resolve().parents[1] / "Previews"
labels = [
    "J-20   /   78216",
    "F-22A   /   INTERCEPTOR",
    "SU-57   /   FELON",
    "F-15EX   /   HEAVY",
    "F-16C   /   SWARM",
    "E-2D   /   HAWKEYE",
    "B-2   /   SPIRIT",
    "PL-15   /   FOX TWO",
    "J-20   /   TWIN EXHAUST",
]
imgs = [
    "player_jet_front",
    "enemy_jet_preview",
    "su57_preview",
    "heavy_gunship_preview",
    "swarm_drone_preview",
    "ew_jammer_preview",
    "boss_arsenal_preview",
    "missile_preview",
    "player_jet_chase",
]
canvas = Image.new("RGB", (2400, 1630), "#0c1520")
d = ImageDraw.Draw(canvas)
font = lambda sz: ImageFont.truetype("/System/Library/Fonts/Supplemental/DIN Alternate Bold.ttf", sz)
d.text((28, 30), "TYPECEPTOR     /     AIR GROUP", fill="#dee6e9", font=font(47))
d.text((2368, 43), "01  —  09     /     MODEL STUDIES", fill="#93abbc", font=font(28), anchor="ra")
for i, (name, label) in enumerate(zip(imgs, labels)):
    img = Image.open(out / (name + ".png")).convert("RGB")
    img.thumbnail((788, 492), Image.Resampling.LANCZOS)
    x = i % 3 * 800 + 6
    y = i // 3 * 504 + 112
    canvas.paste(img, (x, y))
    d.text((x + 22, y + 19), label, font=font(26), fill="#d8e1eb")
canvas.save(out / "fleet_lineup.png")
