# Orbverse extras: plan for six features

> Status: sections 4–6 **implemented, not compiled yet** (6f); see the other
> sections for their own state (2026-12-29). Base: ungoogled-chromium
> 159.0.8154.112-1 for Windows. Rules that apply to every item: ₹0, no paid or
> Google services, no GPL code in the product, keep it simple, the owner's
> design wins (Geist, monochrome tokens, Lucide, 100–220 ms motion that
> respects reduced motion), and UI that already matches the design is not
> restyled again.
>
> Notation: **[V]** = checked against the 159.0.8154.112 source on
> `raw.githubusercontent.com/chromium/chromium/159.0.8154.112/…` or the
> ungoogled-chromium `159.0.8154.112-1` tag during planning. **[U]** = not
> checked; check it when the work starts.
>
> Mock-ups are in `design/pictures-new/Plan_*.png` (1200 × 760, drawn at scale 2).
> Their source is `design/source/plan-extras.mjs` (plain HTML, tokens from
> `design/source/src/style.css`, Geist and Lucide). To redraw them, run
> `cd design/source && node plan-extras.mjs`.

## Summary

| # | Feature | What Chromium 159 already has | Approach | Effort | Risk |
|---|---|---|---|---|---|
| 1 | Command bar (Ctrl+K) | Commander was **removed** (`chrome/browser/ui/commander/` returns 404) [V]. Tab Search (Ctrl+Shift+A) covers tabs only. Ctrl+K and Ctrl+E open the address bar in "search" mode (`IDC_FOCUS_SEARCH`) [V]. | New **native Views bubble**. Results come from in-memory sources: tabs, the omnibox's history and bookmark providers (no search provider), a fixed settings index and an action table. Ctrl+K is moved to it; Ctrl+E keeps search. | L (4–6 days) | M |
| 2 | Split view | **Shipped and ungated**: `IDC_NEW_SPLIT_TAB` (Alt+Shift+N), `MultiContentsView`, a resize handle with drag, snap, arrow keys and double-click, a split menu (reverse, close side, separate, orientation), a mini toolbar, and session restore [V]. ungoogled does not touch it [V]. The Orbverse menu already has the "Split view" row (ui/0005). | **Restyle only**: 8 px gap, no outlines, Orbverse handle, pill mini bar, split pair as one pill in the tab strip, Orbverse menu wording. Adds 4 command-bar actions. | S–M (1.5–2 days) | L–M |
| 3 | Reading mode | Reading mode (`read_anything`) with an **immersive full-tab view (the default)** and a side-panel view, Readability.js distillation, font, size, colour, spacing, links and images settings, and Read aloud [V]. ungoogled removes Screen2x (ScreenAI) only [V]. Its CSP still allows Google Fonts and Translate [V]. | **Reuse the immersive view and restyle it** to match the owner's `Reading.png`. Bundle Geist (OFL) in `chrome://resources` and make it the default font. Remove Google hosts from the CSP. Hide the Google-only parts (Translate, natural-voice download). Add F9 as a second shortcut. | M (2–3 days) | M |
| 4 | Screenshot tool | `ScreenshotFlow` (region selection and visible-area capture via `ui::GrabViewSnapshot`) plus a "captured" bubble, behind `sharing_hub::kDesktopScreenshots` (off by default) [V]. No full-page capture. Lens region search is Google-only, so it is avoided. | Reuse `ScreenshotFlow` for selection and visible area. Add full-page capture through an **in-browser DevTools client** (`Page.captureScreenshot` with `captureBeyondViewport`). New Orbverse capture bar and result card: Copy, or Save to Downloads. Ctrl+Shift+S. | M–L (3–4 days) | M |
| 5 | Auto picture-in-picture on tab switch | `AutoPictureInPictureTabHelper`. Pages that register through Media Session (video calls) are covered, with the content setting `auto-picture-in-picture` defaulting to Ask [V]. Pop-out of any playing video ("browser-initiated", `BrowserInitiatedAutomaticPictureInPicture` plus the `AutoPictureInPictureVideoHeuristics` renderer feature) is **experimental and off** [V]. Without Safe Browsing the URL check passes straight away [V]. | Turn on both features, then gate the browser-initiated case with a new **Settings switch, off by default**. Turning it on counts as consent: no first-use Ask overlay for plain videos. | S (1 day) | L |
| 6 | Leftovers | Forget-on-close pref (security/0025), Alt+Shift+S (security/0026), private NTP (ntp/0002), NTP tile hues by position (ntp/0001), Speed report (speed/0011/0013) [V in repo]. Chromium has a toast framework (`ToastController`, `ToastId`) [V]. | (a) Settings list with Remove. (b) Toast on Alt+Shift+S. (c) Search suggestions in the private NTP box, never history. (d) Tile hue from a stable hash of the registrable domain, done in C++. (e) Startup history in a local-state pref. | S–M (3–4 days in all) | L–M |

Total: about 15–20 agent days, then CI compile rounds. No feature costs anything while it is unused (§0.3).

---

## 0. Shared decisions

### 0.1 IDs and names reserved here (checked for clashes)

**Command ids.** Orbverse owns 55000–55999. In use or reserved: 55100–55199 (workspaces and profiles), 55300–55399 (security, 55301 used), 55400–55499 (speed, none used), 55500–55599 (accounts, plan only), and 55800–55899 (link preview, 55800 used). Chromium 159 has no id between 54036 and 57306 [V: `chrome/app/chrome_command_ids.h`]. **This plan takes 55600–55699** [V: no use in `patches/`, `src-overlay/` or `docs/`].

| Id | Name | Shortcut |
|---|---|---|
| 55600 | `IDC_ORB_COMMAND_BAR` | Ctrl+K |
| 55601–55619 | reserved: command bar | — |
| 55620 | `IDC_ORB_SPLIT_SWAP` | — (command bar, split menu) |
| 55621 | `IDC_ORB_SPLIT_SEPARATE` | — |
| 55622 | `IDC_ORB_SPLIT_CLOSE_OTHER_SIDE` | — |
| 55623 | `IDC_ORB_SPLIT_FOCUS_OTHER_SIDE` | — |
| 55624 | `IDC_ORB_SPLIT_EQUAL_SIZES` | — |
| 55625–55639 | reserved: split view | — |
| 55640–55659 | reserved: reading mode (none needed: Chromium's `IDC_SHOW_READING_MODE` 40273 and `IDC_SHOW_READING_MODE_KEYBOARD` 40303 are reused) | Alt+Shift+R (Chromium), F9 (added) |
| 55660 | `IDC_ORB_SCREENSHOT` (opens the capture bar in the last mode) | Ctrl+Shift+S |
| 55661 | `IDC_ORB_SCREENSHOT_VISIBLE` | — |
| 55662 | `IDC_ORB_SCREENSHOT_FULL_PAGE` | — |
| 55663 | `IDC_ORB_SCREENSHOT_SELECTION` | — |
| 55664–55679 | reserved: screenshot | — |
| 55680–55689 | reserved: picture-in-picture (none needed) | — |
| 55690–55699 | reserved: leftovers (none needed; Alt+Shift+S keeps 55301) | — |

**Shortcuts.** These were checked against the 159 Windows accelerator table [V: `chrome/browser/ui/accelerator_table.cc`]. **Ctrl+K** is `IDC_FOCUS_SEARCH` (line 142) and is remapped. **Ctrl+E** stays `IDC_FOCUS_SEARCH`. **Ctrl+Shift+S** is free; only Ctrl+S (`IDC_SAVE_PAGE`) exists. **F9** is free; the F-keys in use are F1, F3–F7 and F10–F12. Alt+Shift+R (Reading mode) and Alt+Shift+N (split) are Chromium's own. None of these are "reserved" commands (`BrowserCommandController::IsReservedCommandOrKey` [V]). So a web page that handles the key first keeps it: Slack and GitHub keep their Ctrl+K palettes, and Docs keeps Ctrl+K for "insert link". The browser acts only when the page does not consume the key, or when focus is in browser UI.

**Grit / resource_ids.** No new `resource_ids.spec` entry is needed. The command bar and screenshot UI are Views, Reading mode uses its existing grd, and Settings and the NTP use theirs. The numbers in `resource_ids.spec` are fake start IDs: only their order matters, and real IDs are generated at build time [V: `tools/gritsettings/README.md`]. Orbverse's WebUI entries are 5420, 5430, 5450, 5470 and 5480, inside the WebUI section that ends before 5500 (`chrome/common/common_resources.grd`) [V]. If a WebUI fallback is ever chosen for the command bar, use fake id **5490** (`META sizes includes [20]`) between 5480 and 5500. It is reserved here and unused.

**Prefs (new).**

| Pref | Scope | Type, default | Feature |
|---|---|---|---|
| `orbverse.command_bar.recent_actions` | profile | list of action-id strings, at most 5, empty | 1 |
| `orbverse.screenshot.last_mode` | profile | int 0 = selection, 1 = visible, 2 = full page; default 0 | 4 |
| `orbverse.media.auto_pip_on_tab_switch` | profile | bool, false | 5 |
| `orbverse.speed.startup_history` | local state | list of dicts, at most 30, empty | 6e |

Prefs that are reused rather than added: `orbverse.security.forget_on_close_sites` (6a; only allowlisted for `settingsPrivate`), and Chromium's `settings.a11y.read_anything.*` Reading-mode prefs. Of those, only the default font changes, to "Geist".

**Strings.** One new part file, `src-overlay/chrome/app/orbverse_extras_strings.grdp`, included from `generated_resources.grd` next to the other `orbverse_*_strings.grdp` lines. English only, British spelling. Prefixes: `IDS_ORBVERSE_CMDBAR_*`, `IDS_ORBVERSE_SPLIT_*`, `IDS_ORBVERSE_READING_*`, `IDS_ORBVERSE_SCREENSHOT_*`, `IDS_ORBVERSE_PIP_*`, `IDS_ORBVERSE_TOAST_*`.

**Lucide icons to add** (to `src-overlay/components/vector_icons/orbverse/`, same converter as ui/0004): `arrow_left_right`, `rows_2`, `fold_horizontal`, `camera`, `square_dashed_mouse_pointer`, `scroll_text`, `copy_x`, `corner_down_left`, `shield`, `shield_off`, `eraser`, `book_open` (already there), `columns_2` (already there). WebUI pages use inline SVG, as the other Orbverse pages do.

### 0.2 Patch placement

All new patches go in one block, `patches/orbverse/extras/`, at the very end of `patches/series`, after `webui/0020`. Several of them edit lines that earlier Orbverse patches added: `chrome_command_ids.h` after workspaces/linkpreview/security, `accelerator_table.cc` after workspaces/0003 and security/0026, `browser_command_controller.cc`, `chrome_color_mixers.cc` after theme/0001 and ui/0012, `generated_resources.grd`, `browser_prefs.cc` and `prefs_util.cc`. Run `scripts/check_patches.py` after each one.

| Patch | Content |
|---|---|
| `extras/0001-command-bar.patch` | ids, accelerator, controller, grd part, prefs, BUILD deps |
| `extras/0002-split-view-style.patch` | multi-contents views, colours, split menu, tab-strip pair |
| `extras/0003-reading-mode-style.patch` | read_anything WebUI styles, CSP, default font, F9, hide Google-only rows |
| `extras/0004-geist-webui-font.patch` | Geist woff2 in `ui/webui/resources/fonts/`, `@font-face` in `text_defaults_md.css` |
| `extras/0005-screenshot-tool.patch` | ids, accelerator, controller hook, capture bar, result card |
| `extras/0006-auto-pip-setting.patch` | feature defaults, tab-helper gate, Settings row |
| `extras/0007-forget-sites-settings.patch` | Settings list (6a) |
| `extras/0008-protections-toast.patch` | toast ids and registry, Alt+Shift+S hook (6b) |
| `extras/0009-private-ntp-suggestions.patch` | handler and JS (6c) |
| `extras/0010-ntp-tile-hue-by-site.patch` | mojom field, handler, CSS (6d) |
| `extras/0011-speed-startup-history.patch` | local-state pref, recorder, page (6e) |

### 0.3 Performance rule (must be neutral)

- Nothing runs until it is opened. The command bar and screenshot views are built on open and destroyed on close: no renderer, no preloading, no timers, no observers while closed.
- No new network requests anywhere in this plan. The command bar never sends keystrokes anywhere. Reading mode loads no web fonts. Screenshots stay on the device. Private-NTP suggestions use the same suggest request the address bar already makes.
- Bundling Geist adds about 70 KB (one variable woff2) to `resources.pak`. It is memory-mapped and only paged in when a WebUI page uses it.

---

## 1. Command bar (Ctrl+K)

> **Status: implemented, not compiled yet** (2026-12-29, patch
> `extras/0001-command-bar.patch` plus src-overlay; see §1.9). Owner
> decisions applied: sites keep their own Ctrl+K (§7 Q1), "Command bar
> Ctrl K" row in More (§7 Q2).

![Command bar while typing](../design/pictures-new/Plan_CommandBar.png)
![Command bar, empty, light](../design/pictures-new/Plan_CommandBarEmptyLight.png)

### 1.1 What Chromium 159 has

| Piece | State in 159 | Source |
|---|---|---|
| Commander (the old Ctrl+Space palette) | **Removed**: `chrome/browser/ui/commander/commander.h`, `commander_backend.h` and `views/commander_frontend_views.h` all return 404 | [V] |
| Tab Search bubble (WebUI) | Present: Ctrl+Shift+A, `IDC_TAB_SEARCH` 52500. Open and recently closed tabs only; its "organise" part is Google AI | [V] `ui/webui/tab_search/tab_search_ui.h` |
| Omnibox providers | `OpenTabProvider`, `HistoryQuickProvider`, `BookmarkProvider` and `BuiltinProvider` exist | [V] headers in `components/omnibox/browser/` |
| Omnibox "pedals" | Present, but the list is dominated by Google items (Google Docs, Gmail, "Update Chrome"…) | [V] `actions/omnibox_pedal_concepts.h` |
| Ctrl+K | `IDC_FOCUS_SEARCH`, like Ctrl+E (the address bar in search mode) | [V] accelerator table lines 141–142 |
| ungoogled | No patch touches the omnibox providers or Tab Search | [V] grep of `patches/` at the tag |

Orbverse already runs an `AutocompleteController` with `kSearch | kHistoryQuick | kHistoryUrl | …` for the NTP prompt box (`orbverse_ntp_handler.cc`) [V in repo]. That code is the template here.

### 1.2 Recommendation: native Views bubble

These options were weighed:

| Option | Why not / why |
|---|---|
| Reuse the omnibox (Ctrl+K into the address bar with `@tabs` and similar keywords) | Not discoverable. It has no actions or settings, and fights the centred address bar. |
| Extend Tab Search (WebUI) | Tabs-only data model, and a separate renderer process (~30–50 MB) while open. Preloading it would cost memory all the time. |
| New WebUI bubble | Easy to style, but needs grit, mojom and a renderer. The first open is slow on weak PCs unless preloaded, and preloading is not perf-neutral. |
| **New Views bubble (chosen)** | Zero idle cost. Opens instantly (no renderer). Uses the same Views look as Orbverse menus (theme/0001 mixer, ui/0003 menu metrics). No grit or mojom. |

**Data sources.** All of them are local and in memory.

1. **Open tabs.** All windows of the **same profile**, in most-recently-used order. Walk `ForEachCurrentBrowserWindowInterfaceOrderedByActivation` (already used by speed/0011 [V in repo]) and each `TabStripModel`. Match on title and host. Enter switches to the tab (activate the window and the tab).
2. **History and bookmarks.** An `AutocompleteController` with `provider_types = kHistoryQuick | kHistoryUrl | kBookmark` only. Never `kSearch`, `kZeroSuggest`, `kOnDeviceHead`, `kDocument`, `kFeaturedSearch` or any remote provider. The InMemoryURLIndex already loaded for the address bar is reused, so nothing new is loaded.
3. **Settings.** A fixed table compiled into the browser: about 60 entries, each with a title, synonyms and an `orbverse://settings/...` route. Examples: "Delete data when Orbverse closes" also matches "clear", "cookies" and "exit". Matching happens in the browser.
4. **Actions.** A fixed table (`command_bar_actions.cc`). Each entry has an id, a label string, synonyms, a Lucide icon, how to run it (an IDC command through `chrome::ExecuteCommand`, or a callback), and an "available" check (`CommandUpdater::IsCommandEnabled` or a predicate). Unavailable actions are hidden, never greyed. First set:

| Action | Runs |
|---|---|
| New tab / window / private window | `IDC_NEW_TAB`, `IDC_NEW_WINDOW`, `IDC_NEW_INCOGNITO_WINDOW` |
| Reopen closed tab | `IDC_RESTORE_TAB` |
| Close tab / other tabs / tabs to the right | `IDC_CLOSE_TAB`; `TabStripModel::ExecuteContextMenuCommand(active, CommandCloseOtherTabs / CommandCloseTabsToRight)` [U: exact enum names in 159] |
| Duplicate, pin or unpin, mute or unmute site | `IDC_DUPLICATE_TAB`, `IDC_PIN_TARGET_TAB` [U], `IDC_TOGGLE_SITE_MUTE` [U] |
| Bookmark this tab | `IDC_BOOKMARK_THIS_TAB` |
| Clear browsing data | `IDC_CLEAR_BROWSING_DATA` |
| Clear this site's data and reload | the existing Orbverse page-info action (security) [U: reuse the helper behind the lock-icon bubble] |
| Turn protections off or on for this site | `IDC_ORB_TOGGLE_SITE_PROTECTIONS` (55301) |
| Forget this site when I close it | `forget_on_close::SetEnabledForSite` and session-only cookies, the same as the page-info row |
| Keep this site awake | the speed/0012 helper |
| New workspace / Manage workspaces / Next workspace | `IDC_ORB_WORKSPACE_NEW`, `_MANAGE`, `_NEXT` |
| Open split view, swap sides, separate, close other side | `IDC_NEW_SPLIT_TAB`, `IDC_ORB_SPLIT_*` |
| Reading mode | `IDC_SHOW_READING_MODE` |
| Take a screenshot (selection, visible, full page) | `IDC_ORB_SCREENSHOT_*` |
| Search tabs | `IDC_TAB_SEARCH` |
| History, Downloads, Bookmarks, Passwords, Extensions, Settings, Task manager | existing IDCs |
| Zoom in, out or reset; Find; Print; Full screen | existing IDCs |
| Developer tools | `IDC_DEV_TOOLS_TOGGLE` |
| Switch to dark, light or system | sets the Appearance mode pref (the same pref webui/0013 writes) [U: pref name] |
| Tabs on the side / on top | the existing vertical-tabs toggle [U: id] |

The last row, while text is typed, is **"Search Google for “…”"** (the default engine's name). Enter opens the results page in the current tab. This is the same as pressing Enter in the address bar and makes no suggest request.

**Ranking.** The fixed sections show in this order: Open tabs, Actions, Settings, History, Bookmarks, and "Search…" last. If the best match is an action, Actions moves to the top. Per-section caps are 5 / 4 / 3 / 4 / 3. Local items are matched case-insensitively: word prefix scores higher than substring, which scores higher than subsequence (fuzzy, at least 3 characters). History and bookmarks keep the provider's relevance. A leading `>` limits the list to actions.

**Empty state.** Recent actions (at most 3, from `orbverse.command_bar.recent_actions`), then open tabs (the 5 most recent other than the current one), then 3 suggested actions (split view, reading mode, screenshot). Private windows show no "Recent" and do not record it.

### 1.3 UI spec

- **Placement.** Centred on the window, 8 px under the address row (window y = 92). Width `min(600, window − 32)`. Height grows with results up to `min(560, window height − 140)`; the list then scrolls.
- **Card.** `pop` background, radius 18, padding 8, the single `edge` shadow, no outline. No scrim.
- **Field.** 44 high, fully round (22), `sel` background, Lucide `search` 16 in `dim`, text 15/23 Geist (the error-body size in DESIGN §1.2). Placeholder "Search tabs, history, bookmarks, settings and actions" in `dim`. "Ctrl K" in Geist Mono 12 `dim` at the right.
- **Section labels.** 12/16, weight 500, `dim`, padding `10 12 4`.
- **Rows.** 36 high, radius 10, padding `0 12`, gap 12. Icon 16 in `dim` (tabs show their favicon). Title in `ink` 13/20 with matched characters at weight 600. Secondary text (host, settings section) in `dim`, ellipsised. Shortcut in Geist Mono 12 `dim`. The selected row gets a `sel` background plus "Open", "Switch" or "Run" and `corner-down-left` 14 at the right. Hover uses the same `sel`.
- **Footer.** 32 high, 12 px `dim` hints: "↑↓ Move · ↵ Open · > Actions only · Esc Close".
- **No results.** One row: "No matches", then the "Search Google for “…”" row selected.
- **Light and dark.** Everything comes from the token mixer (theme/0001), so window tint (ui/0012) applies.
- **Motion.** Open: opacity 0→1 and translateY −6→0 over 150 ms ease-out (`views::AnimationBuilder`). Close: fade out over 120 ms. List height changes are not animated, because animating them would make results jump. No animation when `gfx::Animation::ShouldRenderRichAnimation()` is false (reduced motion).
- **Keyboard.**

| Key | Does |
|---|---|
| Ctrl+K | Opens; pressing it again closes |
| Up / Down | Move the selection (wraps) |
| PgUp / PgDn | Jump a section |
| Enter | Run or open the selected row |
| Shift+Enter | Open a tab, history or bookmark result in a new tab |
| Alt+Enter | Open in split view |
| Esc | Clears the text first, then closes |
| Tab | Does nothing (focus stays in the field) |
| Click outside, window deactivated | Closes |

  Focus goes back to where it was (page or address bar) on close.
- **Accessibility.** Dialog role with the name "Command bar". The field is a searchbox with an active-descendant link to the selected row (`ViewAccessibility::SetActiveDescendant`). Rows are listbox options in named groups (the sections). A polite live announcement gives the count ("8 results"). Every action label is a full sentence, not an icon alone. All targets are at least 36 px.

### 1.4 Files

- **Patch `extras/0001`.**
  - `chrome/app/chrome_command_ids.h`: 55600.
  - `chrome/browser/ui/accelerator_table.cc`: change `{VKEY_K, EF_CONTROL_DOWN, IDC_FOCUS_SEARCH}` to `IDC_ORB_COMMAND_BAR`. Ctrl+E is untouched.
  - `chrome/browser/ui/browser_command_controller.cc`: enable for TYPE_NORMAL; Execute calls `orbverse::command_bar::Toggle(browser_)`.
  - `chrome/browser/ui/toolbar/app_menu_model.cc`: a "Command bar  Ctrl K" row in the Orbverse "More" submenu (after "Search tabs").
  - `chrome/browser/prefs/browser_prefs.cc` and `chrome/browser/prefs/BUILD.gn`: register the recent pref.
  - `chrome/app/generated_resources.grd`: the part include.
  - `chrome/browser/ui/BUILD.gn` (or `views/BUILD.gn`): the dep on `//chrome/browser/ui/views/orbverse/command_bar`.
  - `components/vector_icons/BUILD.gn`: the new icons.
- **New `src-overlay` files.**
  - `chrome/browser/orbverse/command_bar/`: `command_bar_actions.{h,cc}`, `command_bar_settings_index.{h,cc}`, `command_bar_matcher.{h,cc}` (scoring, highlight ranges), `command_bar_model.{h,cc}` (collects sources, owns the `AutocompleteController`, emits sections), `command_bar_prefs.h`, `BUILD.gn`.
  - `chrome/browser/ui/views/orbverse/command_bar/`: `command_bar_view.{h,cc}` (a `views::BubbleDialogDelegateView` anchored to the contents' top centre), `command_bar_row_view.{h,cc}`, `BUILD.gn`.
  - `chrome/app/orbverse_extras_strings.grdp`.

### 1.5 Privacy and security

- Keystrokes never leave the device: no search or zero-suggest provider, no on-device model.
- Private windows see only tabs from private windows. History and bookmark rows follow the address bar's rules: Chromium's `ChromeAutocompleteProviderClient` gives the private profile the regular history service through `EXPLICIT_ACCESS` [V]. "Recent" is not stored.
- Actions that delete data ("Clear browsing data") open Chromium's own dialog. Nothing destructive runs straight from the bar except "Close other tabs", which can be undone with Ctrl+Shift+T.

### 1.6 Performance

Idle cost is zero: one accelerator entry, and the view is not created until it is opened. The queries are synchronous providers on in-memory indexes. Each keystroke triggers one HQP query (about 1–5 ms on a typical profile [U: measure]) and one pass over the tabs. The model is destroyed on close.

### 1.7 Compile risks

Checked against the 159.0.8154.112 sources while writing (§1.9); these are the
places a compile can still fail:

- `views::BubbleDialogDelegate` is used directly (not
  `BubbleDialogDelegateView`, whose constructor is friend-only in 159), with a
  client-owned delegate and `CreateBubble(delegate, on_close)` returning a
  `CLIENT_OWNS_WIDGET` widget; `set_border_style({.draw_border_stroke =
  false})` uses a designated initializer on `BorderStyle`.
- `base::ListValue` (159 name; there is no `base::Value::List` alias) in
  `command_bar_prefs.cc`.
- `AutocompleteMatch::Type::k…` is used for match types:
  `AutocompleteMatchType` is `omnibox::AutocompleteMatchType` in 159, with no
  global alias. **The NTP handler (`orbverse_ntp_handler.cc` lines 246–247,
  not part of this patch) uses the unqualified name and will probably not
  compile**; fix there with `AutocompleteMatch::Type::kSearchWhatYouTyped`.
- `WindowOpenDisposition::kCurrentTab` / `kNewForegroundTab` /
  `kNewSplitView` (mojom names; the old `CURRENT_TAB` spellings are gone).
- `Textfield::GetText()` returns `std::u16string_view` in 159.
- New GN deps (all exist in 159, none has a `visibility` list):
  `//chrome/browser/ui:browser_commands`, `//chrome/browser/themes`,
  `//chrome/browser/ui/tabs:tabs`, `//chrome/browser/autocomplete`,
  `//chrome/browser/search_engines`. Cycles are not possible: the new targets
  are only depended on by `//chrome/browser`, the prefs target and the
  command controller (header-only `:hooks`).
- The accelerator, command-id, controller, menu, prefs and BUILD.gn hunks
  sit next to lines of workspaces, security/0026, ui/0005, ntp/0001 and
  linkpreview (context drift if those change).

### 1.8 Tests

- [ ] Ctrl+K opens the bar in a normal window; it does nothing in app and popup windows.
- [ ] On github.com, slack.com and Google Docs, Ctrl+K reaches the page. With focus in the address bar, it opens the bar.
- [ ] Ctrl+E still focuses the address bar in search mode.
- [ ] Typing "clear" shows the Clear browsing data action first; Enter opens Chromium's dialog.
- [ ] A tab in another window of the same profile is found; Enter activates that window and the tab.
- [ ] A private window shows only private tabs, and "Recent" stays empty after use.
- [ ] `>` shows actions only, and unavailable actions are hidden (for example, "Close other tabs" with one tab).
- [ ] Narrator reads "Command bar, dialog", the result count and each option name.
- [ ] With reduced motion, there is no animation.
- [ ] With the bar open, no network request is made while typing (`chrome://net-export`).
- [ ] Closed, the bar adds no memory (`chrome://memory-internals` before and after).


### 1.9 What was built (2026-12-29)

- **Patch** `patches/orbverse/extras/0001-command-bar.patch` (last block of
  `patches/series`): `IDC_ORB_COMMAND_BAR` 55600; Ctrl+K remapped from
  `IDC_FOCUS_SEARCH`; enabled for `TYPE_NORMAL` in
  `BrowserCommandController::InitCommandState()` and handled at the top of
  `HandleCommandWithDisposition()`; More row after Search tabs (Lucide
  `search` icon, shortcut from the accelerator table); pref registration;
  the grd part; `//chrome/browser` links the views target; the matcher unit
  tests are added to `unit_tests`.
- **src-overlay** `chrome/browser/orbverse/command_bar/`: `:hooks`
  (`ToggleCommandBar()` declaration), `:prefs`, `:matcher` (+ unit tests),
  `:command_bar` (action table, 45-row settings index, model).
  `chrome/browser/ui/views/orbverse/command_bar/`: controller (one bar at a
  time, closes with its window), card view, row view, a local
  `corner-down-left` icon target (so `components/vector_icons/BUILD.gn` is
  not edited).
- **Strings**: `src-overlay/chrome/app/orbverse_cmdbar_strings.grdp` (one
  part file per lane instead of the shared `orbverse_extras_strings.grdp` of
  §0.1, so the three lanes do not edit the same file).
- **Actions**: every row of the §1.2 table except screenshots, which need
  lane C ids (`IDC_ORB_SCREENSHOT*` 55660–55663; TODO at the top of
  `command_bar_actions.cc`). The split rows use lane B's `IDC_ORB_SPLIT_*`
  (55620–55624, labels `IDS_ORBVERSE_SPLIT_ACTION_*`) and show only while the
  active tab is split; Reading mode runs `IDC_SHOW_READING_MODE_KEYBOARD`.
  The empty state's suggestions are split view and reading mode until "Take
  a screenshot" exists. "Clear this site's data and reload" deletes cookies,
  storage and cache for the registrable domain (the same data types as
  forget-on-close) and reloads when the remover reports done. Light/dark uses
  `ThemeService::SetBrowserColorScheme()`; the mode in use is hidden.
- **Keys**: as in §1.3; Alt+Enter opens tab, history, bookmark and settings
  rows with `WindowOpenDisposition::kNewSplitView`.
- **Motion**: none of its own. The 150 ms fade and 6 px slide on open and
  the fade on close come from ui/0007 and ui/0010, which animate every
  bubble and skip it under reduced motion.
- **Differences from §1.3**: the matched-text highlight is drawn as separate
  label segments (only the last one elides, so a very long unmatched prefix
  is clipped rather than ellipsised); section groups are headings plus a
  flat listbox (no nested ARIA groups); the result count is announced after
  every change while text is typed.
---

## 2. Split view

![Split view, mini bar menu open](../design/pictures-new/Plan_SplitView.png)

### 2.1 What Chromium 159 has

Everything functional is already there, and no feature flag gates it [V]:

| Piece | Source |
|---|---|
| Command and shortcut: `IDC_NEW_SPLIT_TAB` 34057, Alt+Shift+N on Windows (Ctrl+Alt+N on ChromeOS), enabled for normal windows | `chrome_command_ids.h`, `accelerator_table.cc` line 253, `browser_command_controller.cc` 889 / 2929 [V] |
| Link menu "Open link in split view" (`IDC_CONTENT_CONTEXT_OPENLINKSPLITVIEW`), bookmark "Open in split view" (`IDC_BOOKMARK_BAR_OPEN_SPLIT_VIEW`) | `chrome_command_ids.h` [V] |
| Layouts `kSideBySide` and `kStacked`, with a split ratio (default 0.5) | `components/split_tabs/split_tab_visual_data.h` [V] |
| Views: `MultiContentsView`, `MultiContentsResizeArea` (handle 4 × 24, padding 6, snap 15 px, arrow keys in 50 px steps, double-click or double-tap to reset), drop targets for dragging a tab to an edge, `MultiContentsViewMiniToolbar` | `views/frame/multi_contents_*` [V] |
| Split menu: reverse position, close this tab, close start or end tab, separate views, toggle orientation | `ui/tabs/split_tab_menu_model.cc` [V] |
| Outline colours `kColorMultiContentsView{Active,Inactive,Highlight}ContentOutline`; content padding `kSplitViewContentPadding = 4`; rounded content corners | `contents_container_outline.cc`, `contents_container_view.cc`, `multi_contents_view.cc` [V] |
| Session restore keeps splits (`SessionService::SetSplitTab`) | `chrome/browser/sessions/session_service.h` [V] |
| ungoogled | no patch touches these files [V] |

Already in Orbverse: the "Split view" row in More (ui/0005 → `IDC_NEW_SPLIT_TAB`). The tab-modal dialog rule mentions the stacked split (M1 doc). The centred address bar keeps 159's `split_tabs_` toolbar button pointer (omnibox/0001). The design picture `design/pictures/Split.png` shows an 8 px gap with rounded inner corners.

### 2.2 Recommendation: restyle, do not rebuild

| Part | Chromium | Orbverse |
|---|---|---|
| Gap between panes | 4 + 4 content padding, plus the resize area | **8 px** in all (`DESIGN.md` §1.3 "Split view gap 8"). The 8 px gap is the resize area's hit zone, so the pointer target stays at least 8 px. |
| Pane corners | rounded | **12** on the inner corners only. Outer edges touch the window (DESIGN: "The page touches the edges of the window"). |
| Active / inactive outline | coloured outlines | **None** (no lines). The active pane is shown by the address bar (it shows the active pane's site) and the mini bar on the inactive one. The drop-target highlight while dragging a tab becomes a `ink` 12 % wash with radius 12, not an outline. |
| Handle | 4 × 24, side-panel hover colour | 4 × 32, radius 2. Hidden at rest. `off` on hover, `dim` while dragging or focused, and a 2 px `dim` focus ring (keyboard only). 120 ms fade (none under reduced motion). |
| Mini toolbar (inactive pane) | Chromium chip | Pill 32 high, radius 16, `pop`, `edge` shadow. Favicon 14 + host 13 `ink` + a 24 px round `sel` menu button with `ellipsis` 14. 12 px from the bottom-right corner (bottom-left for a left inactive pane). |
| Split menu | Chromium strings and icons | Orbverse menu metrics (ui/0003 applies them to all menus [U: check that `SplitTabMenuModel` goes through `MenuRunner`]). Items and Lucide icons: **Swap sides** (`arrow-left-right`, = reverse position), **Stack top and bottom** / **Side by side** (`rows-2` / `columns-2`, = toggle orientation), **Equal sizes** (`fold-horizontal`, with "Double-click" as the hint), gap, **Separate views** (`app-window`), **Close this side** (`x`). |
| Tab strip | two adjacent tabs | One `fill` pill holding both halves, 2 px apart (no divider line). The active half is `sel`-mixed. `columns-2` 14 `dim` on the active half [U: how 159 paints split tabs — `TabStyleViews` / `TabSlotView` grouping; adapt in the same place ui/0002 changed pill tabs]. |

**Command-bar actions** (the ids in §0.1) wrap the existing `SplitTabMenuModel` commands and `TabStripModel` split APIs:

| Id | Does |
|---|---|
| `IDC_ORB_SPLIT_SWAP` | reverse position |
| `IDC_ORB_SPLIT_SEPARATE` | remove the split |
| `IDC_ORB_SPLIT_CLOSE_OTHER_SIDE` | close the inactive tab |
| `IDC_ORB_SPLIT_FOCUS_OTHER_SIDE` | activate the other tab of the split |
| `IDC_ORB_SPLIT_EQUAL_SIZES` | `set_split_ratio(0.5)` and update |

They have no default shortcuts: Alt+Shift plus arrow keys collides with Windows' input-language toggle on some machines, and Ctrl+Alt is AltGr. Keyboard users already have Alt+Shift+N, F6 (pane focus [U: check that F6 visits the inactive pane]), the focusable divider (arrow keys) and the command bar.

### 2.3 Files

- **Patch `extras/0002`.**
  - `chrome/browser/ui/views/frame/multi_contents_resize_area.{h,cc}`: handle size, colours, visibility on hover and focus, fade.
  - `multi_contents_view.cc`: gap, inner radii only.
  - `contents_container_view.cc`: padding.
  - `contents_container_outline.cc`, or better only the colour ids in `chrome_color_mixers.cc` (the Orbverse mixer: outline ids made transparent, highlight → ink 12 %).
  - `multi_contents_view_mini_toolbar.cc`: the pill.
  - `chrome/browser/ui/tabs/split_tab_menu_model.cc`: order, icons, the "Equal sizes" item.
  - `chrome/app/generated_resources.grd`: `IDS_SPLIT_TAB_*` English text where the wording differs.
  - Tab-strip split painting [U file].
  - `chrome_command_ids.h`, `browser_command_controller.cc`: the 5 ids.
- No new overlay files apart from strings and icons.

### 2.4 Impact

- **Privacy:** none. **Performance:** neutral (paint changes only; a split already costs two renderers in Chromium).
- **Compile risk:** low to medium. These are recent, fast-changing upstream files, so the hunks are fragile. Keep each edit small.
- **Effort:** 1.5–2 days.

### 2.5 Tests

- [ ] Alt+Shift+N, the link menu, the bookmark menu and dragging a tab to an edge all create a split.
- [ ] Dragging the divider snaps near the centre. Double-click resets. Tab to the divider, then the arrow keys move it in 50 px steps.
- [ ] The gap is exactly 8 px at 100 %, 125 % and 150 % scaling. There are no outline lines, and inner corners are 12.
- [ ] The mini bar menu: Swap, Stack / Side by side, Equal sizes, Separate, Close this side all work. The menu uses Orbverse metrics.
- [ ] The tab strip shows the pair as one pill. Closing one half leaves a normal tab.
- [ ] Restart with session restore brings the split back with its ratio.
- [ ] In light mode, private windows and with a window tint, colours follow the tokens.
- [ ] With reduced motion, the handle appears without a fade.

### 2.6 Implementation (2026-12-29, not compiled yet)

Done in `patches/orbverse/extras/0020-split-view-commands.patch` and
`0021-split-view-style.patch` (Lane B of the extras block: patches 0020-0039,
command ids 55620-55639). Strings are in
`src-overlay/chrome/app/orbverse_split_reading_strings.grdp` (one part file per
lane instead of the shared `orbverse_extras_strings.grdp` above). Owner
decision Q3: a split is one pill holding both tabs.

| Plan item | Result |
|---|---|
| Ids 55620-55624 | `IDC_ORB_SPLIT_SWAP`, `_SEPARATE`, `_CLOSE_OTHER_SIDE`, `_FOCUS_OTHER_SIDE`, `_EQUAL_SIZES`, plus `IDC_ORB_SPLIT_RANGE_LAST` 55639. Enabled in normal windows, no-ops when the active tab is not split (the command bar should list them only while the active tab is in a split). Labels for the command bar: `IDS_ORBVERSE_SPLIT_ACTION_*`. |
| 8 px gap, outer edges touch the window | `kSplitViewContentInset` 0, content padding and outline space 0, resize area 4 + 4 px. |
| Inner corners 12 | Per pane, by layout and RTL (`GetOrbverseSplitCorners`). |
| No outlines | Mixer: active/inactive outline transparent; the "look here" highlight is ink at 12 % (a faint line); the drag drop target keeps Chromium's `fill` wash with 12 px corners. |
| Handle | 4 x 32, radius 2, opacity fade 120 ms (none with reduced motion), `off` (`kColorToolbarButtonIconInactive`) on hover, `dim` (`kColorToolbarButtonIcon`) while dragged or focused, `dim` focus ring. |
| Double-click | In 159 a double-click (or double tap) on the divider **swapped** the panes, not "reset" as section 2.1 says. It now gives equal sizes, matching the mock-up's "Double-click" hint; Swap sides stays in the menu. |
| Mini toolbar | `pop` pill, 32 high, favicon 14, host in `ink`, 24 px round `sel` menu button (Lucide ellipsis). 159's mini toolbar had a close button and no menu: the button now opens `SplitTabMenuModel` (`kMiniToolbar`) through `MenuRunner`, so it gets the Orbverse menu metrics. Shown only on the inactive pane. The `edge` shadow is approximated by a 6 px soft shadow painted inside the view (a 48 px blur would need a separate shadow layer). |
| Split menu | Swap sides, Stack top and bottom / Side by side, Equal sizes ("Double-click"), gap, Separate views, Close this side (mini toolbar) or Close left/right view (split button, tab menu), Lucide icons (`arrow_left_right`, `rows_2`, `fold_horizontal` added; `columns_2`, `app_window`, `x` reused). Toggling orientation from the mini toolbar used to hit `NOTREACHED()` in 159; it is mapped to the toolbar-button metrics source. |
| Tab strip | 159 already joins split halves (square inner corners) and keeps the other half selected. Now: halves 2 px apart, the other half `fill`, the active half `sel` mixed 50 % into `fill`. **Not done:** the 14 px `columns-2` icon on the active half (it needs a new child view in `Tab`). |
| [U] `SplitTabMenuModel` through `MenuRunner` | Yes: the split toolbar button, the tab menu and now the mini toolbar all use `views::MenuRunner`. |
| [U] F6 visits the inactive pane | Yes: `MultiContentsView::GetAccessiblePanes()` returns both panes' contents. |

---

## 3. Reading mode

![Reading mode, dark, settings open](../design/pictures-new/Plan_ReadingMode.png)
![Reading mode, light](../design/pictures-new/Plan_ReadingModeLight.png)

### 3.1 What Chromium 159 has

| Piece | State | Source |
|---|---|---|
| `ReadAnythingController`: **immersive overlay over the tab** or side panel. The preference `kAccessibilityReadAnythingLastOpenedPresentationState` defaults to **immersive**, and `TogglePresentation` switches between them. | present | `ui/read_anything/read_anything_controller.{h,cc}`, `read_anything_prefs.cc` [V] |
| Distillation: Readability.js (`kReadAnythingWithReadability`, **on**) and Chromium's rules distiller. Screen2x needs ScreenAI. | Readability on | `ui/accessibility/accessibility_features.cc` [V] |
| Settings prefs: font name (default `GetSupportedFonts("en").front()`), font scale 2.0, colours, line and letter spacing, links, images, line focus, voice, speech rate, highlight | present | `read_anything_prefs.cc` [V] |
| Read aloud: Chrome TTS (Windows voices locally). "Natural" voices are a component download. | present | [U: component id] |
| Omnibox chip "Reading mode" on article pages (`kReadAnythingOmniboxChip`, **on**) | present | [V] |
| Shortcut Alt+Shift+R (`IDC_SHOW_READING_MODE_KEYBOARD`) | present | accelerator table line 179 [V] |
| WebUI CSP allows `translate.googleapis.com`, `translate.google.com`, `fonts.googleapis.com` and `fonts.gstatic.com` | present | `read_anything_untrusted_ui.cc` lines 254–270 [V] |
| **ungoogled** | `disable-ai.patch` removes the ScreenAI router from read_anything and sets `enable_screen_ai_service = false`. Nothing else changes. Domain substitution makes the Google font and Translate hosts unresolvable, so they fail quietly. | [V] |
| **Orbverse** | media/0001 lets the component updater fetch only Widevine, so natural voices can never download [V in repo]. Geist is not bundled: webui/0001 uses it only if installed [V in repo]. Translate was left out by owner decision (STATUS). | — |

The DOM distiller page (`chrome://distiller`, `web_distiller`) is Android-only UI in 159 (all `reader-mode-*` flags are `kOsAndroid`) [V]. Not used.

### 3.2 Recommendation: Chromium's immersive view, in Orbverse style

The owner's design `design/pictures/Reading.png` is a full-tab reading view in Geist. 159's immersive presentation is exactly that surface, so no new view is needed. Plan:

1. **Default presentation: full tab (immersive).** This is already Chromium's default. The side panel stays available from the toolbar ("Show in side panel"), and Chromium remembers the last choice.
2. **Geist, offline.**
   - extras/0004 bundles `Geist[wght].woff2` (OFL, about 70 KB) in `ui/webui/resources/fonts/`, so it is served from both `chrome://resources` and `chrome-untrusted://resources` [U: check that the untrusted shared source serves `fonts/`], and adds `@font-face` to `text_defaults_md.css`. That also finishes webui/0001's "bundled later" note, so every Orbverse WebUI page gets Geist without it being installed.
   - The Reading-mode font list becomes: **Geist** (default), **Serif** (Georgia, a Windows system font), **Sans** (Segoe UI Variable), **Mono** (Cascadia Mono, a system font).
   - Google-hosted fonts are removed from the list [U: the list lives in `read_anything` TS or C++ `GetSupportedFonts`].
   - The `kAccessibilityReadAnythingFontName` default becomes "Geist".
   - Licence: add Geist's OFL notice to about:credits (README.chromium next to the font).
3. **CSP.** Drop `fonts.googleapis.com`, `fonts.gstatic.com`, `translate.googleapis.com` and `translate.google.com` from the `read_anything_untrusted_ui.cc` overrides. Hide the Translate entry point (`kReadAnythingTranslateEntryPoint` off).
4. **Read aloud** stays: local Windows voices, play and pause, speed, highlight. The natural-voice download row and language-pack prompts are hidden [U: flag or pref that hides them].
5. **Omnibox chip.** Turn `kReadAnythingOmniboxChip` **off**. The address row shows icons "only while they matter" (DESIGN), and Reading mode has four other entry points: the More menu, Alt+Shift+R, F9 and the command bar. This is an owner question (§7, Q4).
6. **F9.** Add `{VKEY_F9, EF_NONE, IDC_SHOW_READING_MODE_KEYBOARD}`. This matches Firefox and Edge habits; Alt+Shift+R stays.

### 3.3 UI spec (immersive view)

- **Surface.** Page area under the address row, background `base`. Content column 648 wide, centred (the design's NTP column width). Top margin 44.
- **Toolbar.** One 48 px row at the top of the page area. Left: `book-open` 16 and "Reading mode" in `dim`. Right: font pick "Geist ⌄" (text button), smaller text (`a-arrow-down`), larger text (`a-arrow-up`), **Text and colours** (`type`, opens the settings card), Read aloud (`audio-lines`), an 8 px gap, side panel (`panel-right`), close (`x`). All are 32 × 32 round icon buttons in `dim`, `ink` on hover, `sel` when open.
- **Settings card.** Opens under its button. `pop`, radius 18, padding 8, 280 wide. Sections:
  - "Colours": Match Orbverse (default, follows Appearance and window tint), Light, Dark. Each row is 32 high with a check.
  - "Text size": a slider (track 4 px in `off`, filled part `ink`, knob 16 in `ink`).
  - "Line spacing": a segmented pick Tight | Normal | Loose (`sel` track, `fill` choice), the same control as webui/0013.
  - Switches "Show images" and "Show links" (switch 36 × 22 per DESIGN §1.3).
  - Chromium's letter spacing and line focus go to a "More" row inside the card, so nothing is lost.
- **Text.** Title Geist 36/44 weight 500, `ink`. Byline "site · N min read" 13/20 `dim`. Body Geist 17/29 (scale 1.0 = 17 px; Chromium's 2.0 font scale maps to that [U: the scale ↔ px mapping in the TS]). Paragraph gap 18. Links in `ink`, underlined 1 px with a 4 px offset (the results-page link style).
- **Images.** Radius 12, max width 648.
- **Light and dark** come from the same tokens. "Match Orbverse" uses the browser's colour mode, the others override it.
- **Motion.** The view fades in over 150 ms (Chromium's own transition, retuned) and the settings card uses `popin`. Neither runs under `prefers-reduced-motion`.
- **Keyboard.** Esc closes the card, then the view. Ctrl+Plus/Minus changes the text size inside the view (Chromium maps zoom here [U]). Tab order runs through the toolbar, then the content. Read aloud: Space plays or pauses when the toolbar has focus.
- **Accessibility.** Chromium's view is built for accessibility (it is an accessibility feature), and its roles and labels stay. Orbverse changes only styles and labels. Contrast: `dim` on `base` meets 4.5:1 (DESIGN rule).

### 3.4 Files

- **Patch `extras/0003`.**
  - `chrome/browser/resources/side_panel/read_anything/` (app CSS and toolbar template): Orbverse styles, the toolbar order, the card [U: exact file names in 159; `app.ts` is not at that path].
  - `chrome/browser/ui/webui/side_panel/read_anything/read_anything_untrusted_ui.cc`: CSP and strings.
  - `chrome/browser/ui/read_anything/read_anything_prefs.cc`: default font.
  - The font-list source [U].
  - `ui/accessibility/accessibility_features.cc`: `kReadAnythingOmniboxChip` and `kReadAnythingTranslateEntryPoint` off.
  - `chrome/browser/ui/accelerator_table.cc`: F9.
- **Patch `extras/0004`.** `ui/webui/resources/BUILD.gn` (font file in the grd), `ui/webui/resources/css/text_defaults_md.css` (`@font-face`), the font file and its README.chromium/LICENSE under `src-overlay/ui/webui/resources/fonts/` (or `third_party/orbverse_geist/` plus a copy rule) [U: best place for the credits entry].

### 3.5 Impact

- **Privacy:** better than stock. No Google font or Translate requests can be made from the page.
- **Performance:** neutral. The font is in the pak and is only read when used. The view is Chromium's, unchanged in cost.
- **Compile risk:** medium. read_anything TS is big and ESLint-checked, so restyle through CSS custom properties where possible and keep template edits small. Also the grd size budget: `read_anything` has `META sizes 150` [V], but adding no files there avoids the risk. `ui/webui/resources` must accept a `.woff2` include [U].
- **Effort:** 2–3 days.

### 3.6 Tests

- [ ] On an article, the More menu "Reading mode", Alt+Shift+R and F9 each open the full-tab view. Pressing again or Esc closes it.
- [ ] Geist renders on a PC without Geist installed (check `document.fonts`).
- [ ] With the network unplugged, reading mode still works.
- [ ] No request goes to Google hosts (net-export).
- [ ] Text size, colours, spacing, images and links persist across restarts.
- [ ] "Show in side panel" moves the view to the side panel, and the next open remembers it.
- [ ] Read aloud speaks with a Windows voice. No "download voices" prompt appears.
- [ ] On a non-article page, the view says there is nothing to show and falls back to the side panel, as Chromium does.
- [ ] In light mode, dark mode, with a tint and with reduced motion, it looks and moves as specified.
- [ ] Narrator reads the toolbar labels.

### 3.7 Implementation (2026-12-29, not compiled yet)

Done in `patches/orbverse/extras/0022-geist-webui-font.patch`,
`0023-reading-mode-fonts-privacy.patch` and `0024-reading-mode-style.patch`.
Owner decisions: Q4, the address-bar chip is hidden; Q5, Geist everywhere.

| Plan item | Result |
|---|---|
| Geist bundled | `src-overlay/ui/webui/resources/fonts/geist_variable.woff2` (Geist Sans variable 100-900, 69,764 bytes, unmodified from the `geist` npm package 1.10.0), added to `webui_resources` (`//resources/fonts/geist_variable.woff2`), `@font-face` in `text_defaults_md.css`. Licence: SIL OFL 1.1, no Reserved Font Name; `src-overlay/third_party/orbverse_geist` (README.chromium, LICENSE, licence-only GN group, a dep of `//ui/webui/resources:resources`) puts it in about:credits; NOTICE updated. |
| [U] untrusted source serves `fonts/` | Yes: `PopulateSharedResourcesDataSource` adds all of `kWebuiResources` for chrome:// and chrome-untrusted:// (`content/browser/webui/shared_resources_data_source.cc`). |
| [U] `.woff2` in `ui/webui/resources` | Yes: `generate_grd` already takes `roboto/*.woff2` there on Linux. |
| [U] font list | C++: `GetSupportedFonts()` in `chrome/common/read_anything/read_anything_util.cc` now returns Geist, Serif, Sans, Mono for every language; the CSS families are in the renderer's `ReadAnythingAppController::GetValidatedFontName()` (Geist / Georgia / Segoe UI Variable / Cascadia Mono, with generic fallbacks). The pref default (`GetSupportedFonts("en").front()`) becomes "Geist" with no change to `read_anything_prefs.cc`; a stored Google font name falls back to Geist. |
| Google hosts | CSP without translate.googleapis.com, translate.google.com, fonts.googleapis.com, www.gstatic.com (also present in 159) and fonts.gstatic.com. The Google Fonts stylesheet request is removed (fonts count as loaded at once). |
| Translate entry point | Already `FEATURE_DISABLED_BY_DEFAULT` in 159 [V]; nothing to change. |
| [U] natural voices | `kWasmTtsEngineAutoInstallDisabled` on, and `VoiceLanguageController.requestInstall_()` never asks for a voice pack, so no download prompt. Read aloud uses the Windows voices. |
| Omnibox chip | `kReadAnythingOmniboxChip` off. |
| F9 | `{VKEY_F9, EF_NONE, IDC_SHOW_READING_MODE_KEYBOARD}` after Alt+Shift+R in `kDesktopOnlyAcceleratorMap`. |
| Style | Colours through the Orbverse mixer (Default = window tokens, Light, Dark); toolbar row 48 px with book-open + "Reading mode" (full-tab view only) and 32 px round buttons; column at most 648 px, 44 px top; titles 2.12em/1.22 weight 500 (36/44 at 17 px), relative to the size setting; links 1 px underline, 4 px offset; images radius 12; 150 ms fade unless reduced motion. Stylelint (159 config) is clean on both CSS files. |
| [U] scale to px | Not needed: sizes stay relative to Chromium's font scale, so the text size setting keeps working. |
| Not done | The toolbar order and the single "Text and colours" card of section 3.3 (159's toolbar and settings menu are kept and only restyled; reordering means editing the big Lit templates); Ctrl+Plus/Minus mapping; the "site · N min read" byline (Chromium does not distil one). |

---

## 4. Screenshot tool

![Capture bar, selection](../design/pictures-new/Plan_ScreenshotSelect.png)
![Result card after a full-page capture](../design/pictures-new/Plan_ScreenshotDone.png)

### 4.1 What Chromium 159 has

| Piece | State | Source |
|---|---|---|
| `image_editor::ScreenshotFlow`: region drag over the WebContents (dim mask `#9F000000`, selection rect `#EEEEEE`, 30 px minimum, cross cursor, Esc cancels), `StartFullscreenCapture` (visible area), capture with `ui::GrabViewSnapshot` | present | `chrome/browser/image_editor/screenshot_flow.{h,cc}` [V] |
| `ScreenshotCapturedBubble` (image preview + "Download" through `DownloadManager`), `IDC_SHARING_HUB_SCREENSHOT` → `ScreenshotCapture()` | present | `views/sharing_hub/screenshot/screenshot_captured_bubble.cc`, `browser_commands.cc` 2393 [V] |
| Gate: `sharing_hub::kDesktopScreenshots` (**disabled by default**) and the `DisableScreenshots` policy | present | `sharing_hub_features.cc` [V] |
| Full-page capture | **none** in the UI | — |
| Lens overlay region selection | present, Google Lens only | `ui/lens/lens_overlay_controller.h` [V]. Not used. |
| DevTools `Page.captureScreenshot` with `captureBeyondViewport`, `Page.getLayoutMetrics` (experimental flag on the parameter) | present | `Page.pdl` lines 597, 868 [V]. `DevToolsAgentHost::GetOrCreateForTab`, `AttachClient`, `DispatchProtocolMessage` [V] |
| ungoogled | keeps `//chrome/browser/sharing_hub` (only the ScreenAI dep near it is removed) | `disable-ai.patch` [V] |

### 4.2 Recommendation

Leave the sharing-hub feature off and do not use its bubble. Build a small Orbverse controller that reuses `ScreenshotFlow`:

| Mode | How |
|---|---|
| **Selection** | `ScreenshotFlow::Start()`, restyled: scrim `rgba(0,0,0,.45)` / `.16` (the page-modal scrim token), selection edge 1.5 px `#F2F2F2`, 5 px corner dots, Geist Mono size label "676 × 300" in a `pop` pill under the bottom-right corner. Enter with no drag selects the visible area (a keyboard path). |
| **Visible area** | `ScreenshotFlow::StartFullscreenCapture()`, no UI step. |
| **Full page** | `OrbverseFullPageCapture` (new). Attach an in-process `DevToolsAgentHostClient` to the tab. `Page.getLayoutMetrics` gives `cssContentSize`. Then `Page.captureScreenshot {format: "png", captureBeyondViewport: true, fromSurface: true, clip: {x:0, y:0, width, height: min(contentHeight, cap), scale: 1}}`. Detach right away. The PNG is decoded on a worker (`data_decoder` or `gfx::PNGCodec` on the thread pool) only for the preview thumbnail. Saving and copying use the bytes or the bitmap directly. |

**Limits of full-page capture** (shown in the card, not hidden):

- **Height cap: 16,384 device px** (the GPU's maximum texture size). Taller pages are cut, and the card says "Cut at 16,384 px". Stitching several clips would lift the cap, but it is left out to keep this simple. It could come later.
- `captureBeyondViewport` resizes the page for the capture. Elements sized with `100vh` stretch. Fixed or sticky headers appear once at the top. Lazy-loaded images below the fold may still be blank. Infinite-scroll pages capture what has loaded.
- Cross-origin iframes are included (a compositor capture). DRM video (Widevine) is black, as the OS and Chromium require.
- The in-browser client shows no "is being debugged" bar: that bar belongs to the extension debugger API. DevTools being open at the same time is fine (multi-client) [U: test].

**After capture**, a result card, plus a toast.

- **Copy:** `ui::ScopedClipboardWriter(kCopyPaste).WriteImage(bitmap)`, then a toast "Copied".
- **Save:** write a PNG through `DownloadManager` (as the old bubble does, via a data URL, or by writing to the downloads directory on the thread pool and adding it with `DownloadManager::CreateDownloadItem`, so it shows in the downloads bubble and list) [U: simplest of the two in 159]. File name: `Screenshot 2026-12-29 14.05.22 tidelines.example.png`. Then a toast "Saved to Downloads".
- The card closes on Esc or a click outside. The image is dropped from memory on close. No history, no cloud, no editing (out of scope).

### 4.3 UI spec

- **Capture bar.** Centred 16 px below the address row. `pop` pill, radius 20, padding 4, `edge` shadow. A segmented pick: **Selection** (`square-dashed-mouse-pointer`) | **Visible area** (`app-window`) | **Full page** (`scroll-text`), 32-high segments with radius 16, the chosen one `sel` and `ink`, the others `dim`. Then a 32 px round close (`x`, tooltip "Cancel (Esc)"). Opens in the last mode (`orbverse.screenshot.last_mode`). Choosing Visible or Full page captures at once. The bar hides itself before the capture so it is not in the image.
- **Result card.** Under the menu button, top right (like the menu: right 8, top 82). 340 wide, radius 18, padding 18, gap 14.
  - Title row: "Screenshot" (500), the size in Geist Mono `dim`, close 28.
  - Thumbnail 180 high, radius 12, `object-fit: cover`, top-aligned.
  - Caption "Full page · site" in `dim` (plus "Cut at 16,384 px" when cut).
  - Buttons on the right: **Save** (`sel` pill with `download`) and **Copy** (main `ink` pill with `copy`). The main button is Copy, because pasting is the more common follow-up [owner question §7, Q6].
- **Toast.** Bottom centre of the page, 16 px up, 40 high, radius 20, `pop`, `edge`, icon + text (the design's toast in `design/source/src/main.html`). Shown for 4 s.
- **Motion.** Bar and card `popin` 150 ms. Scrim fades in over 120 ms. None under reduced motion.
- **Keyboard.** Ctrl+Shift+S opens the bar. Left/Right move between modes and Enter picks. In selection mode, Enter takes the visible area and Esc cancels. On the card, focus starts on Copy; Tab moves to Save, then Close; Esc closes.
- **Accessibility.** The bar is a toolbar with radio-like segments (`aria-checked` equivalents through `ViewAccessibility`). The card is a dialog named "Screenshot". The toasts are polite status announcements. Mouse-only region drawing is acceptable because the visible-area path exists from the keyboard.
- **Light and dark** from tokens. In selection mode the scrim covers the page only (y ≥ 84), like the page-modal scrim.

### 4.4 Files

- **Patch `extras/0005`.**
  - `chrome_command_ids.h` (55660–55663).
  - `accelerator_table.cc` (Ctrl+Shift+S).
  - `browser_command_controller.cc` (enable for normal windows, not when `prefs::kDisableScreenshots`; execute).
  - `chrome/browser/image_editor/screenshot_flow.cc`: colours from parameters or the colour provider, corner dots, size label, Enter = visible.
  - `chrome/browser/ui/toolbar/app_menu_model.cc`: "Screenshot  Ctrl Shift S" in More, next to "Save page as".
  - BUILD deps, the strings part, and the pref registration.
- **New `src-overlay` files.**
  - `chrome/browser/orbverse/screenshot/`: `screenshot_controller.{h,cc}` (per-tab: mode, flow, result), `full_page_capture.{h,cc}` (the DevTools client), `screenshot_save.{h,cc}` (file name, download), `BUILD.gn`.
  - `chrome/browser/ui/views/orbverse/screenshot/`: `capture_bar_view.{h,cc}`, `screenshot_card_view.{h,cc}`, `BUILD.gn`.
- **Toasts.** Through the toast framework (§6b): `kOrbverseScreenshotCopied` and `kOrbverseScreenshotSaved`.

### 4.5 Impact

- **Privacy:** local only. No upload, no Lens, no sharing hub. The capture never includes browser UI or other windows: it uses the WebContents view only.
- **Security:** the DevTools client is in-process and trusted, attaches to the active tab only, and detaches right after. Policy `DisableScreenshots` disables the commands.
- **Performance:** zero while idle. During a full-page capture, the page re-lays out once at its full height, which can take a few hundred ms on long pages [U: measure]. The PNG for 1200 × 16,384 is about 79 MB as a bitmap, so it is kept compressed and decoded only for the thumbnail (downscaled).
- **Compile risk:** medium. `DevToolsAgentHostClient` overrides (`DispatchProtocolMessage(host, span<const uint8_t>)`, `AgentHostClosed`) [U: 159 signatures], `ScreenshotFlow` API visibility, clipboard and download APIs.
- **Effort:** 3–4 days.

### 4.6 Tests

- [ ] Ctrl+Shift+S opens the bar in the last mode.
- [ ] Selection: drag, then the card appears with the right pixel size. Enter with no drag takes the visible area. Esc cancels.
- [ ] Visible area at 100 %, 150 % and 200 % scaling gives the right pixel dimensions.
- [ ] Full page on a long article gives the whole height. On a page taller than 16,384 px, the card says it was cut.
- [ ] Full page on a page with a sticky header shows the header once.
- [ ] Copy, then paste into Paint, gives the same image. Save puts a PNG in Downloads, and it appears in the downloads bubble.
- [ ] Works in private windows (files are saved only on Save).
- [ ] With the `DisableScreenshots` policy, the commands are hidden.
- [ ] On a Widevine video page, the video area is black and nothing crashes.
- [ ] No network request is made.
- [ ] Narrator reads the bar and card.

---

## 5. Auto picture-in-picture on tab switch

### 5.1 What Chromium 159 has

- `AutoPictureInPictureTabHelper` [V]. It enters picture-in-picture when the tab is hidden if:
  - the page is https or file;
  - it is playing with audio focus and was recently audible, **or** it uses the camera or microphone;
  - the page registered for it (`is_enter_auto_picture_in_picture_available_`): Media Session `enterpictureinpicture`, or browser-initiated when `can_enter_browser_initiated_autopip`;
  - no other picture-in-picture window is open;
  - the content setting is not Block (and not Ask in private windows).
- Content setting `AUTO_PICTURE_IN_PICTURE`, key `"auto-picture-in-picture"`, **default Ask**, secure origins only [V: `content_settings_registry.cc` 632–641]. After the first auto pop-out, Chromium shows its Allow / Don't allow overlay (`AutoPipSettingHelper`) [V].
- **Browser-initiated** pop-out for any playing video (no page opt-in) is `blink::features::kBrowserInitiatedAutomaticPictureInPicture`, status **experimental** (off), flag `#browser-initiated-automatic-picture-in-picture`. It needs the renderer heuristics `AutoPictureInPictureVideoHeuristics` (experimental). There is also a dry-run feature (off) [V: `runtime_enabled_features.json5`, `about_flags.cc` 9408, `media_switches.cc` 430].
- URL safety: with `safe_browsing_mode=0` (ungoogled `flags.gn` [V]), `SAFE_BROWSING_AVAILABLE` is false, so the check passes straight away (`OnUrlSafetyResult(true)`) [V]. There is no Google lookup.
- `kAutoPictureInPictureOnWindowOccluded` (pop out when the whole window is covered) is off [V]. It stays off.

### 5.2 Recommendation

- **Settings > Appearance** (the "Tabs" group, next to "Tab hover previews") gets a new switch: **"Pop out playing videos when you switch tabs"**, with the subtitle "A video with sound keeps playing in a small window. Video calls ask first." It is **off by default**. Pref `orbverse.media.auto_pip_on_tab_switch`.
- Enable `BrowserInitiatedAutomaticPictureInPicture` and `AutoPictureInPictureVideoHeuristics` by default (Orbverse feature defaults, the same place speed/security set feature states [U: Orbverse's feature-override file]).
- In `AutoPictureInPictureTabHelper::IsEligibleForAutoPictureInPicture` (or `GetAutoPipReason`), when the reason is **browser-initiated** and the pref is off, return false. When the pref is on, treat the content setting's **Ask as Allow** for the browser-initiated case only, so there is no overlay on every new site: the switch itself is the consent. Block still wins.
- Pages that register themselves (video calls) keep Chromium's behaviour (Ask), and private windows keep Ask = Block.
- The PiP window itself (`video_overlay_window_views.cc`) is already covered by the design (`SmallPlayer.png`, DESIGN "Picture in picture … Covered"). Not restyled.

### 5.3 UI spec

The Settings row reuses webui/0006 row metrics: 44 high, label 13/20 `ink`, subtitle `dim`, switch 36 × 22 on the right. There is no new prompt. In the address bar, Chromium's own page-info entry for the "Automatic picture-in-picture" permission still lets users block a site (`kAutoPictureInPicturePageInfoDetails` is on [V]).

### 5.4 Files

- **Patch `extras/0006`.**
  - Feature defaults [U file].
  - `chrome/browser/picture_in_picture/auto_picture_in_picture_tab_helper.cc` (the gate and Ask → Allow for browser-initiated).
  - `chrome/browser/prefs/browser_prefs.cc` (register).
  - `chrome/browser/extensions/api/settings_private/prefs_util.cc` (allowlist).
  - Settings `appearance_page` (the row).
  - `settings_localized_strings_provider.cc` (strings).
- **New `src-overlay` file:** `chrome/browser/orbverse/media/auto_pip_prefs.h`, next to `widevine_prefs.h`.

### 5.5 Impact

- **Privacy:** none (local). **Security:** pop-outs are limited to https and file pages with audible playback, as Chromium does.
- **Performance:** with the renderer heuristic on, a playing video element tracks its visibility and size. That is cheap, only while playing, and nothing runs for pages without video [U: measure with the benchmark workflow]. If the benchmark shows any cost, keep the blink feature off and pass it only when the pref is on, at the next start ("Takes effect after restart"). That fallback is noted for the owner.
- **Compile risk:** low.
- **Effort:** about 1 day.

### 5.6 Tests

- [ ] Switch off (default): a YouTube video does not pop out on tab switch.
- [ ] Switch on: it pops out and returns when the tab is shown again. No Allow overlay appears.
- [ ] A video call page (camera on) still asks the first time, as Chromium does.
- [ ] A site set to Block in Site settings never pops out.
- [ ] Private window: no pop-out for plain videos (Ask = Block) unless the user allows the site.
- [ ] Muted or paused video: no pop-out.
- [ ] Pages without video: CPU unchanged (benchmark).

---

## 6. Leftovers

### 6a. Settings list of forget-on-close sites

- **Now:** sites are added and removed only from the lock-icon bubble (`ForgetSiteRowView`). That row sets `orbverse.security.forget_on_close_sites` **and** the site's cookies to session-only [V in repo].
- **Plan:** in `settings-orbverse-privacy` (security/0020), under "Delete when Orbverse closes", add a row "Sites forgotten when closed" with a count. It opens an inline list, using the same pattern as "Sites with protections off" in the same element [V in repo].
  - Each row: favicon (`chrome://favicon2`), site key, and a "Remove" text button.
  - Remove does two things: it removes the entry from the list pref (allowlisted as `kList` in `prefs_util.cc`), and it resets the site's cookie exception through the existing `SiteSettingsPrefsBrowserProxy.resetCategoryPermissionForPattern(pattern, '', COOKIES, false)`. It resets only if the exception is session-only [U: read it via `getExceptionList(COOKIES)` first]. So no new C++ is needed.
  - Empty state: "None. Turn on “Forget this site when I close it” in a site’s lock-icon menu."
  - There is no "Add" field. Adding a site needs registrable-domain logic, which belongs in C++. It stays in the bubble, which keeps this simple.
- **UI.** Rows 44 high, two-line rows per DESIGN §1.3. "Remove" is a `sel` pill (32 high). Removing a row animates its height to 0 over 150 ms (none under reduced motion). Keyboard: Tab to each Remove, Enter. Accessibility: list role, Remove labelled "Remove tidelines.example".
- **Files:** `extras/0007`: `prefs_util.cc`, `orbverse_privacy.{ts,html.ts}` (overlay), `settings_localized_strings_provider.cc`, the strings part.
- **Impact:** privacy-positive (visible and reversible), performance none, risk low, about 0.5 day.
- **Tests:**
  - [ ] Add from the bubble; it appears in Settings.
  - [ ] Remove in Settings; the bubble switch shows off, and the cookie exception is gone.
  - [ ] A user-set Block exception is not removed.

### 6b. Alt+Shift+S on-screen confirmation

- **Now:** `IDC_ORB_TOGGLE_SITE_PROTECTIONS` flips Protections and reloads with no feedback, apart from the shield icon (security/0026) [V in repo].
- **Plan:** use Chromium's toast framework (`chrome/browser/ui/toasts/`, `ToastController`, `ToastRegistry`, `ToastSpecification::Builder` with `AddActionButton`, `ToastId` enum) [V].
  - Register `ToastId::kOrbverseProtectionsOff` ("Protections off for $1", Lucide `shield-off`, action **Undo**) and `kOrbverseProtectionsOn` ("Protections on for $1", `shield`, action **Undo**). New ids are appended after the last value (there is a `kMaxValue` and an `enums.xml` mirror; update both [U: is `enums.xml` checked at compile time? It is not built by CI]).
  - Show it after `ToggleForWebContents` returns.
  - Undo toggles back and reloads.
  - Screenshot toasts (§4) use the same framework.
- **Toast style** (once, for all toasts; none are matched to the design yet): `toast_view.cc` gets a pill 40 high, radius 20, `pop`, `edge` shadow, Geist 13/20, icon 16 `dim`, and the action as a `sel` pill 28 high (the design's toast in `src/main.html`). Chromium places toasts at the **top centre of the page** [U]. The design's NTP toast sits at the bottom. Recommendation: keep Chromium's position for browser toasts, because they appear where the eyes are after a keyboard shortcut (§7, Q7). Motion: fade and slide 150 ms, none under reduced motion. Accessibility: Chromium's toasts are polite live regions [U].
- **Files:** `extras/0008`: `chrome/browser/ui/toasts/api/toast_id.h`, `toast_service.cc` (registration), `chrome/browser/ui/toasts/toast_view.cc` (style), the security/0026 hook (`browser_command_controller.cc` case) or `orbverse_protections.cc` (overlay), strings, icons.
- **Impact:** privacy and performance none, risk low to medium (toast APIs change often), about 0.5–1 day.
- **Tests:**
  - [ ] Alt+Shift+S shows the toast with the site name.
  - [ ] Undo restores and reloads.
  - [ ] The toast disappears after its timeout.
  - [ ] Narrator announces it.

### 6c. Private-window NTP suggestions (no history)

- **Now:** the private page (`incognito_tab.{html,js}`, ntp/0002) has the prompt box without a list, on purpose (M1 doc).
- **Plan:** show **search suggestions only**, the same ones the private window's address bar already shows. Never history, bookmarks or open tabs.
  - Add a small `WebUIMessageHandler`, `OrbversePrivateNtpSuggestHandler`, to `NewTabUI` for the incognito type only (`chrome/browser/ui/webui/ntp/new_tab_ui.cc`, which already adds `ThemeHandler` [V]).
  - Message `orbverseQuerySuggest(text)` creates an `AutocompleteController` with **`kSearch` only**.
  - **Filter the result to `SEARCH_SUGGEST*` and `SEARCH_WHAT_YOU_TYPED` match types.** This matters: `ChromeAutocompleteProviderClient::GetHistoryService()` uses `EXPLICIT_ACCESS`, which for a private profile returns the regular history service [V]. So `SearchProvider` can add `SEARCH_HISTORY` rows from normal browsing. Those must be dropped.
  - JS renders the same list as the regular NTP (first row "Ask AI Mode: …" or "Search Google: …", then suggestions), with no history row.
  - Respect the "Improve searches" / suggestions setting: if it is off, show no list.
- **UI.** Identical to the regular NTP list (ntp/0001 CSS). The private page keeps its text and cookies row. Keyboard and accessibility the same as the regular box.
- **Privacy:** the same exposure as typing in the private address bar (the default engine's suggest endpoint, with no cookies from the regular profile). No history leaves the device or appears on screen. **Performance:** none until typing. One suggest request per keystroke, debounced as `SearchProvider` does.
- **Files:** `extras/0009`: `new_tab_ui.cc`, `ntp/BUILD.gn`, `incognito_tab.{js,css,html}` (edits after ntp/0002), and the new overlay `chrome/browser/ui/webui/ntp/orbverse_private_ntp_suggest_handler.{h,cc}`.
- **Risk:** low to medium (classic `chrome.send` page). About 1–1.5 days.
- **Tests:**
  - [ ] Typing in the private NTP shows Google suggestions.
  - [ ] A term searched earlier in a normal window never appears as a "history" row.
  - [ ] With suggestions turned off, there is no list.
  - [ ] Arrow keys, Enter and Esc work as on the normal NTP.

### 6d. NTP shortcut tile hue by site

- **Now:** hues follow position (`.tile:nth-child(9n+k)` in the most_visited CSS of ntp/0001), so a site's colour changes when tiles move [V in repo].
- **Plan:** compute the hue in C++ so it uses the real registrable domain:
  - add `uint8 orbverse_hue` to `MostVisitedTile` in `ui/webui/resources/cr_components/most_visited/most_visited.mojom` [V struct];
  - set it in `chrome/browser/ui/webui/cr_components/most_visited/most_visited_handler.cc` [V file] as `FNV-1a-32(lowercase(GetDomainAndRegistry(url, INCLUDE_PRIVATE_REGISTRIES))) % 8 + 1`, mapping to blue, orange, cyan, pink, green, purple, yellow, red (the existing order);
  - use 0 = grey for tiles without a registrable domain (IP addresses, `file:`, intranet hosts);
  - in `most_visited.ts`, set `data-hue` on each tile, and replace the `nth-child` rules with `[data-hue="k"]` rules (same tint variables, same picture-background override).
  - Stable across sessions, machines and reordering. `mail.example.com` and `example.com` share a colour by design.
- **Privacy:** none (local hash). **Performance:** one hash per tile per render.
- **Files:** `extras/0010`: the mojom, the handler, `most_visited.ts`, `most_visited.css` (edits after ntp/0001). Chrome's own NTP shares the component; it ignores the field.
- **Risk:** low to medium (shared mojom). About 0.5–1 day.
- **Tests:**
  - [ ] Reordering tiles keeps each site's colour.
  - [ ] The same site has the same colour after restart and on another PC.
  - [ ] An IP-address tile is grey.
  - [ ] On a picture background, tiles still use dark glass.

### 6e. Speed report startup history

- **Now:** the Speed report shows the means of `Startup.BrowserWindow.FirstPaint` and `Startup.FirstWebContents.NonEmptyPaint3` for **this session only** (`speed_report_handler.cc`) [V in repo]. SPEED-PLAN lists history as remaining.
- **Plan:**
  - Local-state pref `orbverse.speed.startup_history`: a list, newest last, at most 30 entries, each `{"t": <seconds since epoch>, "w": <window first paint ms>, "p": <first page paint ms or absent>}`. Registered in `browser_prefs.cc` `RegisterLocalState`.
  - Recorder: `orbverse::speed::StartupHistoryRecorder` is created in the browser-main post-start hook. It uses two `base::StatisticsRecorder::ScopedHistogramSampleObserver`s on the two histograms [U: 159 class name]. When it gets the first sample of each, or after 60 s, it appends one entry, then destroys itself. That is one pref write per launch (batched by `ImportantFileWriter`), and nothing afterwards.
  - Startups that Chromium does not measure (for example, background starts) record nothing.
  - Page: the "Startup" card gets a row "Last 10 starts". It shows a small bar chart (10 bars, 4 px wide, `dim`, the latest `ink`) and the median, as text ("Median 640 ms · fastest 410 ms").
  - "Copy report" includes the list.
  - A "Clear" link in the card empties it.
  - Mojom: add `array<StartupSample> history` to `Startup` (speed/0013's `speed_report.mojom`).
  - The design picture `SpeedReport` is still to be drawn (SPEED-PLAN), so this row follows V1_SpeedReport's card style.
- **Privacy:** timings only, local, never sent; cleared with "Clear". **Performance:** one observer for a few seconds at startup and one small pref write.
- **Files:** `extras/0011`: `browser_prefs.cc`, `prefs/BUILD.gn`, the browser-main hook [U: `ChromeBrowserMainParts::PostBrowserStart` or an Orbverse `ChromeBrowserMainExtraParts`], plus overlay edits to `speed_report.mojom`, `speed_report_handler.cc`, `speed_report.html/ts`, and the new `chrome/browser/orbverse/speed/startup_history.{h,cc}`.
- **Risk:** low. About 1 day.
- **Tests:**
  - [ ] Ten launches show ten bars. The 31st launch drops the oldest.
  - [ ] "Clear" empties the list.
  - [ ] A crash or forced kill records nothing wrong (entries are written only when complete).
  - [ ] Copy report includes the history.

### 6f. Implementation of sections 4, 5 and 6 (2026-12-29, not compiled yet)

Lane C of the extras block: patches `extras/0040`–`0047` (0048–0059 free),
command ids 55660–55663 (55664–55699 free), strings in
`src-overlay/chrome/app/orbverse_capture_strings.grdp`. The block sits at the
end of `patches/series`, after `extras/0001` (command bar). Owner decisions
applied: Copy is the card's main button (Q6), toasts at the top centre
(Chromium's place, Q7), Ctrl+Shift+S.

| Patch | Content |
|---|---|
| `0040-orbverse-toasts-and-icons` | grd part line; Lucide `camera`, `scroll_text`, `shield`, `shield_off`, `square_dashed_mouse_pointer`; `ToastId` 80–83 (`kOrbverseScreenshotCopied/Saved`, `kOrbverseProtectionsOff/On`) registered in `toast_service.cc` (protections: Undo + close, kept across the reload). |
| `0041-screenshot-tool` | Ids, Ctrl+Shift+S, controller hook (`orbverse::screenshot::ExecuteScreenshotCommand`), More menu row, `ScreenshotFlow` restyle (scrim .45, 1.5 px `#F2F2F2` edge, 5 px dots, size pill, Enter = visible area), `orbverse.screenshot.last_mode`, links the src-overlay targets. |
| `0042-auto-pip-setting` | Runtime features stable, tab-helper gate and Ask = Allow for the browser-initiated case only, Settings > Appearance row, allowlist, strings. |
| `0043-forget-sites-settings` | Allowlist (`kList`) and strings; the list itself is in `orbverse_privacy.{ts,html.ts}` (overlay). |
| `0044-protections-toast` | Toast after `ToggleForWebContents` in the security/0026 hook. |
| `0045-private-ntp-suggestions` | `OrbversePrivateNtpSuggestHandler` (overlay) on the incognito `NewTabUI`, first-row strings, list in `incognito_tab.*`. |
| `0046-ntp-tile-hue-by-site` | `MostVisitedTile.orbverse_hue`, FNV-1a in the handler, `[data-hue]` CSS. |
| `0047-speed-startup-history` | Local State list, `StartupHistoryMainExtraParts` registered in `chrome_browser_main.cc`; Speed report mojom, handler and page (overlay). |

New src-overlay code: `chrome/browser/orbverse/screenshot/` (prefs, commands
header, `FullPageCapture`, save, decode and thumbnail helpers),
`chrome/browser/ui/views/orbverse/screenshot/` (controller, capture bar,
result card), `chrome/browser/orbverse/media/auto_pip_prefs.*`,
`chrome/browser/orbverse/speed/startup_history*`,
`chrome/browser/ui/webui/ntp/orbverse_private_ntp_suggest_handler.*`. The
command bar lists `take_screenshot` (suggested), `screenshot_visible`,
`screenshot_full_page` and `screenshot_selection`.

Resolved [U] items:

- **DevTools client (159):** `DevToolsAgentHostClient::DispatchProtocolMessage(DevToolsAgentHost*, base::span<const uint8_t>)` and `AgentHostClosed(DevToolsAgentHost*)` are the only pure virtuals. `DevToolsAgentHost::GetOrCreateFor(WebContents*)` gives the frame target, so `Page.*` needs no `Target.attachToTarget`. `AttachClient` returns false when policy refuses; the controller then takes the visible area.
- **Save:** written straight to the profile's download folder (`DownloadPrefs::DownloadPath()`, `base::GetUniquePath`) on the thread pool. The old bubble's data-URL download is not used, because a full-page PNG is larger than Mojo's 2 MB URL limit. So the file does **not** appear in the downloads bubble or list; the toast says "Saved to Downloads".
- **Views:** in 159, `BubbleDialogDelegateView`'s constructor is private to a friend list. The bar and the card therefore subclass `LocationBarBubbleDelegateView`, as the ad-block panel does.
- **Toasts:** `ToastSpecification` requires a close button with an action button. Toasts close on `PrimaryPageChanged` unless `SetPersistOnNavigation()`. Position: Chromium's default (top centre). The toast restyle in `toast_view.cc` is **not done** (left to the theme work).
- **Feature defaults:** blink runtime features are switched with `status: "stable"` in `runtime_enabled_features.json5` (as in security/0021), not in `chrome_feature_list_creator.cc`.
- **Startup history:** no histogram observer. One check 15 s after `PostBrowserStart` (again at 60 s) reads the same histograms as the Speed report.
- **Autocomplete match types** are `omnibox::AutocompleteMatchType` in 159. The private-page filter keeps only `kSearchSuggest`, `kSearchSuggestEntity` and `kSearchSuggestTail`.

Not done: the height animation when a forgotten-sites row is removed, and
`enums.xml` entries for the new toast ids (not built).

---

## 7. Questions for the owner (real decisions only)

1. **Ctrl+K and websites.** The recommendation is that Slack, GitHub, Docs and other sites keep their own Ctrl+K: the command bar opens only when the page does not use the key, or when focus is in the address bar or tabs. The alternative is that Ctrl+K always opens the command bar, even on those sites (sites lose their shortcut).
2. **Command bar in the menu.** Add a "Command bar  Ctrl K" row to More (recommended, for discoverability), or keep it keyboard-only?
3. **Split view tab strip.** Show a split as one pill holding both tabs (recommended; matches "nothing boxy"), or as two normal tabs side by side?
4. **Reading-mode icon in the address bar.** Chromium shows a "Reading mode" chip on article pages. Hide it (recommended; minimal, and the menu, Alt+Shift+R, F9 and the command bar remain) or keep it?
5. **Geist everywhere.** Bundling Geist (about 70 KB, OFL) for Reading mode also makes every Orbverse WebUI page (Settings, NTP, History…) use Geist on PCs that don't have it installed. That is the design's intent. Confirm.
6. **Screenshot main button.** Copy (recommended) or Save as the main (white) button on the result card?
7. **Toast position.** Browser toasts (protections on or off, screenshot copied or saved) at the top centre of the page (Chromium's place, recommended) or bottom centre like the design's NTP undo toast?

The defaults this plan takes without asking:

- Picture-in-picture switch off by default (the request said "optional").
- Reading mode opens full tab (owner's `Reading.png`).
- No "Add site" field in the forget-on-close list.
- Full-page capture cut at 16,384 px.

---

## 8. Verification log

Fetched from `raw.githubusercontent.com/chromium/chromium/159.0.8154.112/`: `tools/gritsettings/resource_ids.spec` and `README.md`; `chrome/app/chrome_command_ids.h`; `chrome/browser/ui/accelerator_table.cc`; `chrome/browser/ui/browser_command_controller.cc`; `chrome/browser/ui/browser_commands.cc`; `chrome/browser/ui/ui_features.cc`; `chrome/common/chrome_features.cc`; `chrome/browser/about_flags.cc`; `chrome/browser/ui/tabs/split_tab_menu_model.cc`; `chrome/browser/ui/tabs/split_tab_util.h`; `components/split_tabs/split_tab_visual_data.h`; `components/tabs/public/split_tab_data.h`; `chrome/browser/ui/views/frame/{multi_contents_view,multi_contents_resize_area,contents_container_view,contents_container_outline}.cc`; `chrome/browser/ui/views/frame/{multi_contents_view_mini_toolbar,multi_contents_drop_target_view,multi_contents_view_drop_target_controller}.h`; `chrome/browser/sessions/session_service.h`; `chrome/browser/ui/read_anything/read_anything_controller.{h,cc}`; `read_anything_prefs.cc`; `chrome/browser/ui/webui/side_panel/read_anything/read_anything_untrusted_ui.cc`; `chrome/browser/resources/side_panel/read_anything/BUILD.gn`; `chrome/browser/reader_mode/BUILD.gn`; `ui/accessibility/accessibility_features.{h,cc}`; `components/web_distiller/core/web_distiller_features.cc`; `chrome/browser/image_editor/screenshot_flow.{h,cc}`; `chrome/browser/ui/views/sharing_hub/screenshot/screenshot_captured_bubble.cc`; `chrome/browser/sharing_hub/sharing_hub_features.cc`; `chrome/browser/ui/lens/lens_overlay_controller.h`; `third_party/blink/public/devtools_protocol/domains/Page.pdl`; `content/public/browser/devtools_agent_host.h`; `chrome/browser/picture_in_picture/auto_picture_in_picture_tab_helper.{h,cc}`; `auto_pip_setting_helper.h`; `media/base/media_switches.cc`; `third_party/blink/renderer/platform/runtime_enabled_features.json5`; `components/content_settings/core/browser/content_settings_registry.cc`; `chrome/browser/ui/toasts/api/{toast_id,toast_specification,toast_registry}.h`; `chrome/browser/ui/toasts/{toast_service,toast_view,toast_features}.cc`; `toast_controller.h`; `components/omnibox/browser/{open_tab_provider,bookmark_provider,history_quick_provider,builtin_provider,autocomplete_provider}.h`; `actions/omnibox_pedal_concepts.h`; `chrome/browser/ui/views/bubble/webui_bubble_dialog_view.h`; `chrome/browser/ui/webui/tab_search/tab_search_ui.h`; `ui/webui/resources/cr_components/most_visited/most_visited.mojom`; `chrome/browser/ui/webui/cr_components/most_visited/most_visited_handler.cc`; `chrome/browser/ui/webui/ntp/new_tab_ui.cc`; `chrome/browser/autocomplete/chrome_autocomplete_provider_client.cc`.

Returned 404, so these do not exist in 159: `chrome/browser/ui/commander/commander.h`, `commander_backend.h`, `chrome/browser/ui/views/commander_frontend_views.h`, `chrome/browser/dom_distiller/tab_utils.h`, `chrome/browser/web_distiller/tab_utils.h`, `chrome/browser/resources/side_panel/read_anything/app.ts` (a different file name), `chrome/browser/share/share_features.cc`.

ungoogled-chromium `159.0.8154.112-1` (cloned): `patches/core/ungoogled-chromium/disable-ai.patch` (ScreenAI and read_anything hunks), `disable-fonts-googleapis-references.patch` (web_distiller only), `flags.gn` (`safe_browsing_mode=0`). No patch touches the split, tab-search, toast, picture-in-picture or screenshot-flow files.
