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

Non-patch branding (see also "Branding sweep" at the end): `branding/overlay/` (23 files, 32 since the sweep) rendered by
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
  **Update 2026-12-29:** done in `extras/0022-geist-webui-font.patch`
  (docs/FEATURES-EXTRAS-PLAN.md section 3.7): one variable woff2 in
  `src-overlay/ui/webui/resources/fonts/`, `@font-face` in
  `text_defaults_md.css`, licence in `src-overlay/third_party/orbverse_geist`
  (about:credits) and NOTICE. Views still uses Segoe UI (reason above).
* **orbverse:// alias**: done in round 5 (webui/0016) as a display alias
  in 4 files, without registering a new scheme: see "Round 5 (WebUI)".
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
* Geist bundling for Views (see Decisions; WebUI pages: extras/0022). (The
  orbverse:// alias: round 5.)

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

## Round 2

Second UI pass. Same rules: every patch applies with
`python3 scripts/check_patches.py` (45 patches, no fuzz), nothing compiled
yet; new files are in `src-overlay/`.

### Patches

| Patch | What it does | Files | Design screens |
|---|---|---|---|
| `ui/0004-lucide-icons.patch` | 35 Lucide icons as Chromium vector icons (`vector_icons::kOrbverse<Name>Icon`), round stroke joins, toolbar back/forward/reload/stop/app-menu icons | `components/vector_icons/BUILD.gn`, `ui/gfx/paint_vector_icon.cc`, `toolbar/{back_forward,reload,browser_app_menu}_button.cc`; new: `src-overlay/components/vector_icons/orbverse/*.icon`, `src-overlay/third_party/orbverse_lucide/` | Icons, Main |
| `ui/0005-app-menu.patch` | App menu rows/order of Menu.png, "More" submenu of More.png, 272 wide, workspaces/profiles hook | `app_menu_model.{h,cc}`, `views/toolbar/app_menu.cc`, `generated_resources.grd` (part include); new: `src-overlay/chrome/app/orbverse_ui_strings.grdp` | Menu, More, MenuLight |
| `ui/0006-private-wording.patch` | "Private" instead of "Incognito" in English UI strings | `generated_resources.grd`, `chromium_strings.grd`, `{bookmarks,settings,settings_chromium,profiles,extensions}_strings.grdp` | Menu, Private |
| `ui/0007-menu-bubble-show-animation.patch` | Menus and bubbles fade in with a 6 px slide (150 ms ease-out) | `ui/views/controls/menu/menu_host.cc`, `ui/views/bubble/bubble_dialog_delegate_view.cc` | DESIGN 1.4 |
| `ui/0008-js-dialog-card.patch` | JS alert/confirm/prompt 320 wide, 18 padding | `javascript_tab_modal_dialog_view_views.cc` | Dialogs, Alert, Confirm, LeaveSite |
| `omnibox/0003-icons-private-mark.patch` | Lucide lock / triangle-alert / in-bar reload+stop; hat-glasses private mark before the centred lock | `location_bar_model_util.cc`, `location_bar_view.{h,cc}` | AddrCentred, AddrNotSecure, AddrPrivate |
| `omnibox/0004-full-address-setting.patch` | "Address bar: Centred \| Full address" (Settings, Appearance) + "Always show full address" item, one pref | `location_bar_view.cc`, `prefs_util.cc`, `settings_localized_strings_provider.cc`, `appearance_page.html.ts`, `generated_resources.grd` | AddrMenu, SettingsLight |
| `omnibox/0005-popup-radius.patch` | Suggestion popup corners 18 | `chrome_layout_provider.cc` | AddrTyping |
| `webui/0002-empty-new-tab-page.patch` | New tab is always the local third-party NTP, without tiles | `chrome/browser/search/search.cc`, `resources/new_tab_page_third_party/*.{html,ts}` | NewTab, NewTabLight |
| `webui/0003-error-pages.patch` | Net error pages and security interstitials in the design's error layout | `interstitial_common.css` | ErrNoSite, ErrTimeout, ErrBlocked, ErrCertDate, Offline, NotPrivate |

Series order: `ui/0004..0008` after `ui/0003`; `omnibox/0003..0005` after
`omnibox/0002` and before `adblock/0005` (which still applies unchanged:
its hunks' context in `location_bar_view.{h,cc}` was left alone);
`webui/0002..0003` after `webui/0001`.

### How each part works

**Icons.** `design/source/build.mjs` draws Lucide at `viewBox 0 0 24 24`,
`stroke-width 1.5`, round caps and joins, at 16 px (14 in the bar). The
`.icon` files keep exactly that: 24 px canvas, `STROKE, 1.5f`, absolute
commands converted from lucide-static 1.96.0 (the version in
`design/source/package-lock.json`); Chromium scales them to the requested
size, so one file serves 14, 16 and 24 px. Vector icon strokes now use round
joins (`paint_vector_icon.cc`); this only touches the few stroked Chromium
icons. Licence: `src-overlay/third_party/orbverse_lucide/{LICENSE,
README.chromium}` (ISC + the Feather MIT notice, as `design/licences/
Lucide.txt`) with a licence-only `group()` that `//components/vector_icons`
depends on, so `tools/licenses/licenses.py` puts Lucide in about:credits.
Icons in use: plus, app-window, hat-glasses, layers, users, history,
download, bookmark, key-round, puzzle, zoom-in, search, printer, ellipsis,
settings, star, list-tree, columns-2, panel-left, book-open, copy, cast,
trash-2, activity, terminal, info, arrow-left, arrow-right, rotate-cw, x,
lock, triangle-alert, globe, minus, maximize (layers/users/globe/minus/
maximize are there for workspaces, profiles, tabs and zoom; not wired yet).

**App menu.** `AppMenuModel::Build()` keeps Chromium's update / safety /
error / default-browser rows on top, then calls `OrbverseBuild()`. Rows:
New tab, New window, Private window, [hook] | History, Downloads, Bookmarks,
Passwords, Extensions | Zoom, Find in page, Print, More | Settings. History,
Bookmarks, Passwords and Extensions open their pages (no submenus, as in the
design); shortcuts come from the accelerator table. "More" reuses
`kMoreToolsMenuPlaceholder` (always enabled in `AppMenu`): Bookmark this tab,
Reading list, Search tabs, Split view, Tabs on the side / on top | Save page
as, Install as an app (`IDC_CREATE_SHORTCUT`), Reading mode, Copy link or QR
code (`IDC_QRCODE_GENERATOR`), Cast (if Media Router is on) | Delete browsing
data, Task manager, Developer tools, About Orbverse. Translate is left out.
Exit is not in the design and is gone (close the window). Chromium's menu is
still compiled and comes back with `--orbverse-classic-app-menu`. The panel
is at least 272 wide (`SubmenuView::set_minimum_preferred_width`).

**Workspaces / profiles hook (for the workspaces/profiles work).**
`app_menu_model.h`:

```cpp
using OrbverseMenuSectionHook = void (*)(AppMenuModel* model);
static void AppMenuModel::SetOrbverseWorkspacesProfilesHook(OrbverseMenuSectionHook hook);
ui::SimpleMenuModel* AppMenuModel::OrbverseAdoptSubMenu(std::unique_ptr<ui::SimpleMenuModel> submenu);
```

Register one function once at startup (e.g. from the workspaces service's
`BrowserMainExtraParts`). `OrbverseBuild()` calls it right after "Private
window" and before the gap and History (marked `ORBVERSE-HOOK(workspaces-
profiles)` in both files). The function adds the Workspaces row (layers icon,
`vector_icons::kOrbverseLayersIcon`, submenu chevron) and, when there is more
than one profile, the Profiles row (`kOrbverseUsersIcon`) with the public
`SimpleMenuModel` API, hands submenus it creates to `OrbverseAdoptSubMenu()`
so they live as long as the menu, and adds no separators. Submenu commands
go through the submenu's own delegate (or `model` as delegate, which runs
`chrome::ExecuteCommand`). No edit to `app_menu_model.cc` is needed.

**Private wording.** Scripted, word-boundary and case-preserving, only in
translatable English message text (not in `<ph>`/`<ex>`, names, descriptions
or URLs); "an Incognito" becomes "a Private". Translations are untouched.

**New tab page.** `search.cc` returns `chrome://new-tab-page-third-party` on
desktop for every regular profile before looking at the search engine, so the
Google NTP (doodles, OneGoogle bar, modules) and a search engine's remote NTP
are never used. The third-party page lost its `<cr-most-visited>` tiles; it
keeps the theme background (`kColorNewTabPageBackground` = `base`, dark and
light) and makes no requests. The centred "Search or enter address" hint is
omnibox/0001.

**Address bar.** Lucide lock / triangle-alert in `location_bar_model_util.cc`;
in-bar reload/stop use rotate-cw / x. Private windows add a 14 px
hat-glasses `ImageView` (`dim`) 6 px before the lock, part of the centred
group; it hides during the glide and returns at rest. Centring: the group is
centred on the whole bar (omnibox/0001 already did this), so live/status
icons, the adblock shield and reload on the right do not move the domain
until it would run into them. "Esc blurs and re-centres": Chromium 159
already does it (`OmniboxEditModel::OnEscapeKeyPressed()` focuses the page
when nothing is left to revert; the blur runs the glide back), so no patch.
"Full address": the existing pref `omnibox.prevent_url_elisions` (the
omnibox menu item, renamed "Always show full address") also drives a new
Settings, Appearance radio group "Address bar: Centred / Full address";
`OrbverseShouldCenter()` is false while it is on, and a pref change re-runs
`OnChanged()`. The pref is allowlisted for settingsPrivate. Popup radius 18
via `kOmniboxExpandedRadius`.

**Motion.** `OrbverseAnimateShow()` (one copy each in `menu_host.cc` and
`bubble_dialog_delegate_view.cc`): opacity 0 and a 6 px offset on the widget
layer, animated to rest in 150 ms `EASE_OUT` with `views::AnimationBuilder`.
Menus slide down, submenus only fade, bubbles slide away from their anchor.
Skipped when `ShouldRenderRichAnimation()` is false, or when the layer is
already animating or not fully opaque (bubbles with their own fade, such as
the hover card). Hiding is still instant.

**Error pages.** One CSS block at the end of `interstitial_common.css`
(loaded by `neterror.html` and `interstitial_large.html`), with
`body:not(#orbverse-error-page)` to beat the per-page sheets: Orbverse
palette (light/dark), max 480, 150 top padding, no illustrations, 24 px
caution triangle on certificate / clock / https-only / lookalike / safety
warnings (CSS mask with an inline Lucide SVG), 28/34 title, 15/23 `dim` body,
36 px `fill` pill buttons, Geist Mono 12 error code.

**JS dialogs.** 320 wide, 18 padding; corners/colours already from round 1.

### Animations added

| Where | Animation | Duration / easing | Source |
|---|---|---|---|
| Menus (app menu, context menus) | fade in + 6 px slide down; submenus fade | 150 ms ease-out | `ui/0007` |
| Bubbles (page info, permission, zoom, adblock panel, ...) | fade in + 6 px slide from the anchor | 150 ms ease-out | `ui/0007` |
| Error page buttons | hover background fade | 120 ms ease-out (none with reduced motion) | `webui/0003` |

### Still not done (after round 2)

* Tab strip icons: new-tab button `plus` and tab close `x` (14 px) still use
  Chromium icons (the icon is passed in from tab-strip code spread over
  several files); default favicon `globe`.
* Omnibox popup as a detached card 42 px under the bar top (needs
  `RoundedOmniboxResultsFrame` to stop drawing the bar cut-out); the 14 px
  `search` icon before the empty-bar hint.
* Menu/bubble hide animation (closing would have to wait), omnibox popup
  fade.
* JS dialogs: page-only scrim (`rgba(0,0,0,.45)` / `.16`) and the y = 220
  position (web-modal dialog host, `browser_view.cc`); HTTP auth and
  "Unresponsive" cards; equal permission-prompt buttons.
* Window tint (Settings, Appearance, Colour; `tones()` in
  `design/source/src/more.js`).
* Sad tab / out of memory (`sad_tab_view.cc`, ErrMemory) is Views, not
  covered by the error-page CSS.
* "Private" wording in strings outside the seven files above (components
  strings, extension and WebUI-only strings) and in translations.
* Bookmark row label "Remove bookmark" when the tab is bookmarked (static
  "Bookmark this tab" for now).

### Compile-risk hotspots (round 2)

* `app_menu_model.cc`: large new function; uses
  `tabs::VerticalTabStripStateController`, `media_router::MediaRouterEnabled`,
  `chrome::CanOpenTaskManager` exactly as elsewhere in the file. Upstream
  unit/interactive tests that expect Chromium's rows (`app_menu_model_unittest`,
  `app_menu_interactive_uitest`) will fail if built; the classic menu flag
  exists for them.
* `components/vector_icons`: 35 new `.icon` files; checked with the real
  `aggregate_vector_icons.py` at 159 (all parse). `third_party/orbverse_lucide`
  dep from a `static_library` to a `group()` (GN only).
* `menu_host.cc` / `bubble_dialog_delegate_view.cc`: `views::AnimationBuilder`
  on `Widget::GetLayer()`; on Windows that is the content window layer of
  `DesktopNativeWidgetAura` (behaviour to confirm on a real build: bubbles
  with shadows draw inside their translucent HWND).
* `location_bar_view.cc`: `views::ImageView` (new include), profile pref read
  in `OrbverseShouldCenter()`.
* `appearance_page.html.ts`: `settings-radio-group` / `controlled-radio-button`
  bound to a boolean pref by `pref-key`, as the home-page radio group does.
* Error-page CSS: the caution triangle is a `data:` SVG mask; if an
  interstitial's CSP blocks `data:` images it just does not show.

## Round 3

Third UI pass: the "Still not done (after round 2)" list plus the WebUI
page layouts. Same rules: every patch applies with
`python3 scripts/check_patches.py` (no fuzz), `python3 -m unittest discover
-s scripts -p 'test_*.py'` passes, nothing compiled yet. Patches were
written against the 159.0.8154.112 sources with the ungoogled hunks and the
earlier Orbverse patches applied (the state each patch sees in the series).
New strings went into `src-overlay/chrome/app/orbverse_ui_strings.grdp`;
no other new files.

### Patches

| Patch | What it does | Files | Design screens |
|---|---|---|---|
| `ui/0009-tab-strip-icons.patch` | New-tab `plus`, tab close `x` at 14 px, Lucide `globe` as a tab's default favicon | `horizontal_tab_strip_region_view.cc`, `tabs/tab/tab_close_button.cc` (+ `tabs/tab/BUILD.gn`), `tab_ui_helper.cc` (+ `ui/BUILD.gn`) | Main, SeveralTabs, TabMenu |
| `ui/0010-menu-bubble-hide-animation.patch` | Menus and bubbles fade out in 120 ms (aura hide animation; reduced motion: none) | `menu_host.{h,cc}`, `bubble_dialog_delegate_view.cc` | DESIGN 1.4 |
| `ui/0011-js-dialog-scrim-position.patch` | Page-only scrim colour (`.45` / `.16`), tab-modal dialogs at y = 220 | `frame/tab_modal_dialog_host.cc`, `chrome_color_mixers.cc` | Alert, Confirm, LeaveSite, SignIn |
| `ui/0012-window-tint.patch` | A picked colour tints base/fill/pop/sel (tones() amounts), dim keeps 4.5:1 | `chrome_color_mixers.cc` | SettingsColour |
| `ui/0013-sad-tab-error-layout.patch` | Sad tab / out of memory in the error-page layout and words | `sad_tab_view.cc`, `views/BUILD.gn` | Stopped, ErrMemory |
| `ui/0014-bookmark-row-label.patch` | More: "Bookmark this tab" / "Remove bookmark" (and it removes) | `app_menu_model.cc` | More |
| `ui/0015-private-wording-components.patch` | "Private" in `ui_strings.grd` and six components strings parts | `ui/strings/ui_strings.grd`, `components/{error_page,history_clusters,new_or_sad_tab,page_info,payments,security_interstitials}_strings.grdp` | Private |
| ~~`omnibox/0006-popup-detached-card.patch`~~ (removed, first build fixes) | Suggestion popup as a separate card 42 px under the bar top | `omnibox/rounded_omnibox_results_frame.cc`, `omnibox/full_webui_omnibox_frame.cc` | Typing, AddrTyping |
| `omnibox/0007-empty-hint-search-icon.patch` | 14 px Lucide `search` before the empty-bar hint | `location_bar_view.cc` | AddrNewTab |
| `webui/0005-shared-controls.patch` | Switches 36 x 22 (16 px knob), 24/32 page titles, no toolbar logo, `fill` search pills | `cr_toggle.css`, `cr_toolbar.css`, `cr_shared_vars.css` | Settings, History, Extensions |
| `webui/0006-settings-layout.patch` | 960 layout: 170 px section list next to the page, plain section list, 24/32 section titles, 28 between sets | `settings_ui.css`, `settings_menu.css`, `settings_section.css` | Settings, SettingsPrivacy, SettingsLight |
| `webui/0007-history-layout.patch` | 704 px page, 44 px rows, `sel` row hover, plain section list | `history/{shared_vars,history_item,side_bar}.css` | History, HistoryEmpty |
| `webui/0008-downloads-layout.patch` | One 704 px column of plain two-line rows (48, radius 12) | `downloads/{manager,item}.css` | Downloads, DownloadsEmpty |
| `webui/0009-bookmarks-layout.patch` | 704 px column, 44 px rows, radius 12, `sel` hover/picked | `bookmarks/{list,item}.css` | Bookmarks, BookmarksEmpty |
| `webui/0010-extensions-layout.patch` | Single 704 px column of rows instead of a card grid | `extensions/{item_list,item}.css` | Extensions |
| `webui/0011-internal-pages-shared-layout.patch` | Shared look of the testing/internal pages via `text_defaults.css` | `ui/webui/resources/css/text_defaults.css` | PagesMap, Version, Graphics |

Series order: `ui/0009..0015` after `ui/0008`, `omnibox/0006..0007` after
`omnibox/0005` (before `adblock/0005`, which still applies unchanged),
`webui/0005..0011` after `webui/0004`. Later series (security, adblock,
workspaces, profiles) apply unchanged on top.

### How each part works

**Tab strip icons.** `HorizontalTabStripRegionView` passes
`vector_icons::kOrbversePlusIcon` to `NewTabButton` (16 px from
`TabStripControlButton::kIconSize`). `TabCloseButton::UpdateIcon()` uses
`kOrbverseXIcon` at 14 px (touch UI keeps its larger size). The default
favicon comes from `TabUIHelper::GetDefaultFavicon()`; it is now a vector
icon model of `kOrbverseGlobeIcon` in the inactive-tab foreground colour
(`dim`), which compares equal by value. Other surfaces (bookmarks,
history WebUI, `chrome://favicon`) keep Chromium's default favicon PNG. The
vertical tab strip's new-tab button keeps Chromium's icon.

**Detached suggestion popup.** Both popup implementations (Views
`OmniboxPopupViewViews` and the WebUI `OmniboxPopupPresenter`) place the
widget by insetting the location bar bounds by
`RoundedOmniboxResultsFrame::GetLocationBarAlignmentInsets()` and size the
part above the results with `kLocationBarHeight + insets.height()`. The
insets are now `TLBR(-42, 0, 42 - barHeight + 6, 0)`: the widget starts
42 px under the bar top, is exactly as wide as the bar, and the
"non-result section" becomes the card's 6 px top padding. The cut-out view
(`TopBackgroundView`) no longer paints the transparent hole. The full
WebUI omnibox (draws its own input; off by default) keeps Chromium's
insets.

**Empty-bar search icon.** `LocationBarView::GetLocationIcon()` returns a
14 px `kOrbverseSearchIcon` in `kColorOmniboxTextDimmed` while the bar is
empty, unfocused and nothing is being typed; omnibox/0001 already centres
the location icon with the hint. Focus/typing restore Chromium's icon (the
search engine's favicon, then match icons).

**Fade-out.** Right after a menu or bubble widget is created, its content
window gets the aura FADE visibility animation for the hide transition only
(`wm::SetWindowVisibilityAnimation{Type,Transition,Duration}`, 120 ms).
`DesktopWindowTreeHostWin::Close()` hides the content window and destroys
the HWND only when that animation ends, so `Widget::Close()` already waits.
`MenuHost::DestroyMenuHost()` used to `Hide()` the HWND first; when it will
fade (visible, rich animations on, not deferred) it now leaves hiding to
`Close()`. `Widget::Hide()` stays instant (tab hover card). Reduced motion:
the transition is `ANIMATE_NONE`. The show animation (ui/0007) is no longer
pre-empted by aura's default show animations for menus, since the
transition excludes "show".

**Scrim and dialog position.** Chromium 159 already shows the contents
scrim of `ContentsContainerView` (page area only) while a tab is blocked by
a tab-modal dialog (`ScrimViewController`); the mixer now sets
`kColorSysStateScrim` to `rgba(0,0,0,.45)` dark / `.16` light (the
window-modal scrim uses it too). `TabModalDialogHost::GetDialogYCoordinate()`
puts tab-modal dialogs 136 px into the page (y = 220 with the 84 px rows),
moving up only as much as a tall dialog needs, never above Chromium's
position; the stacked-split bottom tab keeps Chromium's rule. This applies
to every tab-modal dialog (JS dialogs, HTTP auth, beforeunload, and others
such as print preview, which is tall and so stays near the top).

**Window tint.** `AddOrbverseColorMixer()` copies the palette and, when
`ColorProviderKey::user_color` is set with source `kAccent`, mixes the hue
into base (7 % dark / 6 % light), fill (10 %), pop (8 % / 2 %) and sel
(3.5 % / 8 %), then raises `dim` to 4.5:1 against base and fill. The colour
is picked in Chromium's own colour picker (Customize ..., "Colour", reached
from Settings, Appearance); "Grayscale" and no colour keep the monochrome
palette. A custom Settings "Colour" page as drawn in SettingsColour.png is
not built.

**Sad tab.** `SadTabView` now draws the error-page layout: `base`
background, a 416 px column (480 with padding) centred 150 px under the
address row, no illustration, 28/34 medium title, 15/23 `dim` body, a tonal
(`fill`) pill button on the left and the bare exit code in Geist Mono 12
under it ("Out of memory" for OOM). Words: "This page stopped" / "It ran
out of memory or hit a bug. Your other tabs are fine." and "This page ran
out of memory" / "Close a few tabs, then reload it. Your other tabs are
fine.". ungoogled-chromium already removes the help link.

**Bookmark row.** `AppMenuModel` is rebuilt every time the menu opens, so
`OrbverseBuild()` picks "Remove bookmark" when
`BookmarkTabHelper::is_starred()` is true for the active tab; executing it
then removes every bookmark of the page (`bookmarks::RemoveAllBookmarks`)
instead of opening the edit bubble.

**Private wording.** Same script rules as ui/0006, applied to
`ui/strings/ui_strings.grd` and the components strings parts that mention
Incognito; noun uses read "private windows". `action_synonym_strings.grdp`
keeps "incognito" as a menu-search word.

**WebUI.** CSS only, appended at the end of each sheet so the upstream
rules stay untouched:
* shared (`cr_elements`): switch 36 x 22 / 16 px knob, on `ink`+`base`,
  off `off`+`pop`, no ripple; toolbar title 24/32 medium `ink`, no logo;
  search pills `fill`;
* settings: `--settings-menu-width: 170px`, the list sits 56 px left of a
  734 px page and both are centred (`#container { justify-content:
  center }`), plain section names (`dim`, current `ink`, no icons, no
  pill), section titles 24/32, 28 px between sets; the narrow drawer is
  Chromium's;
* history / downloads / bookmarks / extensions: 704 px column, plain rows
  (44, or 48 for two-line rows), 12 px corners, `sel` under the pointer,
  secondary text `dim`; the extensions card grid becomes a single column;
* internal pages: `text_defaults.css` (linked by the non-Lit testing pages)
  gets Geist, `base`/`ink` for light and dark, a centred column at most
  960 wide, 24/32 titles, Geist Mono code, no lines. Lit-based internal
  pages get the cr_elements styles from webui/0001 and webui/0005.

### Animations added

| Where | Animation | Duration / easing | Source |
|---|---|---|---|
| Menus, bubbles (closing) | fade out | 120 ms (aura FADE); none with reduced motion | `ui/0010` |

### Still not done (after round 3)

* Row structure the CSS cannot change: History's "Open" / "x" buttons and
  two-line rows with the host under the title, the Settings page's own
  in-page search field (Chromium's toolbar search stays at the top),
  Extensions' "Details" text link, segmented "Mode / Tabs" picks
  (Settings.png): would need TS/HTML patches to each page.
* `orbverse://pages` (InternalPages.png) and the `orbverse://` alias: done
  in round 5 (WebUI).
* A Settings "Colour" page with the nine hues (SettingsColour.png): the
  tint works through Chromium's colour picker.
* Omnibox popup fade-in; HTTP auth and "Unresponsive" card layouts; equal
  permission-prompt buttons.
* Vertical tab strip new-tab button icon; default favicon outside the tab
  strip (bookmarks bar, history page).
* "Private" in translations (.xtb) and in strings inside TS/HTML.

### Compile-risk hotspots (round 3)

* `menu_host.cc` / `bubble_dialog_delegate_view.cc`: new `ui/wm` include
  under `USE_AURA` (`//ui/wm` is already a dep of `//ui/views` on aura);
  behaviour to confirm on Windows: the HWND stays up for 120 ms after a
  menu closes (clicks there during the fade are eaten).
* `menu_host.h`: new member `orbverse_fade_out_` (header shared by all
  menu code; trivial bool).
* `rounded_omnibox_results_frame.cc`: `location_bar_` marked
  `[[maybe_unused]]` (only the non-Aura path still reads it); the WebUI
  popup page's own CSS was not changed (it assumed nothing about the
  cut-out, as far as the C++ shows).
* `tab_ui_helper.cc`: the old resolver function is kept with
  `[[maybe_unused]]`; new deps `//components/vector_icons` in
  `chrome/browser/ui:tab_ui_helper` and `views/tabs/tab:impl` (public
  target, no visibility list).
* `sad_tab_view.cc`: `SAD_TAB_KIND_KILLED_BY_OOM` only exists on ChromeOS
  (guarded); new dep `//chrome/app:generated_resources` in
  `views:sad_tab_view`; `FlexLayoutView::SetMinimumCrossAxisSize`,
  `Label::SetMaximumWidth`, `ui::ButtonStyle::kTonal` checked at 159.
* `app_menu_model.cc`: `bookmarks::RemoveAllBookmarks` and
  `BookmarkModelFactory` come through `//chrome/browser/ui/bookmarks`'
  public deps (`//chrome/browser/bookmarks`, `//components/bookmarks/
  browser`); `gn check` would want them as direct deps if it were run.
* `tab_modal_dialog_host.cc`, `chrome_color_mixers.cc`,
  `location_bar_view.cc`, `horizontal_tab_strip_region_view.cc`,
  `tab_close_button.cc`: small, existing APIs only.
* Upstream tests that check the old behaviour (sad tab view tests, tab
  close button size, omnibox popup bounds tests, app menu tests) will fail
  if built; CI does not build tests.

## Round 4 (Views)

Fourth UI pass: the native (Views) surfaces that were still in Chromium's
style. Owner rule for this round: surfaces that already match the design
are left alone. Same rules as before: every patch applies with
`python3 scripts/check_patches.py`, `python3 -m unittest discover -s
scripts -p 'test_*.py'` passes, nothing compiled yet. The round-4 patches
sit **at the end of `patches/series`** and are written against the state
every earlier patch leaves behind, so other lanes' context never moves
under them. New strings are in `src-overlay/chrome/app/orbverse_ui_strings.grdp`;
two new icons in `src-overlay/components/vector_icons/orbverse/`.

Central levers first (one patch changes every bubble and dialog), then a
few surfaces whose layout the design really changes.

### Patches

| Patch | What it does | Files | Design screens |
|---|---|---|---|
| `ui/0016-prompt-card-metrics.patch` | Prompt card metrics for every bubble/dialog: 18 padding, 14 gaps, second line under the title, pill buttons 14 padding / 6 apart, 34 high buttons, 32 high round fields and drop-downs; 13/20 medium titles; Lucide x close button; 12 px rounded row highlight in `HoverButton`; tonal buttons `sel`; find bar radius 22 | `chrome_layout_provider.cc`, `ui/views/bubble/bubble_frame_view.cc`, `title_origin_label.cc`, `controls/hover_button.cc`, `chrome_color_mixers.cc` | Dialogs, every prompt |
| `ui/0017-permission-prompt-equal-buttons.patch` | Permission prompts 340 wide, one row of equal `sel` buttons Block / This time / Always (or Block / Allow), 16 px request icons | `permissions/permission_prompt_bubble_base_view.cc`, `permission_prompt_bubble_one_origin_view.cc` | AskCamera, AskClipboard, AskNotify, Permission |
| `ui/0018-find-bar-pill.patch` | Find bar 44 high pill, placeholder "Find in page", no separator, Lucide chevrons / x, "No matches" | `find_bar_view.cc`, `components/vector_icons/BUILD.gn` | Find, FindNone |
| `ui/0019-zoom-bubble-card.patch` | Zoom bubble as a 300 wide card: level as title, "Only on <site>", equal "−" / "+" / "Reset" buttons | `location_bar/zoom_bubble_view.cc` | Zoom |
| `ui/0020-tab-hover-card.patch` | Hover card 18 px corners, picture first, 8 px inside the card with 12 px corners | `tabs/hovercard/tab_hover_card_bubble_view.{h,cc}` | TabPreview, Sleeping |
| `ui/0021-download-rows-no-illustrations.patch` | Download rows: 12 px rounded highlight inset 8, 2 px progress line; no header illustration in the password save/update and save-address bubbles | `download/bubble/download_bubble_row_view.cc`, `passwords/password_bubble_view_base.cc`, `autofill/save_address_profile_view.cc` | DownloadBubble, SavePassword, UpdatePassword |
| `ui/0022-autofill-dropdown.patch` | Autofill drop-down 18 px corners, 12 px row highlight | `autofill/popup/popup_base_view.cc`, `popup_row_view.cc` | Autofill |
| `ui/0023-unresponsive-card.patch` | "Page unresponsive" as a 320 wide card without the page table | `hung_renderer_view.cc` | Unresponsive |
| `ui/0024-side-panel-header.patch` | Side panel title 13/20 medium, Lucide x | `side_panel/side_panel_header_controller.cc` | SideList |

### How each part works

**Prompt card (ui/0016).** `ChromeLayoutProvider` now answers a handful of
*views* metrics itself before falling back to `LayoutProvider`:
`DISTANCE_DIALOG_CONTENT_MARGIN_{TOP,BOTTOM}_CONTROL`, `..._BOTTOM_TEXT`
and `DISTANCE_UNRELATED_CONTROL_VERTICAL` are 14 (the design's gap),
`..._TOP_TEXT` is 2 (the second line sits under the title),
`DISTANCE_RELATED_BUTTON_HORIZONTAL` 6, `DISTANCE_BUTTON_HORIZONTAL_PADDING`
14 and `DISTANCE_CONTROL_VERTICAL_TEXT_PADDING` 8. `MdTextButton` sizes
itself from the last two (`GetControlHeightForFont`), so buttons are
18 + 2 × 8 = 34 high with Segoe UI 13 and fields (Segoe UI 12) 32; the
design asks for 32 buttons, 34 permission buttons and 34 fields, so 8 is the
compromise (7 would give 32 / 30). `INSETS_DIALOG` is 18 on all sides.
`kTextfieldRadius` and `kComboboxRadius` return 18 (Skia clamps a radius
larger than half the height, so any field or drop-down is a pill, also for
`Combobox`, which asks without a size). `BubbleFrameView`'s default title
is `STYLE_BODY_3_MEDIUM` (13/20 medium) instead of Headline 4 (16), and its
close button is `kOrbverseXIcon` at 16 px in `kColorIconSecondary` (`dim`).
`CreateTitleOriginLabel()` ("site wants to …" titles of permission and
similar prompts) is 13/20 with the site name medium. `HoverButton` (page
info rows, profile menu, extensions menu, cast sinks, tab group editor
items, …) highlights a 12 px rounded rect inset 8 px from the card edges.
The mixer maps `kColorButtonBackgroundTonal` to `sel`: tonal buttons sit on
`pop` cards, where `fill` (#272727 on #242424) was nearly invisible. The
sad tab (ui/0013) also uses a tonal button and now gets `sel` on `base`
instead of `fill` (slightly brighter than the error-page CSS buttons).

**Permission prompts (ui/0017).** In the one-time branch (camera,
microphone, location, clipboard, …) the three buttons go into one
horizontal row in the order Block / This time / Always; each gets a fixed
preferred width of a third of the row (`(row − 2 × 6) / 3`), style
`kDefault` (`sel`), centred text. The labels are short Orbverse strings
(`IDS_ORBVERSE_PERMISSION_THIS_TIME`, `_ALWAYS`) and `IDS_PERMISSION_DENY`
("Block"); Chromium's per-request custom labels ("Allow while visiting the
site", …) are no longer used in this row. The two-button branch
(notifications) keeps the dialog buttons and makes both `kDefault`. Width
340. Chromium's camera/microphone device pickers stay and pick up the round
drop-downs.

**Find bar (ui/0018).** The textfield's vertical margin is 6, so the bar is
6 + 32 + 6 = 44 high; radius 22 comes from ui/0016 (`kFindBarViewRadius`).
24 characters wide (the bar comes out near the design's 320), regular
weight, placeholder "Find in page". The separator is hidden. Previous /
next / close use the new `kOrbverseChevronUpIcon`, `kOrbverseChevronDownIcon`
and `kOrbverseXIcon`. `FindBarMatchCountLabel::SetResult()` shows "No
matches" when the final result has no matches (the accessible name is
unchanged).

**Zoom bubble (ui/0019).** `Init()` builds a vertical card: the percentage
(`ZoomValue`, now created in `STYLE_BODY_3_MEDIUM` so its fixed width is
measured in the title font), "Only on <host>" (13 `dim`, `www.` stripped;
only in `ZOOM_MODE_DEFAULT`, where Chromium stores the level per host),
then a row of three `MdTextButton`s ("−", "+", "Reset", tooltips and
accessible names from Chromium's strings) with equal fixed widths. An
extension's icon button, if any, stays first in the row. `set_fixed_width(300)`
and dialog margins instead of the compact margins.

**Hover card (ui/0020).** Corner radius 18. In `TabCardView` the thumbnail
is added before the title with 8 px margins (no bottom margin; the title's
own 12 px top margin gives the gap). `ThumbnailView` paints to a layer with
12 px fast rounded corners, which clips both the target image and the
cross-fading image layer; `SetRoundedCorners()` now always rounds all four
corners of the fading layer to 12. The card's width is the preview width
plus 16 (236 with 220 px tabs). The sleeping footer line from speed/0010 is
unchanged.

**Rows and illustrations (ui/0021, ui/0022).** Download bubble rows use a
rounded highlight path (12, inset 8 px horizontally) and a 2 px progress
bar. `PasswordBubbleViewBase::SetBubbleHeader{,Lottie}()` and
`SaveAddressProfileView::AddedToWidget()` return early
(`if ((true)) return;`, upstream code kept and still compiled), so those
bubbles have no illustration. The autofill drop-down uses `kMenuRadius`
(18) for the popup and 12 for the picked row.

**Unresponsive (ui/0023).** The hung-pages `TableView` (inside its scroll
view) is still created and fed (the title, text and "Exit page(s)" label
count its rows) but hidden; `set_fixed_width(320)`.

**Side panel header (ui/0024).** Title `STYLE_BODY_3_MEDIUM`; close button
`vector_icons::kOrbverseXIcon` (`//components/vector_icons` is already a
dep of the side panel target).

### Left alone because it already matches (owner rule)

Colour mixer palette and ids (except the one tonal-button line), layout
metrics of round 1 (tab row, address row, toolbar buttons, menu / dialog
radius 18), pill tabs, menus (ui/0003, ui/0005, ui/0007, ui/0010), JS
dialog card and scrim / position (ui/0008, ui/0011; HTTP auth and
beforeunload use the same tab-modal host), the centred address bar, lock,
private mark, popup card / radius / detached position (omnibox/0001–0007),
the adblock shield and panel, the page-info "Protections" row
(security/0007), sleeping-tab visuals and hover-card line (speed/0010),
workspaces and profiles views (incl. the profile menu / picker), the
default-browser bubble, sad tab (ui/0013).

### Still not done (after round 4)

* Page info: per-permission segmented "Ask / Allow / Block" picks
  (SiteSecure.png) need a new segmented control view and wiring into
  `PermissionToggleRowView`; rows keep Chromium's toggles (with the new
  metrics and row highlight).
* One soft shadow (`0 12 48`): bubbles keep Chromium's elevation shadows
  (changing the blur changes every bubble's window insets and anchoring).
* Download toolbar button: Chromium's progress ring (drawn by the shared
  pinned-action toolbar button code) instead of the design's 2 px line;
  dangerous-download subpage gets only the shared metrics.
* Pop-up blocked bubble: Chromium's radio buttons ("Always allow" /
  "Continue blocking") and Manage / Done stay; the design has two buttons.
* Omnibox suggestion rows (Typing.png): left to the omnibox lane (the
  popup card is omnibox/0005–0006; in 159 the popup may be WebUI).
* Tab search bubble (WebUI), print preview (WebUI) and the side panel
  contents (reading list / bookmarks / history WebUI): WebUI lane.
* Saved tab groups bar, tab group editor, cast dialog, share / QR bubble,
  extensions menu and extension popup frame, save card bubble, HTTP auth:
  only the shared metrics, title style, round fields and row highlight; no
  surface-specific layout.
* Extensions menu width stays 448 (`DISTANCE_EXTENSIONS_MENU_WIDTH`).

### Compile-risk hotspots (round 4)

* `chrome_layout_provider.cc`: a `switch` on views distance metrics inside
  `GetDistanceMetric()` before the `LayoutProvider` fallback (enumerators
  of `views::DistanceMetric`, switch on `int`); behaviour: every dialog's
  spacing changes at once, so dense dialogs (certificate viewer, task
  manager, settings-like modal dialogs) need a look on the first build.
* `bubble_frame_view.cc` (`//ui/views`): uses `vector_icons::kOrbverseXIcon`
  (generated by ui/0004 in `//components/vector_icons`, already a dep and
  include of this file) and `ui::kColorIconSecondary`.
* `permission_prompt_bubble_base_view.cc`: new include
  `chrome/grit/generated_resources.h` (already used by
  `permission_prompt_base_view.cc` in the same `:impl` target), range-for
  over an initializer list of `views::MdTextButton*`; the
  `allow_always_text` / `block_text` parameters are now unused in the
  one-time branch (no `-Wunused-parameter` in Chromium).
* `zoom_bubble_view.cc`: `ZoomController::zoom_mode()`,
  `std::u16string::starts_with` (C++20), `DialogDelegate::fixed_width()`,
  `views::BoxLayoutView` setters; `CreateZoomButton()` marked
  `[[maybe_unused]]`.
* `tab_hover_card_bubble_view.cc`: `ThumbnailView` now paints to a layer
  (`Layer::SetRoundedCornerRadius`, `SetIsFastRoundedCorner`); behaviour to
  check: the cross-fade and the card's fade-in with the extra layer.
* `password_bubble_view_base.cc`, `save_address_profile_view.cc`:
  `if ((true)) { return; }` before upstream code (parentheses silence
  `-Wunreachable-code`).
* `hung_renderer_view.cc`, `popup_base_view.cc` (`views::ShapeContextTokens::kMenuRadius`
  through `ChromeLayoutProvider`'s `using` of the base overloads),
  `popup_row_view.cc`, `side_panel_header_controller.cc`,
  `download_bubble_row_view.cc`, `hover_button.cc`
  (`InstallRoundRectHighlightPathGenerator(View*, const Insets&, int)`),
  `find_bar_view.cc` (`Textfield` builder `SetPlaceholderText`): small,
  existing APIs only.
* Upstream tests that check button labels/order of permission prompts,
  the zoom bubble's children, find bar strings or hover card layout would
  fail if built; CI does not build tests.

## Round 4 (WebUI)

WebUI pass for the 2026-12-28 design update (docs/DESIGN.md section 10) and
the round 3 "Still not done" WebUI items. Same rules: every patch applies
with `python3 scripts/check_patches.py` (no fuzz; with `--subrepo-dir` for
the search lane's DEPS file), the script tests pass, nothing compiled yet.
Strings are in `src-overlay/chrome/app/orbverse_webui_strings.grdp`
(wired into `generated_resources.grd` by ntp/0001). Owner decisions applied:
Google is the default engine and opens Google's own pages (the `Results*`
screens are deferred to "Orbverse Search" v2), no accounts, the prompt box
(docs/NTP-PROMPT-BOX.md, approved 2026-12-28) replaces the plain
"Search Orbverse" field.

### Patches

| Patch | What it does | Files | Design screens |
|---|---|---|---|
| `ntp/0001-orbverse-new-tab-page.patch` | The new tab page: wordmark, prompt box, shortcuts (own / most visited), Recently closed + Tab groups, Customise (switches, backgrounds, own picture), narrow and light variants, first use | `new_tab_page_third_party.mojom`, `_ui.{h,cc}`, `BUILD.gn`, resources `BUILD.gn` / `.html` / `.ts`, `most_visited.css`, `generated_resources.grd`; src-overlay `orbverse_ntp_handler.{h,cc}`, `orbverse_ntp.{ts,css}`, `orbverse_search_box.{ts,css}`, `images/*` (official wordmarks, three backgrounds) | NewTab, NewTabFirst, NewTabCustomise, NewTabLight, NewTabNarrow, NewTabPicture, NewTabWinter, NewTabPines, NewTabOwn, ShortcutAdd, ShortcutMenu, NtpPrompt_* |
| `ntp/0002-private-new-tab-page.patch` | Private window page: wordmark, honest words, the prompt box (no list), cookies row, "who can still see" line | `incognito_tab.{html,css,js}`, `ntp_resource_cache.cc`, `ntp/BUILD.gn`; src-overlay wordmark | PrivateNewTab |
| ~~`ntp/0003-focus-page-search-bar.patch`~~ (removed 2026-12-31, owner decision) | A new tab starts with the cursor in the page's box, not the address bar | `browser_web_contents_delegate.cc` | NewTab |
| `webui/0013-settings-segmented-picks-colour-page.patch` | Mode / Tabs / Address bar / Font size / Page zoom as segmented picks; Colour row and page (nine hues drive the window tint) | `appearance_page.{html.ts,ts,css}`, `appearance_browser_proxy.ts`, `appearance_page_index.{html.ts,ts}`, `route.ts`, `router.ts`, `lazy_load.ts`, settings `BUILD.gn`, `appearance_handler.{h,cc}`, `settings_localized_strings_provider.cc`; src-overlay `orbverse_colour_page.{ts,html.ts,css}` | Settings, SettingsColour |
| `webui/0014-history-open-remove-rows.patch` | Two-line rows (title over site), "Open" and a cross | `history_item.{html.ts,ts,css}`, `history_list.ts`, `history_util.cc` | History |
| `webui/0015-extensions-details-link.patch` | One-line rows with a "Details" link and the switch | `extensions/item.css` | Extensions |

Series: all at the end (after search, ui round 4 and linkpreview), because
ntp/0001 follows the media/search part lines in `generated_resources.grd`
and webui/0013 the Settings strings of omnibox/0004, search/0006 and
linkpreview/0005.

### How each part works

**Which page.** webui/0002 already makes `chrome://new-tab-page-third-party`
the new tab page on desktop; it is local, already has the most-visited mojo
wiring and the favicon source, so the design is built there instead of a new
WebUI. A second interface pair (`OrbverseHandler` / `OrbversePage`) is
created through `PageHandlerFactory.CreateOrbverseHandler()`, added after
`CreatePageHandler` so the generated TS `browserProxyFactory` keeps pointing
at the first method; the page's TS makes both requests on one factory pipe
(the browser resets the factory receiver on every bind). The handler is
desktop-only (`#if !BUILDFLAG(IS_ANDROID)`, sources under `!is_android`).

**Prompt box.** See docs/NTP-PROMPT-BOX.md "Implementation". The component
lives in `orbverse_search_box.ts` / `.css` (src-overlay, next to the page)
and is swapped by changing only those two files and the few lines in
`orbverse_ntp.ts` that construct it.

**"+" menu (added 2026-12-28, owner approved).** See docs/NTP-PROMPT-BOX.md
"'+' menu". A "+" button before the chips opens Add images / Add files /
Create images / Canvas; the page calls `OrbverseHandler.OpenTool(OrbverseTool,
query)` and the handler builds the Google Lens / AI Mode / Gemini address
(never a URL from the renderer). The private page has the same menu as
plain links set up in `incognito_tab.js`.

**Shortcuts.** `<cr-most-visited orbverse>` keeps Chromium's behaviour (up to
10 own links or 8 most visited, add / edit / remove / drag / undo toast);
`MostVisitedPrefObserver` replaces the old "top sites only" so "Shortcuts"
and "My own | Most visited" are the NTP prefs `ntp.shortcust_visible` /
`ntp.custom_links_visible`. The real custom-link strings come from
`MostVisitedHandler::GetWebUIDataSourceDict()`. Prefetch / prerender on
hover / press are off. Tiles: 60 px, 22 px corners, the nine tab group hues
in turn at 16 % (12 % light), dark glass on pictures (CSS block scoped to
`:host([orbverse])` in `most_visited.css`). Six to a row (the component's
`containerWidth`), four under 600 px.

**Lists.** Recently closed: `TabRestoreService` TAB entries (four),
restored with `RestoreEntryById(..., kCurrentTab)`; the handler observes the
service and tells the page. Tab groups: `TabGroupSyncService::GetAllGroups()`
(four, non-empty), opened with `SavedTabGroupUtils::OpenSavedTabGroup()`.

**Customise.** Logo, prompt box, recently closed, tab groups and the
background (None, Winter, Dusk, Pines, own picture scaled to 2560 px JPEG)
are profile prefs since round 5 (webui/0018; earlier versions kept them in
the page's `localStorage` and move them once); the shortcut switches are
the NTP prefs.
Pictures set `html[orbverse-picture]`, which swaps the text to white, the
box and lists onto dark glass and the logo onto its dark plate for an own
picture (logo guide). Colours come from `chrome://theme/colors.css`
(`--color-sys-surface`, `surface3`, `surface2`, `surface5`, `on-surface`,
`on-surface-subtle`), reloaded on theme change, so dark, light and the
window tint follow.

**Private page.** Cookies from other sites are always blocked in private
windows in 159, so the switch is shown on and disabled with how to allow one
site. The page is now built on every request (cheap) so the Search URL
follows the default engine.

**Settings.** Segmented picks are plain buttons in `.orbverse-segments`
with `data-value`; handlers named `onOrbverse…Click_` (lint rule); prefs
are written with `PrefService.setPrefValue()` (`omnibox.prevent_url_elisions`,
`vertical_tabs.enabled`, `webkit.webprefs.default_font_size`), Mode through
the colour-scheme mojo handler, zoom through `settingsPrivate.setDefaultZoom`.
A font size or zoom set elsewhere is added as one more pick. Colour:
`AppearanceHandler` `getOrbverseWindowTint` / `setOrbverseWindowTint`; a
hue is `ThemeService::SetUserColorAndBrowserColorVariant(hue, kTonalSpot)`
(user colour source becomes `kAccent`, which ui/0012 tints from); Grey is
`UseDefaultTheme()`.

**History.** "Open" sets `window.location` to the entry; the cross fires
`orbverse-remove-item`, which `history_list` handles like "Remove from
history" (removeVisits, announce, remove the row). The row menu stays.

### Left alone because it already matches (owner rule)

Shared WebUI styles and controls (webui/0001, 0005), the Settings / History
/ Downloads / Bookmarks / Extensions layouts (0006–0010) beyond the items
above, internal pages (0011), error pages (0003), the Orbverse pages for
workspaces, profiles, ad blocker, speed report and welcome, the address bar
(omnibox lane), and the colour mixer / window tint maths (ui/0012). The
design's pictures for those were not changed by the update.

### Still not done (after round 4 WebUI)

* ~~Settings' own in-page search field~~, ~~"New tab page" subpage~~ and
  ~~rows in the design's order~~: done in round 5 (WebUI).
* Shortcut tiles take a hue by position, not by site; the "Shortcut menu"
  is the component's own action menu, not the design's right-click card.
* Private page: no suggestion list (by design: nothing from history), and
  the cookies switch cannot be turned off (Chromium 159).
* NTP "Most visited" undo/remove toast keeps cr-toast styling (webui/0005).
* Results*.png (Orbverse Search) deferred to v2 by the owner.

### Compile-risk hotspots (round 4 WebUI)

* `orbverse_ntp_handler.cc`: `AutocompleteController` construction
  (`AutocompleteControllerConfig` designated initialiser, provider bitmask
  from `AutocompleteProvider::Type`), `AutocompleteInput(text,
  OmniboxEventProto::NTP_REALBOX, ChromeAutocompleteSchemeClassifier)`,
  `AutocompleteMatch::IsSearchType`, `AutocompleteStopReason::kClobbered`;
  `TabRestoreService::RestoreEntryById(..., ui::mojom::WindowOpenDisposition)`;
  `SavedTabGroupUtils::OpenSavedTabGroup(BrowserWindowInterface*, ...)`;
  `tabs::TabInterface::MaybeGetFromContents`; new deps
  (`//chrome/browser/autocomplete`, `//components/omnibox/browser`,
  `//third_party/metrics_proto`, saved tab groups, sessions, net) on the
  3P NTP `:impl` target. All checked against 159 sources; a dependency
  cycle is unlikely (organizer_panel and searchbox, at the same level, use
  the same targets).
* `new_tab_page_third_party_ui.cc`: `MostVisitedPrefObserver` and
  `AddLocalizedStrings(base::DictValue)`; on Android the Orbverse handler
  header is not included, so `std::unique_ptr<OrbverseNtpHandler>` is an
  incomplete type there (desktop-only build, Android not built).
* TS (type-aware ESLint on upstream pages): `orbverse_ntp.ts`,
  `orbverse_search_box.ts` are plain DOM (no Lit templates); the Settings
  and History template edits use method listeners named `on…Click_`; tsc
  run locally against stubs only. `appearance_page.ts` drops
  `onColorSchemeModeChange_` / `onZoomLevelChange_` and the select types in
  `$`; Settings/History browser tests that use the old selects will fail if
  built (CI builds no tests). `AppearanceBrowserProxy` gained two methods,
  so `TestAppearanceBrowserProxy` (tests) no longer implements it.
* Stylelint 17.15.0 with the 159 config reports nothing for every CSS file
  touched (after `<if expr>` preprocessing for Windows).
* `browser_web_contents_delegate.cc` includes `webui_url_constants.h` with
  no new GN dep (comes through `//chrome/common` public deps).
* `ntp_resource_cache.cc` is in `domain_substitution.list`: the Google AI
  Mode URL is therefore built in `incognito_tab.js` (not listed) and in the
  overlay handler, never in that file. The same holds for the "+" menu's
  Lens / AI Mode / Gemini URLs.
* "+" menu: `OrbverseNtpHandler::OpenTool(mojom::OrbverseTool, ...)` switches
  over the four enumerators with no `default` (the generated
  `kMinValue` / `kMaxValue` alias existing values, so `-Wswitch` is
  satisfied); the TS side imports the generated `OrbverseTool` enum as a
  value from `new_tab_page_third_party.mojom-webui.js`. tsc (strict, stubs)
  passes for `orbverse_ntp.ts` / `orbverse_search_box.ts`; Stylelint 17.15
  reports nothing for `orbverse_search_box.css`. `incognito_tab.css` still
  shows upstream's `no-duplicate-selectors` (`.content`, `.icon`, `h1`) and
  the earlier Orbverse `body` block; since unmodified upstream already
  fails that rule, the file cannot be linted in the build. The new rules
  add no new findings.

## Round 5 (WebUI)

The orbverse:// alias, orbverse://pages, the remaining Settings items of
round 4 and type-aware ESLint on every Orbverse page. Same rules: every
patch applies with `python3 scripts/check_patches.py` (`--subrepo-dir` for
the search lane's DEPS file), the script tests pass, nothing compiled yet.

### Patches

| Patch | What it does | Files |
|---|---|---|
| `webui/0016-orbverse-scheme-alias.patch` | orbverse:// as another name for chrome:// | `url_fixer.cc`, `chrome_autocomplete_scheme_classifier.cc`, `location_bar_model_impl.cc`, `browser_about_handler.cc` |
| `webui/0017-orbverse-pages-list.patch` | orbverse://pages per InternalPages.png | `components/webui/chrome_urls/resources/app{.ts,.html.ts,.css}`, `chrome_urls.html` |
| `webui/0018-settings-new-tab-page.patch` | NTP switches as prefs, Settings > Appearance > New tab page, Appearance row order, "Text" heading | `browser_prefs.cc`, `prefs/BUILD.gn`, `prefs_util.cc`, NTP 3P `.mojom` / `_ui.cc` / `BUILD.gn`, settings `route.ts`, `router.ts`, `lazy_load.ts`, `BUILD.gn`, `appearance_page{,_index}.*`, `settings_localized_strings_provider.cc`; src-overlay `chrome/browser/orbverse/ntp/`, `settings/appearance_page/orbverse_new_tab_page.*`, `orbverse_ntp.ts`, `orbverse_ntp_handler.*`, strings in `orbverse_webui_strings.grdp` |
| `webui/0019-settings-search-field.patch` | "Search settings" under each page title | `settings_section.{ts,html.ts}`, `settings_subpage.{ts,html.ts}`, `settings_ui.{ts,html.ts}`, settings `BUILD.gn`; src-overlay `settings/settings_page/orbverse_search_field.*` |
| `webui/0020-welcome-mojo.patch` | chrome://welcome on Mojo (binder + deps), so ESLint runs for it | `chrome/browser/BUILD.gn`, `chrome_browser_interface_binders_webui_parts_desktop.cc`; src-overlay `ui/webui/orbverse/welcome/*` (welcome.mojom, handler, UI), `resources/orbverse/welcome/*` |

Series: one block at the very end (after speed round 3).

### How each part works

**orbverse:// alias (display only).** No scheme is registered (no
`AddAdditionalSchemes`, no `WebUIConfig` or security-policy change):
* `url_formatter::FixupURL()` treats `orbverse:` like `about:` and rewrites
  it to `chrome:`, so typed or pasted `orbverse://settings/privacy`, command
  line URLs and drag-and-drop open chrome://settings/privacy;
  `IsEquivalentScheme()` counts orbverse: and chrome: as the same, so the
  address bar's "same meaning" check accepts the shown text;
* the omnibox classifier calls `orbverse` an address (not a search);
* `LocationBarModelImpl::GetFormattedURL()` swaps the leading `chrome://`
  for `orbverse://` in the text it gives the address bar (both the steady
  and the full text). Everything that uses the URL itself is unchanged:
  history (chrome:// is never added), bookmarks, session restore, page
  info, the product icon, and copying the whole unedited address (copies
  chrome://);
* `chrome://pages` (and so `orbverse://pages`) opens chrome://chrome-urls,
  as chrome://about does; the virtual URL stays chrome://pages, so the bar
  reads orbverse://pages.
Not renamed: chrome-untrusted://, view-source:chrome://…, devtools://.

**orbverse://pages.** The chrome-urls page (upstream WebUI, Mojo) gets the
design: "Internal pages", a "Search pages" field, "For everyday use"
(Settings, History, Downloads, Bookmarks, Extensions, Passwords, Apps,
Delete browsing data, Print, Welcome, Workspaces, Profiles, Ad blocker,
Certificates, Policies, Flags, Version, Graphics; rows for pages this build
lacks are left out) and "For fixing and testing" (every other page, some
with names). Rows show orbverse:// and link to chrome://. The design's
short names that are not real hosts (orbverse://passwords, /clear,
/certificates, /tasks) are shown with their real addresses
(password-manager, settings/clearBrowserData, certificate-manager; no Task
manager page exists) because an alias host would leave the address bar
stale once those single-page apps change their path. Words are English in
the page, as upstream's were.

**New tab page prefs.** `orbverse.ntp.{logo_visible, search_box_visible,
recently_closed_visible, tab_groups_visible}` (bool, true),
`orbverse.ntp.background` (string, "none"), and
`orbverse.ntp.local_settings_migrated`. The page gets them through
loadTimeData (no flash on load), saves Customise changes with
`OrbverseHandler.SetPageSettings()` (background checked against the five
names) and follows changes from Settings or other tabs through
`OrbversePage.PageSettingsChanged()` / `ShortcutSettingsChanged()`
(`PrefChangeRegistrar` in the handler). Migration: while
`local_settings_migrated` is false, the page reads the old localStorage
keys (`orbverse.ntp.logo/search/closed/groups/background`), sends them and
removes them; the picture of one's own (`orbverse.ntp.picture`, a data URL
up to 2560 px) stays in localStorage.

**Settings > Appearance > New tab page** (`/newtab`): switch rows on the
prefs, "Shortcuts show" (My own | Most visited, `ntp.custom_links_visible`,
hidden while Shortcuts is off), Background (None | Winter | Dusk | Pines,
plus "Your own picture" while one is used) and the note. Row on the
Appearance page after Home button.

**Appearance row order** (Settings.png): Mode, Colour, Tabs (with its
vertical-tab options), Address bar, Bookmarks bar, Home button, New tab
page, page previews (hover cards); then Chromium's rows the design does not
show (tab search, saved groups, Ctrl+Tab, side panel, link preview, theme,
customise toolbar), then a "Text" heading over Font size, Customise fonts
and Page zoom. Ids, prefs and handlers are unchanged; only blocks moved.

**Search settings field.** Under every section title and every subpage
without its own search box. Typing moves the text into Chromium's toolbar
search field (which then runs the usual search and keeps the cursor), so
?search= URLs, highlighting and metrics behave as before. The fields hide
while a search runs (`settings-ui[orbverse-searching]`, via
`:host-context`), otherwise every matching section would show one.

**ESLint.** workspaces, profiles, ad blocker settings/internals and
Welcome build with type-aware ESLint again (no
`enable_type_aware_eslint_checks = false` left in Orbverse pages; the speed
report was moved by the speed lane). Fixes: icon helper functions inlined,
the ad blocker's three view functions and their local constants folded into
one template driven by small `is…_()` / getter methods, listeners renamed
`on<Context><Event>_`, the inline `@blur` arrow replaced by `onNewBlur_`,
an `async` without `await` removed, and Welcome moved from chrome.send to
welcome.mojom (it carries adblock round 3's "Block ads and trackers" row).
webui/0012's `not_needed(["is_ash_webui"])` stays: harmless when ESLint is
on and it keeps gn gen working for any future page that turns it off.
Checked with ESLint 10.2.0 + typescript-eslint 8.58.2 + the 159
`@webui-eslint` rules compiled from source, against hand-written stubs of
the cr_elements / mojo / settings modules (not Chromium's generated
tsconfig): workspaces, profiles, adblock, welcome, chrome_urls,
orbverse_new_tab_page, orbverse_search_field report nothing; tsc (strict,
same stubs) passes for them. Stylelint 17.15 reports nothing for the new or
changed CSS.

### Still not done (after round 5)

* The alias is text only: tab hover cards, page info and the history page
  still show chrome:// (they format the URL themselves). Copying the whole
  unedited address copies chrome://.
* orbverse://pages names are English only.
* The NTP page and Settings were linted against stubs, not the generated
  bindings; `settings_section` / `settings_subpage` / `settings_ui` edits
  were checked by hand.

### Compile-risk hotspots (round 5)

* `location_bar_model_impl.cc`: `std::size` on a `char16_t[]`,
  `base::StartsWith(std::u16string_view, …, INSENSITIVE_ASCII)`,
  `std::u16string::replace` (includes added). Upstream
  `location_bar_model_impl_unittest` expectations for chrome:// would
  change (tests are not built).
* `url_fixer.cc` is in `domain_substitution.list`; the hunks contain no
  domains.
* NTP: new mojom struct + methods; `OrbverseNtpHandler` implements
  `SetPageSettings(OrbversePageSettingsPtr)`; the TS uses the generated
  `OrbversePageSettings` interface (camelCase fields) and the new callback
  router members. `new_tab_page_third_party_ui.cc` includes
  `chrome/browser/orbverse/ntp/ntp_prefs.h` with a dep on the new
  `//chrome/browser/orbverse/ntp` target (base + prefs only, no cycle).
* Settings: new route `ORBVERSE_NEW_TAB` must be added to `SettingsRoutes`
  (router.ts, done); `TestAppearanceBrowserProxy`/browser tests that look
  for row order are not built.
* Welcome: `WelcomeUI` is now `ui::MojoWebUIController`; binder registered
  under `IS_WIN || IS_MAC || IS_LINUX` (the page asserts the same);
  `orbverse::welcome::mojom` does not clash with `intro`'s welcome.mojom
  (different module and path).

## Default browser

Patches `defaultbrowser/0001`-`0006`, new files in
`src-overlay/chrome/browser/orbverse/default_browser/` (policy),
`src-overlay/chrome/browser/ui/webui/orbverse/welcome/` and
`src-overlay/chrome/browser/resources/orbverse/welcome/` (Welcome page),
strings in `src-overlay/chrome/app/orbverse_default_browser_strings.grdp`.
Pictures: `design/pictures-new/DefaultBrowser.png`,
`design/pictures/Welcome.png`, Settings row from `design/source/src/kit.js`.

### When Orbverse asks (owner-approved: "never repeated or nagging")

| Where | When | What |
|---|---|---|
| Welcome page (`chrome://welcome`, first tab on first run) | first run | "Default browser" row with "Make default"; a check and "Orbverse is default" once it is |
| Startup bubble under the address bar | **at most once per install**, at the first start at least 2 days after the first check | "Open links in Orbverse?" / "Not now", "Make default" |
| Settings > Default browser | always, never pushed | "Links in other apps open in Orbverse", "Make default" |

The bubble only shows if, at that start, Orbverse is not the default, it was
never seen as the default (someone who switched away made a choice), and
"Make default" was not pressed on the Welcome page. Showing it uses it up,
whatever the answer (Not now, Make default, Esc, closing the window). There
is no reminder, so there is no "Don't ask again" button either. Chromium's
own rules (five prompts, every 14-21 days) are not used. Policy and
`--no-default-browser-check` / `--no-first-run` /
`suppress_default_browser_prompt_for_version` still switch it off as in
Chromium. State: local-state prefs `orbverse.default_browser.prompt_done`
and `orbverse.default_browser.first_check_time`
(`prompt_policy.{h,cc}`, unit test `prompt_policy_unittest.cc`).

Also off: the "Set as default" app-menu row, the taskbar-pin step that
Chromium bundles with "Make default" (bubble and Settings: "Make default"
only opens Windows Settings, nothing is pinned) and the Windows
notification Chromium sends when the user picks another default browser
(`kDefaultBrowserChangedOsNotification`). Always the bubble surface, never
the infobar or the Windows 11 modal dialog.

### How "Make default" works on Windows

Windows does not let an app make itself the default browser; the button
opens Settings and the user picks Orbverse there.

| Build | Windows 11 | Windows 10 |
|---|---|---|
| Installer, portable | `ms-settings:defaultapps?registeredAppUser=<RegisteredApplications name>` (Chromium's own code; the portable build registers itself in HKCU first) | Default apps page scrolled to "Web browser" (`page=SettingsPageAppsDefaults&target=SystemSettings_DefaultApps_Browser`) |
| MSIX (Store) | `ms-settings:defaultapps?registeredAUMID=<PackageFamilyName>!Orbverse` (`defaultbrowser/0004`) [U: confirm on the first MSIX test that this opens the package's page; otherwise Settings shows the Default apps page] | same as above |

Chromium watches the `http` UserChoice key and re-checks when it changes;
the Welcome page also re-checks when its window is focused again.

**MSIX detection** (docs/PACKAGING.md 4.3). Windows associates a packaged
app's manifest protocols and file types with generated ProgIDs
(`AppX<hash>`), never with Chromium's `OrbverseHTM…`, so Chromium said "not
default" even when it was. `defaultbrowser/0004`: a default ProgID that
starts with `AppX` and whose `HKCR\<ProgID>\Application\AppUserModelID`
equals the process's package AUMID (from `install/0001`) counts as
Orbverse. In the package, "Make default" also skips Chromium's own ProgID
registration (it would only land in the package's private hive). Without
package identity nothing changes. [U: verify on a test-signed MSIX: set
Orbverse as default in Settings, then `chrome://settings/defaultBrowser`
must say "Orbverse is your default browser".]

### Design

Bubble: 320 wide, 18 corners and the 150 ms fade/slide from the shared
bubble styling (ui/0001, ui/0007; skipped when Windows animations are off),
title 13/20 medium, one dim line, tonal "Not now" and prominent (white)
"Make default" side by side at the end, anchored under the start of the
address bar. Welcome page: one 640 column, title 24/32, dim section
heading, 44 high row, round buttons, main button at the end, Lucide
`check` (16, stroke 1.5), 150 ms fades turned off by
`prefers-reduced-motion`.

### Still not done

* Done (onboarding round): the one-page Welcome is replaced by the six-step
  first-run onboarding of docs/ONBOARDING-PLAN.md (Hello, Bring your stuff,
  Make it yours, Private by default, Open links in Orbverse, You're set), with
  the Default browser row moved to step 5 and "Block ads and trackers" to
  step 4. See "First-run onboarding" below. No search-engine step (owner).
* Ad blocker round 3 added "Block ads and trackers" (switch, on) under
  "Make it yours"; the section now always shows and only the Default
  browser row hides when Orbverse cannot be the default
  (docs/ADBLOCK-PLAN.md "Round 3").
* The Dice first-run window (`chrome://intro`, if this build ever shows it)
  has its own default-browser step; not touched.
* Chromium's separate "Pin to taskbar" infobar (shown at a later start once
  Orbverse is default, with its own limits) is unchanged.
* The Settings sidebar placement of "Default browser" (design: inside "On
  startup") is left to the Settings layout lane.

### Compile-risk hotspots

* `default_browser_bubble_dialog.cc`: `views::style::STYLE_BODY_3_MEDIUM`,
  `BoxLayout::MainAxisAlignment::kEnd`, `DialogDelegate::set_fixed_width`
  on `BubbleDialogModelHost` (checked at 159); Chromium's builders stay
  compiled behind a constant `orbverse_style` branch.
* `default_browser_bubble_dialog_manager.cc`:
  `ToolbarButtonProvider::GetBubbleAnchor(std::nullopt)`.
* `default_browser_prompt_manager.cc`: `if ((true))` keeps the upstream code
  and its helpers referenced (no -Wunused-function).
* `shell_util.cc` (also built into setup.exe): new include
  `base/strings/escape.h` (`//base`), `base::win::RegKey` on `HKCR`,
  `::ShellExecute`; uses `GetPackageAppUserModelId()` from install/0001, so
  0004 must stay after install/0001.
* Welcome WebUI: grit ids 5420 (+10) between ttc and workspaces (the
  onboarding uses 7); config, URL constant and `ChromeURLHosts()` entry
  inside the win/mac/linux blocks; on Mojo since webui/0020, so type-aware
  ESLint, tsc and Stylelint all run.
* Upstream tests that check Chromium's prompt counters or surfaces
  (`default_browser_prompt_manager_unittest.cc`, bubble interactive tests)
  would fail if built; CI does not build tests.

## First-run onboarding

Spec: docs/ONBOARDING-PLAN.md (owner-approved answers to its open questions
are listed there). Code, all in src-overlay, no patch:
`chrome/browser/ui/webui/orbverse/welcome/` (WebUI, `welcome.mojom`, handler,
`welcome_import.{h,cc}`), `chrome/browser/resources/orbverse/welcome/` (Lit:
one element, one template, a small router on `location.pathname`),
`chrome/browser/orbverse/importer/` (Chrome and Edge reader, unit test),
`chrome/browser/orbverse/appearance/` (window colours), strings in
`chrome/app/orbverse_default_browser_strings.grdp`.

* **Steps and URLs.** `chrome://welcome/`, `/import`, `/look`, `/privacy`,
  `/default`, `/done`; each is a history entry (`pushState`), so Back,
  Forward, Alt+Left and reload work. Esc skips a step (Get started on step 1,
  Start browsing on step 6). "Skip setup" goes to step 6. Focus moves to the
  step's h1. Step 5 is skipped when Orbverse already is default (and pinned,
  if pinning is offered) or when neither can be offered, but never once it
  has been shown.
* **Import.** Sources: Chrome and Edge profiles (Local State
  `profile.info_cache`, Orbverse's reader on the thread pool) and Firefox
  (Chromium's `ImporterList`); the system default browser first (Windows
  UserChoice ProgId), then Chrome, Edge, Firefox. Writing goes through a
  counting `ProfileWriter` subclass, so the result is the same as Settings,
  Import and the rows get counts. Firefox runs headless through
  `ExternalProcessImporterHost`; an open Firefox gives "Close Firefox to
  import" with Retry. Chrome/Edge: bookmarks JSON, History and Web Data
  copied to a temp folder (read-only, shared-read open), passwords decrypted
  with the DPAPI-protected Local State key for "v10" values; "v20"
  (App-Bound) values are counted as locked and the row offers "Import file",
  which opens `chrome://password-manager/settings?import=true` (Chromium's
  CSV importer). Continue is allowed while it runs; the job outlives the page
  and a notice shows on a later step when it ends.
* **Theme.** `ThemeService::SetBrowserColorScheme` and the window colours
  (Grey = `UseDefaultTheme`, hues = `SetUserColorAndBrowserColorVariant`
  tonal spot). The page loads `chrome://theme/colors.css` (ThemeSource added
  by WelcomeUI) and reloads it on `Page.OnThemeChanged` (ThemeServiceObserver)
  or a system light/dark change.
* **Privacy.** Rows map to `orbverse.adblock.enabled`, `dns_over_https.mode`
  (+ Quad9 template), `orbverse.security.fingerprinting_level`,
  `orbverse.security.strip_tracking_params`, `universal_optout.enabled`;
  policy-managed prefs show disabled with "Controlled by your organisation".
* **Pin.** Hidden: `GetPinState` returns false unless the build arg
  `orbverse_taskbar_pin_laf` is true (needs Orbverse's own Microsoft LAF
  token; that code path is compiled out today).
* **Shortcuts.** Ctrl+L and Alt+Shift+N always; Ctrl+K when
  `IDC_ORB_COMMAND_BAR` exists (extras/0001, enabled in every normal window);
  Ctrl+Shift+S when `IDC_ORB_SCREENSHOT` exists (extras/0041) and the
  DisableScreenshots policy is off, the same conditions as
  BrowserCommandController.

Compile risks: see docs/ONBOARDING-PLAN.md "Build status".

## Link preview

Owner decision 2026-12-28: "yes add link preview in our style", on by
default. Patches `linkpreview/0001`-`0005`, new files in
`src-overlay/chrome/browser/orbverse/link_preview/` (pref, kill switch,
hook) and `src-overlay/chrome/browser/ui/views/orbverse/link_preview/` (the
card), strings in `src-overlay/chrome/app/orbverse_link_preview_strings.grdp`,
command id 55800 (range 55800-55899).

### What Chromium 159 has: nothing to switch on

Chromium's Link Preview experiment (Blink `kLinkPreview` with its
alt-click / alt-hover / long-press trigger param, `PreviewManager` /
`PreviewTab` in `chrome/browser/preloading/preview/`, the prerender "preview
mode" with capability restrictions in `content/browser/preloading/prerender/`,
`LinkPreviewTriggerer` in Blink) was removed upstream before 159. At
159.0.8154.112 none of those files exist (404 on the mirror), no
`kLinkPreview` feature is defined, `chrome://flags` has no entry, and only
two traces remain: the obsolete `LinkPreview:enabled/disabled` labels in
`tools/metrics/histograms/enums.xml` and a dead
`WebContents::CreateParams::preview_mode` field that nothing reads. There
was never a Google-only server part, and ungoogled-chromium does not touch
it. So the speed lane's compiled-in overrides (`speed/0001`) have nothing to
enable; Orbverse ships its own, smaller preview instead, behind its own
feature `OrbverseLinkPreview` (enabled in code, so no override entry is
needed; `--disable-features=OrbverseLinkPreview` is the kill switch).

### How it works

| Step | Where |
|---|---|
| Alt+click (or Alt+Enter) on a link gives `kNavigationPolicyDownload`. For a trusted event on an http(s) link, `HTMLAnchorElementBase::HandleClick()` sends `LocalFrameHost.OrbverseShowLinkPreview(url)` instead of starting the download; if the answer is false the download follows, with the same double-click delay as before. | `linkpreview/0001` (Blink, mojom) |
| `RenderFrameHostImpl` accepts it only from an active, user-activated frame outside fenced frames, for http(s), and asks `WebContentsDelegate::ShowOrbverseLinkPreview()` (default false). | `linkpreview/0002` (content) |
| `BrowserWebContentsDelegate` (tabs) calls `orbverse::link_preview::ShowLinkPreview()`, which checks the pref and the kill switch, that the source is a tab of a normal window, and opens the card. | `linkpreview/0003`, `link_preview_window.cc` |
| Right-click or long press (touch) on a link: "Preview link", under "Open link in split view", while previews are on. | `linkpreview/0004` |
| Settings > Appearance: "Preview links with Alt+click" (`orbverse.ui.link_preview_enabled`, default on). Off: Alt+click downloads again, the menu item is hidden. | `linkpreview/0005` |

Plain hover never opens a preview. Alt+click with previews off, in popups,
app windows, devtools or on non-http(s) links (blob:, data:, file:) keeps
Chromium's download.

**The card** (`LinkPreviewWindow`): a `views::BubbleDialogDelegate` with
the FLOAT arrow, centred over the tab's contents area (the split-view half
it was opened from), about 80 % of it (at least 360 x 280, at most
1200 x 1000). One soft shadow (bubble DIALOG_SHADOW), `pop` background from
the colour mixer, 18 px corners (the page's native view is clipped to the
lower corners with `NativeViewHost::SetNativeViewCornerRadii`), no lines.
Header row 44 high: site (bright, head-elided) and page title (dim), then a
tonal "Open in tab" pill with a new Lucide `external-link` icon and a round
32 px close button with Lucide `x`. Below it the live, scrollable page.
Opens with a fade and scale from 96 % in 150 ms ease-out (the generic
ui/0007 slide steps aside because the layer starts transparent); under
reduced motion (Windows animation effects off) it appears at once. Closing
is instant. Focus goes into the page, so scrolling keys work at once.

**Closing:** Esc (when the page does not use it), the close button, a click
outside (bubble close-on-deactivate), a tab switch, `window.close()` in the
page. Opening another preview replaces the open one.

**"Open in tab":** the same WebContents moves into the tab strip right
after the opener tab, active, with the opener set (closing it returns to the
opener). Scroll position, form input and playing media are kept: no reload.
Tab features (password manager, permission prompts, find, zoom, ...) attach
then, as for any WebContents inserted into a tab strip. The page is added to
History at that moment (not in private windows); pages only previewed are
not recorded.

**Restrictions while previewed** (the preview is not a tab yet): no new
windows or popups (`window.open`, `target=_blank` do nothing), no
fullscreen, JavaScript dialogs are suppressed, no permission prompt can
show (the prompt UI is a tab feature), file choosers are cancelled, and
Chrome shortcuts do not act on the tab underneath. Ctrl/Shift/middle click on a link inside the preview opens it
in a tab or window as usual; Alt+click inside the preview shows that link in
the same card.

### Privacy and speed

A preview loads the page exactly as opening it would: same profile,
cookies and site settings, the ad blocker and the Orbverse protections that
work per request, navigation or renderer (not per tab), the clicking page's
origin as initiator.
It sends **no referrer** and gives the page **no opener**, so it tells the
site at most what a normal click does. There is no request to any other
party (no "preview service"). Speculation (docs/SPEED-PLAN.md): a prefetch
or prerender that the page underneath made for the same link is not reused,
because the preview is a separate WebContents (upstream reused prerendering
through its preview mode), so such a link loads a second time; the HTTP
cache still helps. Nothing is loaded before the click, and the previewed
page cannot prerender (its delegate keeps content's default
`kPreloadingUnsupportedByWebContents`); its own speculation-rules prefetches
follow the usual Preload setting.

### Still not done

* Zoomed-out preview (upstream scaled the page down): pages show at 100 %.
* Loading indicator in the header, favicon.
* Keyboard shortcut for "Open in tab" (e.g. Ctrl+Enter); only the button.
* A fade-out on close (the widget is hidden before it is destroyed).
* Design picture: there is no Link preview screen in `design/`; the card
  follows the bubble and menu rules of design/DESIGN-GUIDE.md. Add
  `external-link` to the guide's icon table if the owner keeps it.

### Compile-risk hotspots

* `frame.mojom`: new `LocalFrameHost` method. Every implementer must
  override it: `RenderFrameHostImpl` and Blink's `FakeLocalFrameHost`
  (tests) are patched; any other implementer in the tree (none found in the
  files read) would fail to compile.
* `html_anchor_element.cc`: `blink::BindOnce` with a free function and
  `WrapWeakPersistent(this)` (unwrapped to a raw pointer, may be null),
  `frame->GetLocalFrameHostRemote().OrbverseShowLinkPreview(KURL, cb)`.
* `link_preview_window.cc`: `views::BubbleDialogDelegate` used directly
  (not a `BubbleDialogDelegateView` subclass, whose constructor is
  friend-only) with `CreateBubble(delegate, on_close)` (CLIENT_OWNS_WIDGET,
  `MakeCloseSynchronous`: the callback hides the widget and deletes the
  card on the next task); `BrowserView::GetContentsContainerViewFor()`,
  `TabStripModel::InsertWebContentsAt()`, `HistoryService::AddPage(url,
  time, SOURCE_BROWSED)`, `ui::ButtonStyle::kTonal`,
  `CreateVectorImageButtonWithNativeTheme`, `AnimationBuilder` (checked
  against 159 headers, not compiled).
* GN: `//chrome/browser/orbverse/link_preview` depends on `//base` and
  `//components/prefs` only (used by prefs:impl,
  browser_web_contents_delegate and renderer_context_menu); the views target
  is linked from `//chrome/browser` next to workspaces. `prefs_util.cc`
  includes the pref header with `// nogncheck` like the other Orbverse prefs.
* Context menu: `RecordUsedItem()` has a `NOTREACHED()` for unknown ids;
  `CollapseCommandsForUMA()` maps "Preview link" to the new-tab bucket.

## Scrollbars

Owner request: "good-looking scroll bars everywhere". Design: docs/DESIGN.md section 12, picture `design/pictures-new/Scrollbar.png`. Three patches at the end of `patches/series` under `# orbverse/ui scrollbars`.

### How it works

* **`ui/0025-overlay-scrollbar-default.patch`** (`ui/native_theme/features/native_theme_features.cc`). `features::kOverlayScrollbar` is now enabled by default on Windows too, with the default `mode` param `device`. Blink's theme (`ScrollbarThemeFluent`) then uses overlay scrollbars when `ui::ShouldUseOverlayScrollbar(OsSettingsProvider::Get().PrefersOverlayScrollbars())` is true. On Windows `OsSettingsProviderWin` reads `HKCU\Control Panel\Accessibility\DynamicScrollbars` (0 when Settings › Accessibility › Visual effects › "Always show scrollbars" is on) and watches the key, so that setting still gives the classic scrollbar, live. Because `IsFluentOverlayScrollbarEnabled()` becomes true, the native-UI NativeTheme instance supplies the overlay bit to the web instance (`OsSettingsProviderSuppliesOverlayScrollbarPreference()`). `chrome://flags#overlay-scrollbars` and `--disable-features=OverlayScrollbar` still turn it off. Changed in the source default rather than in the speed/0001 override list so that every process, including renderers, sees the same default without a switch.
* **`ui/0026-scrollbar-colours.patch`** (`chrome/browser/ui/color/chrome_color_mixers.cc`, inside `AddOrbverseColorMixer()` from theme/0001). Thumb `off`, hover `dim`, pressed `AlphaBlend(ink, dim, 0.4)`; track, corner and the classic arrow-button background `base` (hovered/pressed arrow `sel`). Ids: `kColorWebNativeControlScrollbar{Thumb, ThumbHovered, ThumbPressed, ThumbOverlayMinimalMode, Track, Corner, ArrowBackground{Disabled,Hovered,Pressed}, ArrowForeground{,Disabled,Hovered,Pressed}}` (Blink, via the renderer colour map), `kColorOverlayScrollbar{Fill,FillHovered,Stroke,StrokeHovered}` (Views overlay, strokes transparent) and `kColorSidePanelScrollbarThumb`, `kColorTabSearchScrollbarThumb` (WebUI pages with their own `::-webkit-scrollbar` styling; their CSS is not changed). The mixer returns early for installed themes, high contrast and forced colours, so the native and forced-colours scrollbar recipes are kept there. Pages that set `scrollbar-color` or `::-webkit-scrollbar` override these defaults as before (Blink passes the page colours in `ScrollbarThumbExtraParams`/`ScrollbarTrackExtraParams`, or uses the custom-scrollbar theme).
* **`ui/0027-views-overlay-scrollbar.patch`** (`ui/views/style/platform_style.cc`, `ui/views/controls/scrollbar/overlay_scroll_bar.cc`). `PlatformStyle::CreateScrollBar()` returns `views::OverlayScrollBar` on Windows when `ui::ShouldUseOverlayScrollbar(OsSettingsProvider::Get().PrefersOverlayScrollbars())`, else `ScrollBarViews` (classic) as before. So every `views::ScrollView` (bubbles, dialogs, side panel, permission and download lists) gets the overlay scrollbar under the same accessibility rule as web pages; a change of the Windows setting applies to views created afterwards. On Windows the thumb paints as an anti-aliased pill without the outline stroke (4 DIP at rest, 8 DIP hovered or pressed, 2 DIP from the far edge and the ends) and no longer slides by `kThumbHoverOffset`; Linux/ChromeOS painting is unchanged. Menus keep their scroll arrows (`MenuScrollViewContainer`, no scrollbar) and the omnibox popup has no scrollbar.
* **Orbverse WebUI pages** (settings, new tab page, history, speed report, ad blocker, workspaces): no `::-webkit-scrollbar`, `scrollbar-color` or `scrollbar-width` rules in `src-overlay/` or the Orbverse patches, so they already use the native overlay scrollbar; nothing changed there.

### Still not done

* The expanded Blink overlay scrollbar (on hover) still shows the small Fluent arrow buttons, as Windows 11 itself does. Removing them needs a Blink change in `ScrollbarThemeFluent::ButtonSize()`/hit testing; not done.
* Views scroll views that already exist keep their scrollbar type when the Windows "Always show scrollbars" setting changes; new views follow it.
* The mock-up approximates sizes (Fluent overlay minimal thumb is about 3–4 px depending on scale); check on a real Windows 11 build.

### Compile-risk hotspots

* `platform_style.cc`: new includes `ui/native_theme/features/native_theme_features.h` (`native_theme` public dep `features`) and `ui/native_theme/os_settings_provider.h` (`COMPONENT_EXPORT(NATIVE_THEME)`); `//ui/views` already depends on `//ui/native_theme`. `ui::ShouldUseOverlayScrollbar()` and `ui::OsSettingsProvider::Get().PrefersOverlayScrollbars()` checked against 159 headers.
* `overlay_scroll_bar.cc`: `gfx::InsetsF::VH()`, `gfx::Canvas::DrawRoundRect(const gfx::RectF&, SkScalar, const cc::PaintFlags&)`; `kThumbStroke` and `kThumbStrokeVisualSize` are unused on Windows and marked `[[maybe_unused]]` (-Wunused-const-variable). `OverlayScrollBar` was already compiled on Windows (`ui/views/BUILD.gn` lists it for all platforms) but not used there before.
* `chrome_color_mixers.cc`: only `ui::` colour ids that exist in 159 `ui/color/color_id.h` and `chrome_color_id.h`; `color_utils::AlphaBlend` already included by theme/0001.
* Behaviour: enabling `kOverlayScrollbar` on Windows matches the Finch-tested Fluent overlay path, but web tests or pixel tests that assume classic scrollbars on Windows would differ (not run in this repo).

## Branding sweep

The first real build (30 Dec 2026) still said "Chromium" in most of the UI:
`branding/0002` only renamed `IDS_PRODUCT_NAME`, while Chromium writes its
name literally into hundreds of messages ("About Chromium", "Your
Chromium", "This page has been blocked by Chromium", menus, dialogs,
notifications, the installer strings that `create_installer_string_rc.py`
takes from `chromium_strings.grd`).

### How it works

* `scripts/rebrand.py`, run by `apply_orbverse.apply_all` after
  `patches/series` and before domain substitution (so the build cache's
  reset-and-reapply, `build_seed.py`'s emulation and `check_patches.py` all
  run it with the same code). It rewrites exactly the files listed in
  `branding/rebrand.json`; `orbverse_patchlib.orbverse_touched_files`
  includes them, so the build cache snapshots and restores them like
  patched files. Deterministic and idempotent.
* In `<message>` text of the listed `.grd`/`.grdp` files, whole-word
  "Chromium" becomes "Orbverse" (also in compounds such as German
  "Chromium-Menü" and CJK text without spaces). Untouched: placeholders
  (`<ph>` and their `<ex>` examples), attributes (`desc`), comments,
  lower-case `chromium` (URLs, paths), "ChromiumOS"/"Chromium OS", and the
  project and its legal attribution: "The Chromium Authors", "the Chromium
  open source project", "The Chromium Projects", "Chromium.org" and the
  linked "Chromium" after a `BEGIN_LINK_CHROMIUM` placeholder in every
  language ("Orbverse is made possible by the Chromium open source
  project").
* Translations: grit finds a translation by a fingerprint of the English
  text (`tclib.GenerateMessageId`: MD5-based, with `<ph>` names in place of
  placeholders, entities decoded, outer whitespace and `'''` stripped, plus
  `meaning`). Changing the English text would silently drop every
  translation, so the step computes each changed message's old and new id
  and, in every `.xtb` of the group, renames the translation and replaces
  "Chromium" in it. The implementation matches grit on all 945 + 23 + 5396
  + 137 translatable messages of the 159 German files checked (11160 of
  11169 in `generated_resources`; the 9 left are untranslated upstream).
* Groups (81 `.xtb` files each, 486 in all, ~140 MB): `chromium_strings`
  (with `settings_chromium_strings.grdp`), `components_chromium_strings`
  (error pages: "blocked by Chromium"), `components_strings` (10 grdps:
  page info, SSL and interstitials, password manager, autofill, search
  engine choice, new/sad tab, management), `privacy_sandbox_strings`,
  `generated_resources` (`password_manager_ui_strings.grdp`) and
  `extensions_strings` (`extensions_chromium_strings.grdp`). On 159:
  768 messages, 850 replacements; with the patch series applied, 763
  messages (844 replacements), 12 of them already reworded by
  `ui/0006` (Private wording) and so untranslated anyway.
* `rebrand.py` fails the build if a listed file is missing or a `.grd`'s
  `<translations>` list no longer matches the config (update `langs`;
  they are file suffixes, `iw` for Hebrew). `check_patches.py` runs the
  step on the patched files with the `.xtb` files of de, ja, iw, en-GB and
  zh-CN and fails if no rebranded message of a group has a translation
  (id computation broken). Unit tests: `scripts/test_rebrand.py`.
* Newly touched substituted files got their upstream copies in
  `build-seed/pristine/` (`password_manager_ui_strings.grdp`,
  `autofill_payments_strings.grdp`, `autofill_strings.grdp`,
  `management_strings.grdp`, `password_manager_strings.grdp`; the others
  were already touched by patches).
* Logos: the product vector icons are the Orbverse mark
  (`branding/render_logo_icons.py` writes them into `branding/overlay/`):
  `components/vector_icons/chromium/product{,_refresh}.icon`
  (`vector_icons::kProductIcon`/`kProductRefreshIcon`: infobars,
  default-browser and permission prompts, WebAuthn), the omnibox
  `chrome_product.icon` and `product_chrome_refresh_old.icon` (the
  internal-page chip "Orbverse" in the address bar), `product_old.icon`
  and `ui/message_center/vector_icons/product_old.icon` (notifications).
  The ring of the logo ends where the SVG's mask would cut it (`.icon` has
  no masks); single colour, tinted by the caller. The HTML/PDF document
  icons and the "search from anywhere" shortcut icon now use the app ICO.
  The PNG logos, app ICO and tiles were already covered.

### What still says Chromium, and why

(Superseded by docs/BRANDING.md: since `branding2/0001-0003` About and
chrome://version say "© <year> The ORBVERSE Project", About links to the
open-source licences instead of the credit line, and messages that say
"Chrome" are rebranded through the `"chrome"` lists of `rebrand.json`.)

* Legal attribution, kept on purpose at the time: "Orbverse is made possible by the
  Chromium open source project" (About, chrome://version), "Copyright …
  The Chromium Authors" and the company name "The Chromium Authors"
  (`IDS_ABOUT_VERSION_COPYRIGHT`/`_COMPANY_NAME`, About and
  chrome://version; the exe version info says "The Orbverse Project and
  The Chromium Authors" from BRANDING).
* ChromiumOS strings (never shown on Windows).
* Developer and internal pages with hard-coded English
  (`chrome://field-trial-internals` restart notice, net-export help text),
  the Orbverse string "A theme made for Chromium"
  (`IDS_ORBVERSE_SETTINGS_THEME_FOLDER_SUB`, its meaning is a Chromium theme
  package), placeholder examples (`<ex>`, never shown), and message
  descriptions.
* Policy templates (`policy_templates.grd`: admin documentation, not UI),
  `google_chrome_strings.grd` (not built).
* Profile data path: unchanged since `branding/0003`
  (`%LOCALAPPDATA%\Orbverse\User Data`); this sweep moves no profile.

### Compile risks

* Grit: the renamed `.xtb` ids must be unique per file; a translation whose
  new id already exists is dropped instead (tested). A wrong id only loses
  a translation (English shows); it does not break the build.
* `.icon` files: `aggregate_vector_icons.py` needs one `CANVAS_DIMENSIONS`
  number per file and comma-separated commands; the generated files follow
  the format of the existing Orbverse icons (`STROKE`, `ARC_TO`,
  `CIRCLE`, `NEW_PATH`).
* The extra tracked files (486 `.xtb`) make the build-cache pristine copy
  ~140 MB larger and add grit steps to the compile check.

## Settings design pass

Owner report (30 Dec 2026): "You and Google" with "Your Chromium", two
"Search settings" fields, a stale grey pill on Appearance, a white outline
on the clicked section, a blue outlined "Make default", yellow search
bubbles over rows, rows with and without icons. Checked against
`design/pictures-new/V1_SettingsStartup.png`, `V1_SettingsAppearance.png`,
`V1_SettingsPrivacy.png` (the design draws the section list as plain text,
the current one `ink`, no pill, no icons; rows without cards, icons or
lines; buttons as `fill` pills).

| Patch | What | Files |
|---|---|---|
| `webui/0021-settings-sections-import-export.patch` | Section list in the design's order, no "You and Google"; "Import and export" (the people section with only "Import bookmarks and settings") after Reset settings; `/` opens Appearance with its item selected; no hover/selected fill or ripple; focus ring only on `:focus-visible` | `settings_menu/settings_menu.{html.ts,ts,css}`, `route.ts`, `people_page/people_page.html.ts`, `chrome/app/settings_strings.grdp` (`IDS_SETTINGS_PEOPLE` "Import and export") |
| `webui/0022-settings-single-search-field.patch` | One search field: the toolbar field is hidden until a search runs (then the fields under the titles hide, webui/0019); no "N results" bubbles; matched words tinted, not yellow | `settings_ui/settings_ui.{css,ts}`, `search_highlight_style_lit.css`, `settings_vars.css` |
| `webui/0023-controls-monochrome.patch` | `cr-button` as a `fill` pill (`.action-button` `ink`), Settings `cr-link-row` without leading icons, `md-select` as a `fill` pill | `cr_button.css`, `cr_link_row.css`, `md_select_lit.css` |

"About Chromium" in the list and the tab title comes from the rebrand
(`IDS_SETTINGS_ABOUT_PROGRAM`).

### Still not done

* The design puts "Default browser" inside On startup and has no "Reset
  settings" or "Extensions" items; they stay as Chromium's sections.
  Section names stay Chromium's ("Search engine", "Autofill and
  passwords", "Privacy and security").
* The search field jumps from under the title to the top on the first
  key (Chromium's search machinery lives in the toolbar field); Ctrl+F
  does not focus the hidden toolbar field.
* No visual check on a real build yet (no Windows build in this pass).

### Compile risks

* `settings_menu.ts` imports `getTopLevelRoute, routes` from `route.js`
  (already used by `settings_main.ts`). The people page keeps every
  element (now `hidden`), so no TypeScript member becomes unused.
* Stylelint: every override block carries the same
  `no-duplicate-selectors` disable as the earlier Orbverse CSS; checked
  with the 159 Stylelint config.
## First build UI fixes

Bugs the owner found in the first real build (ungoogled-chromium
159.0.8154.112, Windows; screenshots of 31 Dec 2026). Four patches at the end
of `patches/series` (`fixes/0004`, `omnibox/0008`, `ui/0028`, `ntp/0004`),
`omnibox/0006` and `ntp/0003` removed, and src-overlay edits.

| # | Bug | Cause | Fix |
|---|---|---|---|
| 1 | App menu ran off the right edge of the window | Anchored to the ⋯ button's whole hit area, which runs on to the window edge | `ui/0028`, `app_menu.cc`: anchored to the visible button, right-aligned, at least 8 px inside the window |
| 2 | Thick light outline around the address bar | Chromium's location bar focus ring | `omnibox/0008`: ring removed; the focused bar shows `sel` and the caret |
| 3 | Workspaces row greyed out (and every Orbverse command dead) | 159 runs commands through `CommandActionUpdater` (kUseActionsForBrowserCommands on by default), which ignores commands without an ActionItem: all `IDC_ORB_*` | `fixes/0004`: `OrbverseCommandUpdater` sends commands without an action to a `CommandUpdaterImpl` (pre-159 path) |
| 4 | "rbverse" nearly invisible on the plain dark page | `theme.isDark` follows the NTP text colour and said "light" | `ntp/0004`: the colour the page is drawn on picks the wordmark |
| 5 | "Search Google or type a URL" | Chromium placeholder | `omnibox/0008`: `IDS_ORBVERSE_OMNIBOX_PLACEHOLDER` "Search or enter address" |
| 6 | "New Tab", globe icon | Chromium title; no favicon for chrome://new-tab-page-third-party | `ui/0028`: `IDS_NEW_TAB_TITLE` "New tab"; product logo as the NTP favicon |
| 7 | Thin light line under the toolbar (also the white line over Page info) | The load line stayed on screen: a progress update after `DidStopLoading()` cut its fade short | `omnibox/0008`: late updates ignored; the line's layer is hidden whenever it is not drawn |
| 8 | Tab search ⌄ at the start of the tab strip | Pinned by default | `ui/0028`: tab search and "everything" not pinned by default (shown only while open; Ctrl+Shift+A works) |
| 9 | "Add shortcut" tile label | Chromium string | `ntp/0004`: "Add" on the tile (dialog keeps "Add shortcut") |
| 10 | Popup floated as a separate card; bar went square while typing | `omnibox/0006` detached the popup | `omnibox/0006` removed: the popup frame wraps the bar again; the bar takes the popup colour while it is open (one rounded surface, bar radius unchanged) |
| 11 | Chromium-style suggestion rows | Chromium layout | `omnibox/0008`: one-line search rows put "Google Search" dim at the right; a gap instead of " – " elsewhere |
| 12 | Find bar: a pill inside a box | The textfield's own fill, hover highlight and focus ring | `ui/0028`: field drawn on the bar colour without them |
| 13 | Address bar never centred, "https://www." shown | ungoogled registers `omnibox.prevent_url_elisions` true, which omnibox/0004 reads as "Full address" | `omnibox/0008`: pref registered false (Centred default, elided domain at rest); reload moved to the left end inside the bar, hidden while focused (the address glides into its place), fades back in (120 ms) on blur |
| 14 | Install chip, second shield, crossed eye in the bar | PWA install page action; JS-optimisation shield (V8 optimiser blocked on unfamiliar sites); cookie controls icon | `omnibox/0008`: those page actions stay hidden (features unchanged; Install in the menu) |
| 15 | "Web Store" tile led to a blocked page | TopSites prepopulated page (address domain-substituted) | `ntp/0004`: not added |
| 16 | Bookmarks bar with a grid button on the NTP | ungoogled turns the bar on; saved tab groups button on | `ui/0028`: both off by default |
| 17 | Page info rows inconsistent | Orbverse switches had a trailing margin Chromium's do not; tonal "Reset permission" pill | src-overlay rows aligned with `PermissionToggleRowView`; `ui/0028`: text-style reset button lined up with the row text |
| 18 | New tab focused the page box | `ntp/0003` (owner reversed the decision) | `ntp/0003` removed; the page no longer focuses its box on load; `/` focuses it |
| 19 | "Recently closed" repeated a page | No de-duplication | `orbverse_ntp_handler.cc`: each address (without #ref) once, most recent |
| 20 | Translucent panels on picture backgrounds | Semi-transparent fills only | `orbverse_ntp.css` + `ntp/0004` (tiles): `backdrop-filter: blur(24px) saturate(140%)`, 66-72 % fill, 1 px edge; solid under reduced transparency |
| 21 | Two highlighted rows in the "+" menu / suggestions | `:hover` and the keyboard selection both highlighted | Pointer moves focus/selection; only the active row is highlighted |

| 22 | Page icons always shown, shield count, buttons outside the pill jump | Chromium layout | `omnibox/0009`: page icons revealed on hover (attention icons stay), no shield count (src-overlay), bar width glides when a toolbar button comes or goes |
| 23 | Tab groups and the vertical strip looked like Chromium | Chromium style | `ui/0029`: one tinted container (group colour at 12 %, radius 10) behind the group's chip and tabs; group name in the group colour on a tint (horizontal and vertical headers; unnamed groups a dot); vertical rows 36 high, radius 10, 32 px header buttons, 16 px icons; saved-groups button unpinned (ui/0028) |

### Still not done

- Vertical tab strip (item 23): done in `ui/0029` and `ui/0030` ("New
  tab" row with label, 2 px rounded group line). The close button (active
  or hovered tab only) and the `base` strip background were already so in
  159 with the Orbverse colour mixer. Not checked on a build.
- Page icons: an icon whose bubble opens by itself (not after a click)
  becomes visible at the next bar update, not necessarily at once.
- Command bar list hover vs keyboard highlight (Views, item 21) was not
  changed.
- Page info: the whole bubble is not rebuilt to V1_SiteInfo.png
  (Ask | Allow | Block rows); only the switches and the reset button were
  aligned.
- Suggestion rows keep Chromium's icons (history clock for history
  searches) and its bold/regular split.
- The NTP "Add shortcut" dialog has no NTP-local cr-dialog/cr-input
  overrides; its look comes from the shared style layer.

### Compile-risk hotspots

- `fixes/0004`: `OrbverseCommandUpdater` (anonymous namespace in
  `browser_command_controller.cc`) overrides every `CommandUpdater` method
  of 159 and calls the public `ExecuteCommandWithDisposition()` of the inner
  updaters; `CommandActionUpdater::GetActionId()` is public static.
- `omnibox/0008`: `views::FocusRing::Remove()`, `AnimationBuilder::
  OnAborted()`, `base::WeakPtrFactory` in `OrbverseLoadProgressLine`;
  `omnibox_placeholder_util.cc` uses `IDS_ORBVERSE_OMNIBOX_PLACEHOLDER`
  (generated_resources via orbverse_ui_strings.grdp).
- `ui/0028`: `MdTextButton::SetStyle(ui::ButtonStyle::kText)` and
  `SetCustomPadding()`; `Textfield::SetBackgroundColor(ColorId)`,
  `RemoveHoverEffect()`; `LoadDataResourceBytesForScale(IDR_PRODUCT_LOGO_16)`.
- `omnibox/0009`: `PageActionView::IsChipVisible()/IsAnchoredMessageVisible()/
  IsBubbleShowing()` and its `Add*VisibilityChangedCallback()`s (159);
  `View::SetNotifyEnterExitOnChild()`, `OnMouseEntered()` override;
  `AnimationSequenceBlock::Offset()`; `OrbverseBarWidthAnimator` uses
  `gfx::SlideAnimation`, `gfx::Tween::RectValueBetween()`.
- `ui/0029`: `TabGroupUnderline` now paints with `DrawRoundRect`; vertical
  tab strip styles (if they reuse it) also get the tint.
