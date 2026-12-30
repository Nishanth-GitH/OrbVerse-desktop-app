#!/usr/bin/env python3
# Copyright (c) 2026 The Orbverse Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Render the Orbverse icon set into branding/overlay/ from the real logo.

Source: branding/icons/source/ (orbverse-icon.svg plus pre-rendered PNGs at
16/24/32/48/64/128/256/512 and orbverse.ico, exported from the same SVG).
Each target size uses the closest pre-rendered PNG at or above that size and
downsamples it with Lanczos, so small sizes keep the hand-checked renders.

Output paths mirror the Chromium tree; scripts/apply_orbverse.py copies them
over the same files after the ungoogled-chromium patches. Supersedes the
placeholder renderer scripts/make_icons.py.

Needs Pillow. Run: python3 branding/render_logo_icons.py
"""

from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
SRC = HERE / 'icons' / 'source'
OVERLAY = HERE / 'overlay' / 'chrome' / 'app' / 'theme'
RENDERED = [16, 24, 32, 48, 64, 128, 256, 512]

# Target path (relative to chrome/app/theme) -> pixel size. Only files that
# exist upstream at the pinned Chromium version (checked by
# scripts/check_patches.py, "overlay ok" lines).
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
}
# Windows Start menu tiles (VisualElementsManifest): logo with padding, so
# the mark sits inside the tile like other apps' tiles.
TILES = {
    'chromium/win/tiles/Logo.png': (600, 0.62),
    'chromium/win/tiles/SmallLogo.png': (176, 0.70),
}
ICO = 'chromium/win/chromium.ico'
# Same multi-size ICO for the app launcher shortcut icon, the HTML / PDF
# document icons of the file associations (OrbverseHTM / OrbversePDF ProgIDs)
# and the "search from anywhere" shortcut icon (chrome_exe.rc).
EXTRA_ICOS = ['chromium/win/app_list.ico', 'chromium/win/chromium_doc.ico',
              'chromium/win/chromium_pdf.ico', 'chromium/win/omnibox_everywhere.ico']
# The installer's icons (mini_installer.exe, the file users run, and
# setup.exe): a generic box upstream, the Orbverse mark here. Paths from the
# tree root.
INSTALLER_ICOS = ['chrome/installer/mini_installer/mini_installer.ico',
                  'chrome/installer/setup/setup.ico']
# Vector logo used by WebUI (chrome://theme/current-channel-logo etc.).
SVGS = ['chromium/product_logo.svg', 'chromium/product_logo_animation.svg']
# Wordmark images: (path, canvas size, variant). "dark" = light text for dark
# backgrounds. The wordmark is fitted inside the upstream canvas size.
WORDMARKS = [
    ('theme', 'default_100_percent/chromium/product_logo_name_22.png', (97, 22), 'light'),
    ('theme', 'default_100_percent/chromium/product_logo_name_22_white.png', (97, 22), 'dark'),
    ('theme', 'default_200_percent/chromium/product_logo_name_22.png', (194, 44), 'light'),
    ('theme', 'default_200_percent/chromium/product_logo_name_22_white.png', (194, 44), 'dark'),
    ('components', 'default_100_percent/chromium/product_logo.png', (171, 32), 'light'),
    ('components', 'default_200_percent/chromium/product_logo.png', (342, 64), 'light'),
]
COMPONENTS = HERE / 'overlay' / 'components' / 'resources'
MONO = 'chromium/product_logo_22_mono.png'
# Chromium product logo vector icons (tinted by the caller): the internal-page
# chip of the address bar (omnibox::kChromeProductIcon /
# kProductChromeRefreshOldIcon), infobars, permission and default-browser
# prompts (vector_icons::kProductIcon / kProductRefreshIcon), notifications.
# Path (relative to the tree) -> the upstream canvas size, kept so callers
# that draw an icon at its canvas size keep their size.
VECTOR_ICONS = {
    'components/vector_icons/chromium/product.icon': 24,
    'components/vector_icons/chromium/product_refresh.icon': 24,
    'components/omnibox/browser/vector_icons/chrome_product.icon': 24,
    'components/omnibox/browser/vector_icons/product_old.icon': 32,
    'components/omnibox/browser/vector_icons/product_chrome_refresh_old.icon': 15,
    'ui/message_center/vector_icons/product_old.icon': 96,
}


def source_for(size):
    for s in RENDERED:
        if s >= size:
            return Image.open(SRC / 'orbverse-{}.png'.format(s)).convert('RGBA')
    return Image.open(SRC / 'orbverse-512.png').convert('RGBA')


def render(size):
    img = source_for(size)
    if img.size != (size, size):
        img = img.resize((size, size), Image.LANCZOS)
    return img


def render_tile(size, fraction):
    inner = render(int(round(size * fraction)))
    tile = Image.new('RGBA', (size, size), (0, 0, 0, 0))
    off = (size - inner.size[0]) // 2
    tile.paste(inner, (off, off), inner)
    return tile


def render_wordmark(canvas, variant):
    src = Image.open(SRC / 'orbverse-wordmark-{}-transparent.png'.format(variant)).convert('RGBA')
    scale = min(canvas[0] / src.size[0], canvas[1] / src.size[1])
    size = (max(1, int(src.size[0] * scale)), max(1, int(src.size[1] * scale)))
    mark = src.resize(size, Image.LANCZOS)
    out = Image.new('RGBA', canvas, (0, 0, 0, 0))
    out.paste(mark, (0, (canvas[1] - size[1]) // 2), mark)
    return out


def render_mono(size):
    # Single-colour (white) silhouette of the mark, alpha from the logo.
    alpha = render(size).getchannel('A')
    out = Image.new('RGBA', (size, size), (255, 255, 255, 0))
    out.putalpha(alpha)
    return out


def vector_icon(canvas):
    """The Orbverse mark (orbverse-icon.svg, 120 x 120) as a Chromium .icon:
    a 310 degree ring (radius 42, stroke 12) ending in a dot (radius 10).
    The SVG cuts the ring with a mask around the dot; .icon has no masks, so
    the ring ends where the mask would cut it (its round cap clear of the
    dot). Coordinates are scaled from a 24 px grid to the canvas."""
    import math  # pylint: disable=import-outside-toplevel
    k = canvas / 24.0
    cx = cy = 12.0
    radius, stroke = 8.4, 2.4
    dot_x, dot_y, dot_r = 16.2, 4.726, 2.0
    gap = math.degrees(2 * math.asin((2.6 + stroke / 2) / 2 / radius))
    start, end = -10.0, 300.0 - gap

    def point(deg):
        rad = math.radians(deg)
        return cx + radius * math.cos(rad), cy + radius * math.sin(rad)

    def num(v):
        text = '{:.2f}'.format(v * k).rstrip('0').rstrip('.')
        return text + 'f' if '.' in text else text

    (x0, y0), (x1, y1) = point(start), point(end)
    return '\n'.join([
        '// Copyright 2026 The Orbverse Project. All rights reserved.',
        '// Use of this source code is governed by a BSD-style license that can be',
        '// found in the LICENSE file.',
        '//',
        '// Orbverse logo (branding/icons/source/orbverse-icon.svg), generated by',
        '// branding/render_logo_icons.py. Replaces the Chromium logo.',
        '',
        'CANVAS_DIMENSIONS, {},'.format(canvas),
        'STROKE, {},'.format(num(stroke)),
        'MOVE_TO, {}, {},'.format(num(x0), num(y0)),
        'ARC_TO, {r}, {r}, 0, 1, 1, {x}, {y},'.format(r=num(radius), x=num(x1), y=num(y1)),
        'NEW_PATH,',
        'CIRCLE, {}, {}, {}'.format(num(dot_x), num(dot_y), num(dot_r)),
        '',
    ])


def main():
    for rel, size in PNGS.items():
        out = OVERLAY / rel
        out.parent.mkdir(parents=True, exist_ok=True)
        render(size).save(out, optimize=True)
    for rel, (size, fraction) in TILES.items():
        out = OVERLAY / rel
        out.parent.mkdir(parents=True, exist_ok=True)
        render_tile(size, fraction).save(out, optimize=True)
    # The designer's multi-size ICO (16..256) is used as-is.
    ico = OVERLAY / ICO
    ico.parent.mkdir(parents=True, exist_ok=True)
    ico.write_bytes((SRC / 'orbverse.ico').read_bytes())
    for rel in EXTRA_ICOS:
        (OVERLAY / rel).write_bytes((SRC / 'orbverse.ico').read_bytes())
    for rel in INSTALLER_ICOS:
        out = HERE / 'overlay' / rel
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes((SRC / 'orbverse.ico').read_bytes())
    for rel in SVGS:
        (OVERLAY / rel).write_text((SRC / 'orbverse-icon.svg').read_text())
    for root, rel, canvas, variant in WORDMARKS:
        out = (OVERLAY if root == 'theme' else COMPONENTS) / rel
        out.parent.mkdir(parents=True, exist_ok=True)
        render_wordmark(canvas, variant).save(out, optimize=True)
    render_mono(22).save(OVERLAY / MONO, optimize=True)
    for rel, canvas in VECTOR_ICONS.items():
        out = HERE / 'overlay' / rel
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(vector_icon(canvas))
    print('wrote', len(PNGS) + len(TILES) + 2 + len(EXTRA_ICOS) + len(INSTALLER_ICOS) +
          len(SVGS) + len(WORDMARKS) + len(VECTOR_ICONS), 'overlay files')


if __name__ == '__main__':
    main()
