#!/usr/bin/env python3
"""Generate the engine demo's placeholder texture set (100% original art).

Everything in assets/content/textures/ is generated procedurally by this script
so the art is reproducible and carries no third-party copyright. The style is a
"neon Touhou-ish" abstract look: glowing orbs, silhouetted shrine maiden/fairy/
vampire, layered forest parallax.

Usage:
    python3 tools/generate_assets.py [--out DIR]

Requires Pillow (``pip install pillow``). Generated PNGs are committed so running
the demo never needs Python; re-run this script after editing the art code.
"""
from __future__ import annotations

import argparse
import math
import pathlib
import random

from PIL import Image, ImageDraw, ImageFilter

ROOT = pathlib.Path(__file__).resolve().parent.parent
DEFAULT_OUT = ROOT / "assets" / "content" / "textures"

SS = 4  # supersampling factor for crisp anti-aliased sprites

PALETTE = {
    "ink": (12, 8, 22, 255),
    "white": (244, 240, 255, 255),
    "red": (232, 62, 96, 255),
    "red_dark": (126, 18, 54, 255),
    "crimson_glow": (255, 92, 120, 255),
    "cream": (255, 236, 214, 255),
    "skin": (255, 214, 190, 255),
    "cyan": (88, 232, 255, 255),
    "cyan_dark": (24, 92, 128, 255),
    "blue": (108, 156, 255, 255),
    "purple": (168, 96, 255, 255),
    "purple_dark": (58, 24, 96, 255),
    "pink": (255, 128, 214, 255),
    "gold": (255, 208, 96, 255),
    "void": (18, 6, 32, 255),
}


def new_layer(width: int, height: int) -> Image.Image:
    return Image.new("RGBA", (width * SS, height * SS), (0, 0, 0, 0))


def finish(layer: Image.Image, width: int, height: int) -> Image.Image:
    return layer.resize((width, height), Image.LANCZOS)


def glow(size: int, color: tuple[int, int, int, int]) -> Image.Image:
    """Soft radial sprite used by bullets and particles (size = output pixels)."""
    big = size * 4
    image = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    center = big / 2.0
    steps = 24
    for i in range(steps, 0, -1):
        radius = center * i / steps
        alpha = int(color[3] * (1.0 - (i / steps)) ** 1.6)
        draw.ellipse(
            [center - radius, center - radius, center + radius, center + radius],
            fill=(color[0], color[1], color[2], alpha),
        )
    core = max(1.0, big * 0.18)
    draw.ellipse(
        [center - core, center - core, center + core, center + core],
        fill=(255, 255, 255, color[3]),
    )
    return image.resize((size, size), Image.LANCZOS)


def make_orb(size: int, color: tuple[int, int, int, int]) -> Image.Image:
    image = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    halo = glow(size, (color[0], color[1], color[2], 170))
    image.alpha_composite(halo)
    draw = ImageDraw.Draw(image)
    center = size / 2.0
    radius = size * 0.28
    draw.ellipse(
        [center - radius, center - radius, center + radius, center + radius],
        fill=(min(255, color[0] + 40), min(255, color[1] + 40), min(255, color[2] + 40), 255),
    )
    inner = size * 0.14
    draw.ellipse(
        [center - inner, center - inner, center + inner, center + inner],
        fill=(255, 255, 255, 255),
    )
    return image


def make_arrow(size_w: int, size_h: int) -> Image.Image:
    big = Image.new("RGBA", (size_w * SS, size_h * SS), (0, 0, 0, 0))
    draw = ImageDraw.Draw(big)
    w, h = size_w * SS, size_h * SS
    # Glow pass then a crisp arrow pointing right (+X) at angle 0.
    draw.ellipse([w * 0.12, h * 0.12, w * 0.88, h * 0.88], fill=(255, 128, 214, 90))
    points = [(w * 0.18, h * 0.30), (w * 0.66, h * 0.30), (w * 0.66, h * 0.10),
              (w * 0.94, h * 0.50), (w * 0.66, h * 0.90), (w * 0.66, h * 0.70),
              (w * 0.18, h * 0.70)]
    draw.polygon(points, fill=(255, 156, 226, 255))
    draw.polygon(
        [(w * 0.30, h * 0.40), (w * 0.60, h * 0.40), (w * 0.60, h * 0.26),
         (w * 0.84, h * 0.50), (w * 0.60, h * 0.74), (w * 0.60, h * 0.60),
         (w * 0.30, h * 0.60)],
        fill=(255, 240, 255, 255),
    )
    out = big.resize((size_w, size_h), Image.LANCZOS)
    out = out.filter(ImageFilter.GaussianBlur(0.4))
    return out


def make_player(focused: bool) -> Image.Image:
    layer = new_layer(48, 56)
    draw = ImageDraw.Draw(layer)
    if focused:
        draw.ellipse([4 * SS, 4 * SS, 44 * SS, 54 * SS], outline=(120, 240, 255, 180), width=2 * SS)
        draw.ellipse([1 * SS, 1 * SS, 47 * SS, 57 * SS], outline=(120, 240, 255, 60), width=1 * SS)
    # skirt / hakama
    draw.polygon(
        [(15 * SS, 30 * SS), (33 * SS, 30 * SS), (40 * SS, 50 * SS), (8 * SS, 50 * SS)],
        fill=PALETTE["red"],
    )
    draw.polygon(
        [(15 * SS, 30 * SS), (33 * SS, 30 * SS), (35 * SS, 40 * SS), (13 * SS, 40 * SS)],
        fill=PALETTE["red_dark"],
    )
    # top
    draw.rounded_rectangle([15 * SS, 20 * SS, 33 * SS, 33 * SS], radius=3 * SS, fill=PALETTE["white"])
    draw.rectangle([22 * SS, 20 * SS, 26 * SS, 33 * SS], fill=PALETTE["red"])
    # arms (sleeves)
    draw.ellipse([7 * SS, 22 * SS, 17 * SS, 30 * SS], fill=PALETTE["white"])
    draw.ellipse([31 * SS, 22 * SS, 41 * SS, 30 * SS], fill=PALETTE["white"])
    # head + hair
    draw.ellipse([16 * SS, 7 * SS, 32 * SS, 23 * SS], fill=PALETTE["skin"])
    draw.chord([13 * SS, 3 * SS, 35 * SS, 25 * SS], 160, 380, fill=PALETTE["ink"])
    draw.ellipse([13 * SS, 5 * SS, 22 * SS, 17 * SS], fill=PALETTE["ink"])
    draw.ellipse([26 * SS, 5 * SS, 35 * SS, 17 * SS], fill=PALETTE["ink"])
    # ribbon
    draw.polygon([(21 * SS, 3 * SS), (17 * SS, 0), (27 * SS, 2 * SS)], fill=PALETTE["red"])
    draw.polygon([(21 * SS, 3 * SS), (19 * SS, -1 * SS), (14 * SS, 1 * SS)], fill=PALETTE["red"])
    # eyes
    draw.rectangle([20 * SS, 13 * SS, 22 * SS, 15 * SS], fill=PALETTE["ink"])
    draw.rectangle([26 * SS, 13 * SS, 28 * SS, 15 * SS], fill=PALETTE["ink"])
    # gohei / ofuda sparkles
    draw.line([(36 * SS, 26 * SS), (43 * SS, 16 * SS)], fill=PALETTE["cream"], width=2 * SS)
    draw.rectangle([41 * SS, 12 * SS, 46 * SS, 18 * SS], fill=PALETTE["white"])
    out = finish(layer, 48, 56)
    return out


def make_fairy() -> Image.Image:
    layer = new_layer(40, 40)
    draw = ImageDraw.Draw(layer)
    # wings
    draw.polygon([(12 * SS, 18 * SS), (1 * SS, 8 * SS), (4 * SS, 24 * SS), (13 * SS, 25 * SS)],
                 fill=(120, 230, 255, 170))
    draw.polygon([(28 * SS, 18 * SS), (39 * SS, 8 * SS), (36 * SS, 24 * SS), (27 * SS, 25 * SS)],
                 fill=(120, 230, 255, 170))
    draw.polygon([(12 * SS, 24 * SS), (3 * SS, 30 * SS), (9 * SS, 33 * SS), (14 * SS, 28 * SS)],
                 fill=(120, 230, 255, 120))
    draw.polygon([(28 * SS, 24 * SS), (37 * SS, 30 * SS), (31 * SS, 33 * SS), (26 * SS, 28 * SS)],
                 fill=(120, 230, 255, 120))
    # body dress
    draw.ellipse([12 * SS, 18 * SS, 28 * SS, 36 * SS], fill=PALETTE["cyan_dark"])
    draw.polygon([(14 * SS, 25 * SS), (26 * SS, 25 * SS), (30 * SS, 36 * SS), (10 * SS, 36 * SS)],
                 fill=PALETTE["cyan"])
    # head
    draw.ellipse([14 * SS, 8 * SS, 26 * SS, 21 * SS], fill=PALETTE["skin"])
    draw.chord([13 * SS, 6 * SS, 27 * SS, 20 * SS], 180, 360, fill=(200, 250, 255, 255))
    draw.rectangle([17 * SS, 13 * SS, 19 * SS, 15 * SS], fill=PALETTE["ink"])
    draw.rectangle([21 * SS, 13 * SS, 23 * SS, 15 * SS], fill=PALETTE["ink"])
    # antenna spark
    draw.line([(20 * SS, 6 * SS), (20 * SS, 2 * SS)], fill=PALETTE["cyan"], width=SS)
    draw.ellipse([18 * SS, 0, 22 * SS, 3 * SS], fill=PALETTE["white"])
    return finish(layer, 40, 40)


def make_boss() -> Image.Image:
    layer = new_layer(96, 96)
    draw = ImageDraw.Draw(layer)
    # aura
    draw.ellipse([2 * SS, 2 * SS, 94 * SS, 94 * SS], outline=(255, 80, 120, 60), width=2 * SS)
    # bat wings (translucent)
    wing = (150, 40, 120, 200)
    draw.polygon([(38 * SS, 40 * SS), (2 * SS, 18 * SS), (10 * SS, 44 * SS), (4 * SS, 66 * SS),
                  (30 * SS, 52 * SS), (38 * SS, 58 * SS)], fill=wing)
    draw.polygon([(58 * SS, 40 * SS), (94 * SS, 18 * SS), (86 * SS, 44 * SS), (92 * SS, 66 * SS),
                  (66 * SS, 52 * SS), (58 * SS, 58 * SS)], fill=wing)
    # spear-like arms
    draw.line([(30 * SS, 46 * SS), (10 * SS, 76 * SS)], fill=PALETTE["gold"], width=2 * SS)
    draw.line([(66 * SS, 46 * SS), (86 * SS, 76 * SS)], fill=PALETTE["gold"], width=2 * SS)
    # dress
    draw.polygon([(36 * SS, 42 * SS), (60 * SS, 42 * SS), (70 * SS, 88 * SS), (26 * SS, 88 * SS)],
                 fill=PALETTE["red_dark"])
    draw.polygon([(36 * SS, 42 * SS), (60 * SS, 42 * SS), (64 * SS, 62 * SS), (32 * SS, 62 * SS)],
                 fill=PALETTE["red"])
    draw.polygon([(40 * SS, 46 * SS), (56 * SS, 46 * SS), (52 * SS, 66 * SS), (44 * SS, 66 * SS)],
                 fill=PALETTE["white"])
    # head + hair
    draw.ellipse([38 * SS, 22 * SS, 58 * SS, 44 * SS], fill=PALETTE["skin"])
    draw.chord([36 * SS, 18 * SS, 60 * SS, 46 * SS], 175, 365, fill=(196, 216, 255, 255))
    draw.ellipse([34 * SS, 22 * SS, 44 * SS, 36 * SS], fill=(196, 216, 255, 255))
    draw.ellipse([52 * SS, 22 * SS, 62 * SS, 36 * SS], fill=(196, 216, 255, 255))
    # hat
    draw.polygon([(33 * SS, 24 * SS), (63 * SS, 24 * SS), (58 * SS, 17 * SS), (38 * SS, 17 * SS)],
                 fill=PALETTE["purple_dark"])
    draw.ellipse([44 * SS, 12 * SS, 52 * SS, 20 * SS], fill=PALETTE["red"])
    # eyes
    draw.rectangle([43 * SS, 32 * SS, 46 * SS, 35 * SS], fill=PALETTE["red"])
    draw.rectangle([50 * SS, 32 * SS, 53 * SS, 35 * SS], fill=PALETTE["red"])
    return finish(layer, 96, 96)


def make_portrait(name: str) -> Image.Image:
    width, height = 128, 160
    layer = new_layer(width, height)
    draw = ImageDraw.Draw(layer)
    if name == "reimu":
        hair, outfit, accent = PALETTE["ink"], PALETTE["white"], PALETTE["red"]
    else:
        hair, outfit, accent = (196, 216, 255, 255), PALETTE["white"], PALETTE["red_dark"]
    # shoulders
    draw.polygon([(10 * SS, 160 * SS), (28 * SS, 108 * SS), (100 * SS, 108 * SS), (118 * SS, 160 * SS)],
                 fill=outfit)
    draw.polygon([(44 * SS, 112 * SS), (84 * SS, 112 * SS), (92 * SS, 160 * SS), (36 * SS, 160 * SS)],
                 fill=accent)
    # neck
    draw.rectangle([56 * SS, 96 * SS, 72 * SS, 116 * SS], fill=PALETTE["skin"])
    # head
    draw.ellipse([38 * SS, 34 * SS, 90 * SS, 104 * SS], fill=PALETTE["skin"])
    # hair
    draw.chord([32 * SS, 24 * SS, 96 * SS, 110 * SS], 170, 370, fill=hair)
    draw.ellipse([30 * SS, 44 * SS, 52 * SS, 110 * SS], fill=hair)
    draw.ellipse([78 * SS, 44 * SS, 100 * SS, 110 * SS], fill=hair)
    if name == "reimu":
        draw.polygon([(58 * SS, 30 * SS), (48 * SS, 12 * SS), (68 * SS, 26 * SS)], fill=PALETTE["red"])
        draw.polygon([(64 * SS, 30 * SS), (80 * SS, 14 * SS), (72 * SS, 34 * SS)], fill=PALETTE["red"])
    else:
        draw.polygon([(42 * SS, 24 * SS), (64 * SS, 16 * SS), (86 * SS, 24 * SS), (80 * SS, 34 * SS),
                      (48 * SS, 34 * SS)], fill=PALETTE["purple_dark"])
        draw.ellipse([54 * SS, 12 * SS, 66 * SS, 22 * SS], fill=PALETTE["red"])
    # eyes
    eye = PALETTE["red"] if name == "reimu" else PALETTE["red"]
    draw.ellipse([50 * SS, 66 * SS, 60 * SS, 78 * SS], fill=eye)
    draw.ellipse([68 * SS, 66 * SS, 78 * SS, 78 * SS], fill=eye)
    draw.ellipse([53 * SS, 69 * SS, 57 * SS, 75 * SS], fill=PALETTE["ink"])
    draw.ellipse([71 * SS, 69 * SS, 75 * SS, 75 * SS], fill=PALETTE["ink"])
    # mouth
    draw.line([(58 * SS, 88 * SS), (70 * SS, 88 * SS)], fill=(150, 40, 60, 255), width=SS)
    # neon rim
    draw.arc([34 * SS, 28 * SS, 100 * SS, 112 * SS], 200, 340, fill=(255, 120, 160, 120), width=2 * SS)
    return finish(layer, width, height)


def make_bg_clouds() -> Image.Image:
    width, height = 256, 256
    layer = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    rng = random.Random(20240601)
    for _ in range(46):
        x = rng.randrange(0, width)
        y = rng.randrange(0, height)
        rx = rng.randrange(20, 70)
        ry = rng.randrange(10, 34)
        color = rng.choice([(168, 96, 255, 34), (255, 128, 214, 26), (88, 160, 255, 24)])
        for dx in (-width, 0, width):
            for dy in (-height, 0, height):
                layer_draw = ImageDraw.Draw(layer)
                layer_draw.ellipse([x + dx - rx, y + dy - ry, x + dx + rx, y + dy + ry], fill=color)
    layer = layer.filter(ImageFilter.GaussianBlur(10))
    return layer


def make_bg_trees() -> Image.Image:
    width, height = 256, 256
    layer = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    rng = random.Random(99173)
    for i in range(14):
        x = int((i + 0.5) * width / 14 + rng.randrange(-8, 8))
        trunk_w = rng.randrange(5, 13)
        base_y = height
        top_y = rng.randrange(10, 80)
        color = (10, 4, 22, 235) if i % 3 else (20, 8, 38, 235)
        for dx in (-width, 0, width):
            pts = [(x + dx - trunk_w, base_y), (x + dx - trunk_w * 0.4, top_y),
                   (x + dx + trunk_w * 0.4, top_y), (x + dx + trunk_w, base_y)]
            ImageDraw.Draw(layer).polygon(pts, fill=color)
            for b in range(5):
                by = top_y + rng.randrange(0, 150)
                bx = x + dx + rng.randrange(-40, 40)
                br = rng.randrange(6, 20)
                ImageDraw.Draw(layer).ellipse([bx - br, by - br, bx + br, by + br], fill=color)
    # glowing lanterns / fireflies
    for _ in range(24):
        x = rng.randrange(0, width)
        y = rng.randrange(20, height)
        r = rng.randrange(1, 3)
        for dx in (-width, 0, width):
            ImageDraw.Draw(layer).ellipse([x + dx - r, y - r, x + dx + r, y + r],
                                          fill=(255, 120, 140, 190))
    return layer.filter(ImageFilter.GaussianBlur(1.2))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", default=str(DEFAULT_OUT))
    args = parser.parse_args()
    out = pathlib.Path(args.out)
    out.mkdir(parents=True, exist_ok=True)

    assets = {
        "player_reimu": make_player(False),
        "player_reimu_focus": make_player(True),
        "enemy_fairy": make_fairy(),
        "boss_remilia": make_boss(),
        "portrait_reimu": make_portrait("reimu"),
        "portrait_remilia": make_portrait("remilia"),
        "bullet_orb_red": make_orb(20, (255, 70, 90, 255)),
        "bullet_orb_blue": make_orb(18, (90, 170, 255, 255)),
        "bullet_orb_purple": make_orb(18, (190, 110, 255, 255)),
        "bullet_arrow_pink": make_arrow(26, 12),
        "bullet_player": make_orb(12, (255, 190, 230, 255)),
        "bg_clouds": make_bg_clouds(),
        "bg_trees": make_bg_trees(),
    }
    total = 0
    for name, image in assets.items():
        path = out / f"{name}.png"
        image.save(path, optimize=True)
        size = path.stat().st_size
        total += size
        print(f"{path.name:26s} {image.width:4d}x{image.height:<4d} {size / 1024.0:7.1f} KiB")
    print(f"total {total / 1024.0:.1f} KiB")
    if total > 2 * 1024 * 1024:
        raise SystemExit("error: generated textures exceed the 2 MiB budget")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
