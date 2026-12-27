#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Render the PLACEHOLDER ORBVERSE icon set (Pillow only).

PLACEHOLDER: a plain geometric mark (accent #0E7AFF ring + dot on a #1E1E1E
rounded square). It will be replaced by the user's real logo; when that
arrives, swap the drawing code (or render from branding/icons/source/*.svg)
and re-run this script. Output goes to branding/overlay/, which
scripts/apply_orbverse.py copies over the same paths in the Chromium tree.
"""

from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
OVERLAY = ROOT / 'branding' / 'overlay' / 'chrome' / 'app' / 'theme'
PREVIEW = ROOT / 'branding' / 'icons' / 'png'

BG = (0x1E, 0x1E, 0x1E, 255)
ACCENT = (0x0E, 0x7A, 0xFF, 255)
SS = 8  # supersampling factor


def render(size):
    big = size * SS
    img = Image.new('RGBA', (big, big), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    draw.rounded_rectangle((0, 0, big - 1, big - 1), radius=int(big * 0.22), fill=BG)
    margin = big * 0.2
    ring = max(big * 0.09, SS)
    draw.ellipse((margin, margin, big - margin, big - margin), outline=ACCENT, width=int(ring))
    dot = big * 0.13
    cx = cy = big / 2
    draw.ellipse((cx - dot, cy - dot, cx + dot, cy + dot), fill=ACCENT)
    return img.resize((size, size), Image.LANCZOS)


# Target path (relative to chrome/app/theme) -> pixel size. Only files that
# exist upstream at the pinned Chromium version are listed.
PNGS = {
    'chromium/product_logo_16.png': 16,
    'chromium/product_logo_24.png': 24,
    'chromium/product_logo_48.png': 48,
    'chromium/product_logo_64.png': 64,
    'chromium/product_logo_128.png': 128,
    'chromium/product_logo_256.png': 256,
    'default_100_percent/chromium/product_logo_16.png': 16,
    'default_100_percent/chromium/product_logo_32.png': 32,
    'default_200_percent/chromium/product_logo_16.png': 32,
    'default_200_percent/chromium/product_logo_32.png': 64,
    'chromium/win/tiles/Logo.png': 600,
    'chromium/win/tiles/SmallLogo.png': 176,
}
ICO = 'chromium/win/chromium.ico'
ICO_SIZES = [16, 24, 32, 48, 64, 256]


def main():
    for rel, size in PNGS.items():
        out = OVERLAY / rel
        out.parent.mkdir(parents=True, exist_ok=True)
        render(size).save(out, optimize=True)
    ico = OVERLAY / ICO
    ico.parent.mkdir(parents=True, exist_ok=True)
    render(256).save(ico, sizes=[(s, s) for s in ICO_SIZES])
    PREVIEW.mkdir(parents=True, exist_ok=True)
    for size in (16, 32, 48, 256):
        render(size).save(PREVIEW / 'placeholder_{}.png'.format(size), optimize=True)
    print('wrote', len(PNGS) + 1, 'overlay files')


if __name__ == '__main__':
    main()
