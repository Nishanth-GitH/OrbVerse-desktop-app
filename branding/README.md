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

  Since the branding sweep (docs/M1-IMPLEMENTATION.md "Branding sweep") it
  also writes the HTML/PDF document and "search from anywhere" icons
  (`chromium_doc.ico`, `chromium_pdf.ico`, `omnibox_everywhere.ico`) and
  the product logo vector icons (`components/vector_icons/chromium/
  product*.icon`, the omnibox `chrome_product.icon`, `product_old.icon`,
  `product_chrome_refresh_old.icon` and `ui/message_center/.../
  product_old.icon`): the address bar's internal-page chip, infobars,
  prompts and notifications show the Orbverse mark instead of Chromium's.
  Since the second branding pass (docs/BRANDING.md) the installer's own
  icons too: `chrome/installer/mini_installer/mini_installer.ico` (the
  file users run) and `chrome/installer/setup/setup.ico` (a generic box
  upstream) are the app ICO.
* `rebrand.json` - the string files `scripts/rebrand.py` rewrites after the
  patch series: "Chromium" becomes "Orbverse" in user-visible message text
  (Chromium project credits, "The Chromium Authors" and ChromiumOS are
  kept) and the matching translations in every `.xtb` get the new grit ids.
  The `"chrome"` lists name the messages where Chromium's own text says
  "Chrome" (task manager, infobars, Settings, address bar suggestions):
  "Chrome" becomes "Orbverse" there too; Google product names stay.

Text branding (product name "Orbverse", install directory, ProgIDs) is in
`patches/orbverse/branding/`; copyright, company and the About page's link
to the open-source licences in `patches/orbverse/branding2/`; every other
user-visible "Chromium" is handled by `rebrand.json`. The full list of what
is rebranded and what keeps "Chromium" on purpose: docs/BRANDING.md.
