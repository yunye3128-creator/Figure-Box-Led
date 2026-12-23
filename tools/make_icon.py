#!/usr/bin/env python3
"""Build the ShowBox console icon (.ico + PNG previews) from tools/icon/source.png.

Usage:
    python tools/make_icon.py

Requires Pillow (and numpy is optional): the source is a rounded-square tile on a
flat white background; the background is flood-filled from the corners, the tile
is cropped and re-centred on a transparent square, then exported as
tools/icon/ShowBox.ico (16-256 px) and tools/icon/ShowBox.png (512 px).
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

HERE = Path(__file__).resolve().parent / "icon"
SRC = HERE / "source.png"
ICO = HERE / "ShowBox.ico"
PNG = HERE / "ShowBox.png"

ICO_SIZES = [(256, 256), (128, 128), (64, 64), (48, 48), (40, 40), (32, 32), (24, 24), (16, 16)]
PADDING = 0.03  # transparent margin around the tile on the square canvas
BG_THRESHOLD = 200  # luminance above this counts as background (source bg is 255)


def build_alpha(rgb):
    """Return an L-mode alpha mask that keeps the rounded tile and drops white bg."""
    bg = Image.new("L", rgb.size, 0)
    px = rgb.load()
    w, h = rgb.size
    bg_px = bg.load()
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y]
            if (r * 299 + g * 587 + b * 114) // 1000 >= BG_THRESHOLD:
                bg_px[x, y] = 255
    # Flood-fill the background from the four corners so enclosed bright pixels
    # (the light beam / cyan rim inside the tile) stay opaque.
    for corner in ((0, 0), (w - 1, 0), (0, h - 1), (w - 1, h - 1)):
        if bg.getpixel(corner) == 255:
            ImageDraw.floodfill(bg, corner, 128, thresh=0)
    alpha = bg.point(lambda v: 0 if v == 128 else 255)
    # Drop the one pixel of white-blended fringe, then feather the edge.
    alpha = alpha.filter(ImageFilter.MinFilter(3))
    alpha = alpha.filter(ImageFilter.GaussianBlur(1.0))
    return alpha


def main():
    rgb = Image.open(SRC).convert("RGB")
    alpha = build_alpha(rgb)
    rgba = rgb.copy()
    rgba.putalpha(alpha)

    bbox = alpha.point(lambda v: 255 if v > 8 else 0).getbbox()
    if not bbox:
        raise SystemExit("icon source has no opaque tile")
    tile = rgba.crop(bbox)
    tw, th = tile.size
    side = int(round(max(tw, th) / (1 - 2 * PADDING)))
    canvas = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    canvas.paste(tile, ((side - tw) // 2, (side - th) // 2), tile)

    master = canvas.resize((512, 512), Image.LANCZOS)
    master.save(PNG)
    canvas.resize((256, 256), Image.LANCZOS).save(ICO, format="ICO", sizes=ICO_SIZES)
    print("tile bbox", bbox, "->", ICO.name, [s[0] for s in ICO_SIZES], "and", PNG.name)


if __name__ == "__main__":
    main()
