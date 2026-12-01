#!/usr/bin/env python3
"""Generate the Designer application icon (PNG + Windows ICO).

The icon art is intentionally generated so the repository stays free of binary
blobs: edit the drawing code below (or replace the generated files with your own
artwork — same file names, same sizes — and skip this script).

Outputs (consumed by designer/CMakeLists.txt and designer/resources/app.rc):
  designer/resources/icons/app.png    256x256 RGBA, also the Qt window icon
  designer/resources/icons/app.ico    16/24/32/48/64/128/256, Windows .exe icon

Usage:
  python scripts/make_app_icon.py
"""

from __future__ import annotations

import math
import pathlib

from PIL import Image, ImageDraw, ImageFilter

ROOT = pathlib.Path(__file__).resolve().parents[1]
ICON_DIR = ROOT / "designer" / "resources" / "icons"

# Drawn at 4x and downsampled for smooth edges.
SCALE = 4
SIZE = 256
CANVAS = SIZE * SCALE

BACKDROP_TOP = (27, 23, 48, 255)      # deep indigo
BACKDROP_BOTTOM = (58, 33, 74, 255)   # plum
RING_COLORS = [
    (255, 107, 196, 255),   # pink bullets
    (99, 168, 255, 255),    # cyan bullets
    (255, 204, 102, 255),   # gold bullets
]
SHIP_COLOR = (244, 246, 251, 255)


def rounded_mask(size: int, radius: int) -> Image.Image:
    mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, size - 1, size - 1), radius=radius, fill=255)
    return mask


def vertical_gradient(size: int, top: tuple[int, int, int, int],
                      bottom: tuple[int, int, int, int]) -> Image.Image:
    gradient = Image.new("RGBA", (1, size))
    for y in range(size):
        t = y / max(1, size - 1)
        gradient.putpixel((0, y), tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(4)))
    return gradient.resize((size, size), Image.BILINEAR)


def bullet_ring(draw: ImageDraw.ImageDraw, center: tuple[int, int], radius: float, count: int,
                dot: float, color: tuple[int, int, int, int], phase: float) -> None:
    for index in range(count):
        angle = phase + (2.0 * math.pi * index) / count
        x = center[0] + math.cos(angle) * radius
        y = center[1] + math.sin(angle) * radius
        draw.ellipse((x - dot, y - dot, x + dot, y + dot), fill=color)


def build() -> Image.Image:
    icon = Image.new("RGBA", (CANVAS, CANVAS), (0, 0, 0, 0))
    backdrop = vertical_gradient(CANVAS, BACKDROP_TOP, BACKDROP_BOTTOM)
    icon.paste(backdrop, (0, 0), rounded_mask(CANVAS, int(CANVAS * 0.22)))

    draw = ImageDraw.Draw(icon)
    center = (CANVAS // 2, int(CANVAS * 0.44))
    # Three danmaku rings, each rotated a little so the pattern reads as motion.
    bullet_ring(draw, center, CANVAS * 0.30, 14, CANVAS * 0.017, RING_COLORS[0], phase=0.10)
    bullet_ring(draw, center, CANVAS * 0.21, 10, CANVAS * 0.014, RING_COLORS[1], phase=0.45)
    bullet_ring(draw, center, CANVAS * 0.12, 6, CANVAS * 0.012, RING_COLORS[2], phase=0.80)

    # Player ship: a small bright triangle under the rings.
    ship_top = int(CANVAS * 0.66)
    ship_bottom = int(CANVAS * 0.90)
    half_width = int(CANVAS * 0.10)
    draw.polygon(
        [
            (CANVAS // 2, ship_top),
            (CANVAS // 2 + half_width, ship_bottom),
            (CANVAS // 2 - half_width, ship_bottom),
        ],
        fill=SHIP_COLOR,
    )
    # Soft glow behind the ship so it separates from the rings on light desktops.
    glow = Image.new("RGBA", (CANVAS, CANVAS), (0, 0, 0, 0))
    ImageDraw.Draw(glow).polygon(
        [
            (CANVAS // 2, ship_top - CANVAS * 0.02),
            (CANVAS // 2 + half_width * 1.6, ship_bottom + CANVAS * 0.02),
            (CANVAS // 2 - half_width * 1.6, ship_bottom + CANVAS * 0.02),
        ],
        fill=(160, 210, 255, 90),
    )
    glow = glow.filter(ImageFilter.GaussianBlur(CANVAS * 0.02))
    icon = Image.alpha_composite(icon, glow)
    return icon


def main() -> None:
    ICON_DIR.mkdir(parents=True, exist_ok=True)
    icon = build()
    png = icon.resize((SIZE, SIZE), Image.LANCZOS)
    png.save(ICON_DIR / "app.png")
    # Pillow writes a multi-size ICO when `sizes` is given.
    icon.resize((256, 256), Image.LANCZOS).save(
        ICON_DIR / "app.ico",
        sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)],
    )
    print(f"wrote {ICON_DIR / 'app.png'} and {(ICON_DIR / 'app.ico')}")


if __name__ == "__main__":
    main()
