# Orbverse branding

* `icons/source/` - the Orbverse logo: `orbverse-icon.svg` (the mark),
  pre-rendered PNGs (16-512), the multi-size `orbverse.ico`, and the
  wordmark (`orbverse-wordmark-{dark,light}`; "dark" = light text for dark
  backgrounds).
* `render_logo_icons.py` - renders every icon file in `overlay/` from
  `icons/source/` (Pillow only). Re-run it after changing the logo. It
  replaces the old placeholder renderer `scripts/make_icons.py`.
* `overlay/` - files copied over the same paths in the Chromium tree by
  `scripts/apply_orbverse.py` (only existing files are replaced; the patch
  check verifies every target exists and is not pruned). Covers the product
  logos (16-256, 100 %/200 %), `chromium.ico` and `app_list.ico`, the Windows
  Start tiles, the WebUI SVG logo, the 22 px mono mark, and the wordmark
  images.

Text branding (product name "Orbverse", install directory, ProgIDs) is in
`patches/orbverse/branding/`.
