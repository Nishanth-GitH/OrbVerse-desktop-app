#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Render the MSIX visual assets from the approved logo (Pillow only).

Source: branding/icons/source/orbverse-<size>.png (transparent, the mark has
about 10 % padding of its own). Output: packaging/msix/Assets/, committed, so
the Windows build needs no Pillow. Re-run after changing the logo.

Every asset is written at the scales the Store asks for (100, 125, 150, 200,
400 %), the Square44x44Logo also at the taskbar/Start target sizes (plated and
unplated), plus one unqualified file per asset as a fallback in case
resources.pri cannot be built (see build_msix.py).
"""

from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
SRC = ROOT / 'branding' / 'icons' / 'source'
OUT = HERE / 'Assets'
RENDERED = [16, 24, 32, 48, 64, 128, 256, 512]
SCALES = [100, 125, 150, 200, 400]
TARGET_SIZES = [16, 24, 32, 48, 256]

# name -> (width, height at scale 100, logo height as a fraction of height)
ASSETS = {
    'Square44x44Logo': (44, 44, 1.0),
    'StoreLogo': (50, 50, 1.0),
    'Square150x150Logo': (150, 150, 0.62),
    'Wide310x150Logo': (310, 150, 0.62),
    'SmallTile': (71, 71, 0.70),
    'LargeTile': (310, 310, 0.50),
}
FALLBACK_SCALE = 200


def logo(size):
    for s in RENDERED:
        if s >= size:
            img = Image.open(SRC / 'orbverse-{}.png'.format(s)).convert('RGBA')
            break
    else:
        img = Image.open(SRC / 'orbverse-512.png').convert('RGBA')
    if img.size != (size, size):
        img = img.resize((size, size), Image.LANCZOS)
    return img


def render(width, height, fraction):
    canvas = Image.new('RGBA', (width, height), (0, 0, 0, 0))
    side = max(1, int(round(height * fraction)))
    mark = logo(side)
    canvas.paste(mark, ((width - side) // 2, (height - side) // 2), mark)
    return canvas


def scaled(value, scale):
    return int(round(value * scale / 100.0))


def expected_files():
    """Every file name make_assets writes (used by the tests)."""
    names = []
    for name in ASSETS:
        names.append(name + '.png')
        names += ['{}.scale-{}.png'.format(name, s) for s in SCALES]
    for t in TARGET_SIZES:
        names.append('Square44x44Logo.targetsize-{}.png'.format(t))
        names.append('Square44x44Logo.targetsize-{}_altform-unplated.png'.format(t))
    return sorted(names)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for old in OUT.glob('*.png'):
        old.unlink()
    for name, (width, height, fraction) in ASSETS.items():
        for s in SCALES:
            render(scaled(width, s), scaled(height, s), fraction).save(
                OUT / '{}.scale-{}.png'.format(name, s), optimize=True)
        render(scaled(width, FALLBACK_SCALE), scaled(height, FALLBACK_SCALE),
               fraction).save(OUT / '{}.png'.format(name), optimize=True)
    for t in TARGET_SIZES:
        img = render(t, t, 1.0)
        img.save(OUT / 'Square44x44Logo.targetsize-{}.png'.format(t), optimize=True)
        img.save(OUT / 'Square44x44Logo.targetsize-{}_altform-unplated.png'.format(t),
                 optimize=True)
    print('wrote', len(list(OUT.glob('*.png'))), 'files to', OUT)


if __name__ == '__main__':
    main()
