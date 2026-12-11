#!/usr/bin/env python3
"""Render legacy launcher PNGs from the adaptive source SVGs.

Composites ic_launcher_background.svg under ic_launcher_foreground.svg,
crops the center 72x72 of the 108x108 viewport (x 18..90, y 18..90),
then writes a rounded-square ic_launcher.png and a circular
ic_launcher_round.png at the five legacy densities.

Requires cairosvg and pillow:
    python3 hosts/android/app/icon-src/render_legacy_pngs.py
"""

import io
from pathlib import Path

import cairosvg
from PIL import Image, ImageChops, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
SRC = Path(__file__).resolve().parent
RES = ROOT / "src" / "main" / "res"
DENSITIES = {
    "mipmap-mdpi": 48,
    "mipmap-hdpi": 72,
    "mipmap-xhdpi": 96,
    "mipmap-xxhdpi": 144,
    "mipmap-xxxhdpi": 192,
}
# Corner radius as a fraction of the bitmap side. 20% is a rounded square,
# not a circle (a circle would be 50%).
ROUNDED_SQUARE_RADIUS = 0.20
RENDER = 108 * 16


def render(name: str) -> Image.Image:
    raw = cairosvg.svg2png(
        bytestring=(SRC / name).read_bytes(),
        output_width=RENDER,
        output_height=RENDER,
    )
    return Image.open(io.BytesIO(raw)).convert("RGBA")


def crop_center(image: Image.Image) -> Image.Image:
    side = image.width
    start = round(18 / 108 * side)
    end = round(90 / 108 * side)
    return image.crop((start, start, end, end))


def mask(size: int, circular: bool) -> Image.Image:
    scale = 4
    big = size * scale
    layer = Image.new("L", (big, big), 0)
    draw = ImageDraw.Draw(layer)
    if circular:
        draw.ellipse((0, 0, big - 1, big - 1), fill=255)
    else:
        radius = big * ROUNDED_SQUARE_RADIUS
        draw.rounded_rectangle((0, 0, big - 1, big - 1), radius=radius, fill=255)
    return layer.resize((size, size), Image.Resampling.LANCZOS)


def apply_mask(image: Image.Image, alpha: Image.Image) -> Image.Image:
    out = image.copy()
    alpha_band = out.getchannel("A")
    out.putalpha(ImageChops.multiply(alpha_band, alpha))
    return out


def main() -> None:
    full = render("ic_launcher_background.svg")
    full.alpha_composite(render("ic_launcher_foreground.svg"))
    center = crop_center(full)
    for folder, size in DENSITIES.items():
        scaled = center.resize((size, size), Image.Resampling.LANCZOS)
        out_dir = RES / folder
        out_dir.mkdir(parents=True, exist_ok=True)
        apply_mask(scaled, mask(size, circular=False)).save(out_dir / "ic_launcher.png")
        apply_mask(scaled, mask(size, circular=True)).save(out_dir / "ic_launcher_round.png")
        print(f"{folder}: {size}px")


if __name__ == "__main__":
    main()
