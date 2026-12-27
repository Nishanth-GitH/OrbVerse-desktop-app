# M1 implementation: the Orbverse UI as Chromium patches

Base: ungoogled-chromium 159.0.8154.112-1 (Chromium 159.0.8154.112).
Apply order: ungoogled-chromium, ungoogled-chromium-windows, then
`patches/series` (Orbverse). Every patch below applies cleanly with
`python3 scripts/check_patches.py` (dry run and real apply on the pinned
sources with the ungoogled hunks applied first). **None of it has been
compiled yet**: the first CI build is the compile check (see "Risks").

Design sources: `design/pictures/*.png`, `design/pictures-new/*.png`,
`docs/DESIGN.md`.

## Patches

| Patch | What it does | Files | Design screens |
|---|---|---|---|
| `branding/0001-branding-file.patch` | BRANDING: product "Orbverse", company "The Orbverse Project" (casing changed from the M0 "ORBVERSE") | `chrome/app/theme/chromium/BRANDING` | — |
| `branding/0002-product-name-strings.patch` | `IDS_PRODUCT_NAME` / short name "Orbverse" | `chrome/app/chromium_strings.grd` | About |
| `branding/0003-install-modes-names.patch` | Install dir `%LOCALAPPDATA%\Orbverse`, app name/id, ProgIDs `OrbverseHTM`/`OrbversePDF` | `chrome/install_static/chromium_install_modes.h` | — |
| `theme/0001-color-mixer.patch` | One Orbverse colour mixer (dark + light) | `chrome/browser/ui/color/chrome_color_mixers.cc` | Foundations, every screen |
| `ui/0001-layout-metrics.patch` | Tab row 40, address row 44, bar 36 fully round, 32 px buttons, 16/14 px icons, 18 px menu/prompt corners | `chrome/browser/ui/layout_constants.cc`, `chrome/browser/ui/views/chrome_layout_provider.cc` | Foundations (Size), Main |
| `ui/0002-pill-tabs.patch` | Detached 12 px pill tabs (also the active tab), max 220 wide, 4 px gap | `chrome/browser/ui/tabs/tab_style.cc`, `chrome/browser/ui/views/tabs/common/horizontal_tab_style_views.cc` | Main, Groups, SeveralTabs |
| `ui/0003-menus.patch` | Menu rows 32 high, 10 px row highlight, 8 px gap instead of separator lines | `ui/views/controls/menu/menu_config.cc`, `menu_config_win.cc` | Menu, Menus |
| `omnibox/0001-centred-address-bar.patch` | Safari-style centred domain, glide on focus/blur, reload/stop inside the bar, 2 px load line | `location_bar_view.{h,cc}`, `toolbar_view.{h,cc}`, `frame/browser_view.cc` | AddressBar, AddrCentred, AddrHover, AddrSliding, AddrFocused, AddrLoading, AddrNewTab, AddrNotSecure |
| `omnibox/0002-lock-icon.patch` | Lock icon on secure pages (user decision) instead of "tune" | `components/omnibox/browser/location_bar_model_util.cc` | AddrCentred, SiteSecure |
| `webui/0001-shared-styles.patch` | Shared WebUI styles: no cards, no lines, 44 px rows, 704 px pages, Geist font stack, hover/press fades | `ui/webui/resources/cr_elements/cr_shared_vars.css`, `ui/webui/resources/css/text_defaults_md.css` | Settings, History, Downloads, Bookmarks, Extensions |

Non-patch branding: `branding/overlay/` (23 files) rendered by
`branding/render_logo_icons.py` from `branding/icons/source/` (the real
logo; the placeholder is gone). Overlay targets: product logos 16-256 at
100 %/200 %, `win/chromium.ico`, `win/app_list.ico`, Windows Start tiles
(`Logo.png`, `SmallLogo.png`), `product_logo.svg` and
`product_logo_animation.svg` (WebUI logo), `product_logo_22_mono.png`,
`product_logo_name_22(_white).png` and `components/resources/.../product_logo.png`
(wordmark). `scripts/make_icons.py` (placeholder) is superseded and can be
deleted.

## How each part works

### Colour pipeline (`theme/0001`)

`AddOrbverseColorMixer()` is called in `AddChromeColorMixers()` after every
Chrome mixer and the native (Windows) mixer, before custom themes and app
controllers. ColorProvider resolves references through the *last* mixer, so
overriding the Material `kColorSys*` tokens there re-colours everything that
derives from them (dialogs, buttons, toggles, and WebUI's `--color-sys-*`
variables). Chrome ids whose Material mapping does not fit are set directly:

* frame, tab strip, toolbar, bookmarks bar, side panel: `base`;
* active tab, address bar at rest: `fill`; hovered tab and hovered bar:
  50 % fill + 50 % sel; focused bar, selected rows: `sel`;
* menus, bubbles, dialogs, omnibox popup, hover card, find bar, tooltips:
  `pop`;
* text `ink`, secondary text and icons `dim`, disabled/off `off`;
* every separator, divider, outline, toolbar top/bottom line: transparent;
* prominent button: `ink` on `base` (no accent colour); focus ring `ink`;
* selection: `ink` at 26 % over `sel`;
* not secure `caution`, error/live `live`;
* the nine tab group colours (strip, context menu, bookmarks bar, dialog).

Skipped for installed themes, high contrast and forced colours. The
Customize-Chrome "browser colour" seed is ignored on purpose (the design has
no accent); a window-tint setting (DESIGN: SettingsColour) is future work.

### Layout (`ui/0001`, `ui/0002`, `ui/0003`)

* `kTabHeight` 36 + 1 overlap with `kTabStripPadding` 4 gives a 41 px strip
  (40 visible) with a 32 px pill 4 px from the top.
* `TOOLBAR_INTERIOR_MARGIN` 2/8/6/8 around the 36 px bar gives the 44 px
  address row (DESIGN: padding `0 8 6`). The bar radius already comes from
  `Emphasis::kMaximum` (height / 2).
* `kToolbarButtonHeight` 32, `TOOLBAR_BUTTON` insets 8, icon 16.
* Tabs: `HorizontalTabStyleViews::GetPath()` uses Chromium's own detached
  rounded-rect branch (used for hover/selection) for the active tab and its
  border, so there are no folder flares; top radius 12, width 220, separator
  margin 1 (separators transparent) gives the 4 px gap.
* Menus: rows ≥ 32 px, row highlight radius 10, separators are an 8 px gap;
  menu and dialog corners 18 (`ChromeLayoutProvider`).

### Safari-style address bar (`omnibox/0001`, `omnibox/0002`)

State machine in `LocationBarView` (`OrbverseShouldCenter()`): centred when
the omnibox is not focused, has no user input, no keyword mode, no
permission chip, and either shows a URL or is empty with a hint. Popup
windows and the full-WebUI omnibox are excluded.

* Centred: a label shows the host without `www.` (IDN-decoded; other schemes
  show the normal steady-state text) centred on the whole bar together with
  the location icon (lock, or the triangle + "Not secure" label). The
  textfield's own text is faded out through a temporary layer; the labels
  let clicks through to the textfield. The location icon is moved to the top
  of the z-order so clicking the centred lock opens page info.
* Focus (click, Ctrl+L): `orbverse_center_animation_` (gfx::SlideAnimation,
  180 ms, FAST_OUT_SLOW_IN) glides icon and domain to the left edge while the
  rest of the address (dim) fades in; at the end the textfield (Chromium's
  own select-all; Ctrl+L also un-elides to the full URL) takes over and its
  layer is dropped so text keeps subpixel AA.
* Blur: the reverse glide. Tab switches and navigations snap (no glide).
* Reload/Stop: 26 × 26 round button, 14 px icon, right-most inside the bar,
  hidden while editing; switched by `BrowserView::UpdateReloadStopState()`.
  The toolbar reload button is hidden but kept (state plumbing, shortcuts).
* Load line: `OrbverseLoadProgressLine` (toolbar child ignored by the flex
  layout) is 2 px high under the address bar at the bottom of the address
  row; follows `WebContentsObserver::LoadProgressChanged()`.
* Lock: `location_bar_model::GetSecurityVectorIcon()` returns
  `vector_icons::kLockIcon` for SECURE.

Not done: "Esc blurs the bar" (Esc reverts as in Chromium; a click on the
page re-centres), the right-click "Always show full address" item and the
Settings "Address bar: Centred | Full address" switch (DESIGN 2.1), the
private-window mark before the lock (AddrPrivate), live/status icons
reserving space on the left so the domain stays exactly centred.

### WebUI (`webui/0001`)

Shared variables only, so every cr_elements page changes at once: no card
background/shadow, transparent separators and hairlines, 44 px rows, 704 px
centred pages, 12 px card radius. Font stack `'Geist', 'Segoe UI Variable
Text', <platform default>` at 13 px. Colours already come from the mixer.

## Animations

Respect for reduced motion everywhere: Views code checks
`gfx::Animation::ShouldRenderRichAnimation()` (false when Windows "Animation
effects" are off); CSS uses `@media (prefers-reduced-motion: no-preference)`.

| Where | Animation | Duration / easing | Source |
|---|---|---|---|
| Address bar focus / blur | domain + icon glide centre ↔ left; path fades in/out; textfield text cross-fades | 180 ms, FAST_OUT_SLOW_IN | `omnibox/0001` |
| Load line | width glides between progress values; fades out on stop | 200 ms EASE_OUT; fade 220 ms EASE_OUT | `omnibox/0001` |
| WebUI controls (links, buttons, toggles, rows, menu items) | background/colour fade on hover/press | 120 ms ease-out (opacity 150 ms) | `webui/0001` |
| Address bar hover | background fade fill → hover mix | 200 ms (Chromium `hover_animation_`) | native, colours from mixer |
| Tabs: open/close width, reorder while dragging, hover fill fade, active fill | Chromium tab strip animations (unchanged; they now animate the pill) | Chromium defaults (~200 ms) | native |
| Tab hover card | fade/slide-in | Chromium default | native |
| Toolbar/menu buttons, menu rows | ink-drop hover/press fades | Chromium default (~150 ms) | native |
| Toggles | thumb glide | Chromium default | native |
| Side panel | open/close width glide | Chromium default | native |
| Menus, bubbles | Windows shows them with the OS fade where enabled | OS | native |

Not tuned yet (candidates for M2): bubble/menu "fade + 4–8 px slide" (Views
bubbles have no built-in slide; would need `views::AnimationBuilder` on the
widget layer in `BubbleDialogDelegateView`), omnibox popup fade-in, WebUI
list add/remove transitions.

## Decisions

* **Product name**: "Orbverse" (exact casing) in BRANDING, strings and
  install modes. `package.py` output names still say `ORBVERSE_` (build glue,
  not touched here).
* **Fonts**: Views keeps the Windows UI font (Segoe UI). Bundling Geist for
  Views is not sound right now: Chromium on Windows draws text through
  Skia's DirectWrite font manager, which only sees installed fonts.
  `AddFontMemResourceEx` / `AddFontResourceEx(FR_PRIVATE)` fonts are GDI-only
  and invisible to it; using Geist would need a custom DirectWrite font
  collection inside Skia's font manager (deep patch, high rebase cost).
  WebUI pages use Geist when the face is installed locally, else
  Segoe UI Variable. Bundling Geist as a WebUI resource (woff2 +
  `@font-face`) is feasible later, but the current tooling cannot add new
  files: `scripts/check_patches.py` fetches every touched path from upstream
  (fails on `/dev/null` new files) and `apply_orbverse.py` only overwrites
  existing files. When that is extended, ship
  `geist/package/dist/fonts/*.woff2` with its OFL-1.1 licence
  (`design/licences/Geist.txt` already holds the text) and add the faces to
  `text_defaults_md.css`. No font binaries are shipped in M1, so no licence
  file is added to the build yet.
* **orbverse:// alias**: feasible but not contained, so not done. It needs a
  new standard scheme (`ChromeContentClient::AddAdditionalSchemes`), a
  `BrowserURLHandler` rewrite pair (orbverse → chrome and back for display),
  URL fixer support so typing `orbverse://settings` works, WebUI
  `WebUIConfig` origin checks that compare against `chrome://`, and omnibox
  display. About 5–8 files across content/chrome/components, several of them
  churn-heavy. Recommend a dedicated M2 patch.
* **No new source files**: every code change lives in existing files
  because of the tooling limit above (the colour mixer is a function in
  `chrome_color_mixers.cc`, the load line a class in `toolbar_view.cc`).
* **Search engine**: untouched (undecided).
* **Vertical tabs / side panel**: untouched; Chromium 159's native vertical
  tab strip and side panel position settings remain (tabs on top by default).

## Remaining from the design

* App menu items and order per Menu.png/More.png (New tab, New window,
  Private window | History, Downloads, Bookmarks, Passwords, Extensions |
  Zoom | Find, Print, More | Settings) and "Incognito" → "Private" strings
  (`app_menu_model.cc` is also patched by ungoogled; do as its own patch).
* Lucide icons for toolbar/tabs/menus (`.icon` conversion).
* New tab page per NewTab.png (an empty `base` page): replace the stock NTP
  with a minimal local page.
* Menu width 272 (app menu) and the omnibox popup radius 18 / 42 px offset.
* Settings structure (Appearance page rows, "Address bar" and "Tabs" rows),
  history/downloads/bookmarks list layouts beyond the shared variables,
  error pages, prompt cards (equal buttons), window-tint colours.
* orbverse:// scheme alias, Geist bundling (see Decisions).

## Risks / needs a CI compile

* Compile risks were reviewed against the 159 sources (signatures of
  `LocationBarLayout::AddDecoration`, `SetImageFromVectorIconWithColor`,
  `IconColors`, `Label::SetEnabledColor(ColorVariant)`,
  `SlideAnimation::{Reset,Show,Hide,IsShowing}`, `Tween::LinearIntValueBetween`,
  `WebContentsObserver::{LoadProgressChanged,DidStartLoading,DidStopLoading}`,
  `WebContents::GetLoadProgress`, `ColorTransform` constructors, all colour
  ids checked to exist in `color_id.h` / `chrome_color_id.h`). Still
  unverified until CI: GN include checks (`gn check` is not run by the
  build), and that `GURL::host()` assignment to `std::string` compiles
  (works for both `std::string` and `std::string_view` returns).
* Behaviour that only a real build shows: vertical centring of tab contents
  in the 32 px pill (Chromium's content insets were not designed for it),
  whether any Chromium path re-shows the hidden toolbar reload button,
  textfield layer opacity during the glide, focus-order change from moving
  the location icon to the top of the location bar's children.
* `menu_config.cc` changes apply to every menu (context menus, comboboxes).
* The mixer makes separators transparent everywhere; a few dialogs that rely
  on a line may look less structured.
