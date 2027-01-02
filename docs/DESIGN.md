# ORBVERSE design spec

This document is the engineering-facing summary of the owner's ORBVERSE UI design. It covers the tokens, the components, every designed screen and the Chromium surface it maps to, the gaps the original design left open, and the screens added to close them. It also lists where the design conflicts with `docs/PLAN.md` and with earlier instructions.

The design files are in `design/`:

| Path | What it is |
|---|---|
| `design/pictures/*.png` | The owner's 72 original screens. They are unchanged. |
| `design/pictures-new/*.png` | 61 new pictures: 60 screens for surfaces the original left out, plus the `AddressBar.png` sheet. |
| `design/Orbverse.html` | A clickable prototype that works offline and includes every original and new screen. Open `Orbverse.html#AddrCentred`, for example. |
| `design/source/` | The design's own readable source. Rebuild instructions are at the end of this document. |
| `design/DESIGN-GUIDE.md` | The designer's original guide. It records the owner's decisions and is still the reference for wording and intent. |
| `design/licences/` | Licence notices for Lucide, Geist, Newsreader and React. |

Status words used below:

- **Covered**: an original picture shows the surface.
- **Partly**: the original shows it only as a spec sheet (`Menus.png`, `Dialogs.png`, `Features.png`), or shows a different state.
- **Missing**: no original design.
- **New**: drawn in `design/pictures-new/`.

---

## 1. Design tokens

### 1.1 Colour

The default palette is monochrome. There is no accent colour: white marks the main button in dark mode, and black in light mode.

| Token | Dark | Light | Use |
|---|---|---|---|
| `base` | `#191919` | `#F7F7F7` | Window frame, tab row, address row, new tab page, Orbverse pages |
| `fill` | `#272727` | `#E9E9E9` | Address bar at rest, current tab, filled buttons |
| `pop` | `#242424` | `#FFFFFF` | Menus, prompts, bubbles, find bar, hover card |
| `sel` | `#323232` | `#EFEFEF` | Picked option, hovered row, address bar while typing, secondary pill buttons, input fields inside prompts |
| `ink` | `#F2F2F2` | `#171717` | Active text and icons; main button background |
| `dim` | `#A0A0A0` | `#5E5E5E` | Everything else: secondary text and idle icons |
| `off` | `#6B6B6B` | `#8A8A8A` | Track of a switch that is off |
| `caution` | `#F5A524` | `#9A4D00` | Not secure, bad certificate, dangerous site or file |
| `live` | `#FF7A70` | `#C8281E` | A site is using your location, camera or microphone |
| `edge` (shadow) | `0 12px 48px rgba(0,0,0,.55)` | `0 12px 48px rgba(0,0,0,.16)` | The only shadow. Used on floating panels. |
| Hover on the address bar *(new)* | 50 % `fill` + 50 % `sel` (`#2D2D2D`) | (`#ECECEC`) | Pointing at the centred bar |
| Selection in the address bar *(new)* | `ink` at 26 % | `ink` at 26 % | The full address picked on focus |
| Page-modal scrim *(new)* | `rgba(0,0,0,.45)` | `rgba(0,0,0,.16)` | Behind JS dialogs and HTTP auth. It covers the page only, from y = 84 down. |
| Find highlight | `#FFE9B8`, current `#FFB224`, text `#171717` | same | Find in page |

Tab group colours: each group's name is drawn in its colour, on a pill of the same colour at 12 % (`1F` alpha in dark, `1A` in light).

| Group | Dark | Light |
|---|---|---|
| Gray | `#A8A8A8` | `#5C5C5C` |
| Blue | `#7FB0FF` | `#2457C5` |
| Red | `#FF8A80` | `#B3261E` |
| Yellow | `#E9C46A` | `#7A5A00` |
| Green | `#7FD1A0` | `#1E6B3C` |
| Pink | `#F29AC0` | `#A3275F` |
| Purple | `#BFA2FF` | `#6233C4` |
| Cyan | `#74D3DC` | `#0B6470` |
| Orange | `#F2A268` | `#9A4D00` |

**Window tint** (Settings, Appearance, Colour) mixes the hue into `base`, `fill`, `pop` and `sel`:

- Dark: 7 % into `base`, 10 % into `fill`.
- Light and the remaining amounts: see `tones()` in `design/source/src/more.js`.

Grey text must keep at least 4.5:1 contrast on every tint.

New-screen avatars (profiles) use the group hues: initials in the hue, on the hue at 20 % in dark and 15 % in light.

### 1.2 Type

UI text is Geist. Technical values use Geist Mono. The sample web pages use Newsreader, but that font is sample content only.

| Style | Size / line height | Weight |
|---|---|---|
| Window, menus, rows | 13 / 20 | 400 |
| Group name, prompt title | 13 / 20 | 500 |
| Page title (Orbverse pages) | 24 / 32 | 500 |
| Error title | 28 / 34 | 500 |
| Error body | 15 / 23 | 400 |
| Technical values (Geist Mono) | 13 / 20 (12 on error codes) | 400 |

Wording uses British spelling ("Colour") and short, plain sentences.

### 1.3 Size and shape

| Part | Value |
|---|---|
| Tab row | 40 high. Tabs 32 high, 12 corners, up to 220 wide. Below 96 wide, every tab except the current one shrinks to its icon (36). Gap between tabs 4. |
| Window buttons | 46 × 40 (Windows style) |
| Address row | 44 high, padding `0 8 6`. Bar 36 high, radius 18 (fully round), fills the width. |
| Toolbar buttons | 32 × 32, radius 16 |
| Icons | Lucide only (§15), stroke 1.5 at 24. Toolbar 18 px, address bar status and page action icons 16, menus 16, tab close buttons 14. 18 in the zoom bubble and media panel buttons, 20 for the swipe arrow and card headers, 24 on error pages. Owner rule (2026-12-30): no Chromium icon anywhere in the browser UI. |
| Menus | 272 wide (context menus 264), radius 18, padding 8. Rows 32 high, radius 10, padding `0 12`. Sets are separated by an 8 px gap, never a line. |
| Prompts | 320–360 wide, radius 18, padding 18, gap 14. Buttons are 32-high pills with 14 padding. In permission prompts all buttons are equal: 34 high, `flex: 1`, all `sel`. |
| Two-line rows (lists, downloads, side panel) | 48 min height, padding `6 12`, radius 12 |
| Fields | 34–36 high, fully round, `sel` (in prompts) or `fill` (on pages) |
| Pages | 704 wide; 960 with a section list on the left (170 wide). Rows 44, 28 between sets. |
| Switch | 36 × 22, knob 16. On: track `ink`, knob `base`. Off: track `off`, knob `pop`. |
| Loading | 2 px line under the address row, `ink`, scaleX animation over 0.9 s. None under reduced motion. |
| Bookmarks bar | 34 high, off by default |
| Side panel | 300 wide (new AI panel: 340) |
| Split view gap | 8 |
| Focus | 2 px ring in `dim`, offset 1. Keyboard focus only (`:focus-visible`). |

Shape rules: no lines between rows, no outlines on tabs, fields or prompts. Use soft fills instead. Corners are 12 on tabs, 18 on menus and prompts, and fully round on buttons and fields.

### 1.4 Motion

Motion is nearly absent:

- The loading bar runs for 0.9 s.
- *(New)* The address-bar slide runs for 180 ms ease-out, using the flex-grow ratio in §2.1.
- Both are disabled under `prefers-reduced-motion`.

---

## 2. Components

### 2.1 Address bar, centred (new; replaces the original at-rest state)

This follows the user's requirement: the bar works exactly like Safari.

| State | Spec | Picture |
|---|---|---|
| At rest | The bar keeps its full width. The left inside slot is a spacer equal to the right slot. The centre holds a 16 px `lock` in `dim`, a 6 px gap, then the domain in `ink` with `www.` stripped. Reload (26 × 26, radius 13, 16 px icon) sits inside the bar at the **left** end (owner spec 2026-12-31); the domain stays centred on the whole bar. Back and Forward stay outside on the left. Bar padding is `0 5`. | `AddrCentred` |
| Hover | Bar background is the hover mix. Text cursor. Reload hover uses `sel`. | `AddrHover` |
| Click or Ctrl L | The domain slides from centre to the left edge while the path fades in, in `dim`, after it. Implementation: left spacer `flex-grow = (1−s)/(1+s)`, right spacer `flex-grow = 1`, path absolutely positioned after the domain with `opacity = s`, s from 0 to 1 over 180 ms. | `AddrSliding` |
| Focused | The field takes over, left-aligned, with the full address picked (selection = `ink` at 26 %). Background `sel`. Reload hides at once and the address glides from the centre into its place on the left (180 ms); the live icons hide. Esc or a blur glides it back to the centre and Reload fades back in (120 ms). Reduced motion: no glide, an instant swap. | `AddrFocused` |
| Typing | The bar and the suggestions are one connected rounded surface (first build fixes, 2026-12-31): the popup (`pop`, radius 18) wraps the bar and the bar takes the popup colour while it is open; the bar's own radius never changes. (Earlier: a separate card 42 px under the bar top, `Typing.png`.) | `AddrTyping` |
| Loading | Reload inside the bar becomes Stop (`x`). The 2 px line runs under the address row. | `AddrLoading` |
| Not secure / bad certificate | `triangle-alert` plus "Not secure" in `caution`, in place of the lock | `AddrNotSecure`, `ErrCertDate` |
| Private | 16 px `hat-glasses` in `dim` before the lock | `AddrPrivate` |
| Empty (new tab, unfocused) | 16 px `search` plus "Search or enter address" in `dim`, centred | `AddrNewTab` |
| Live and status icons | 24-wide slots, right of the text and before Reload: map-pin or camera in `live`; key, zoom or blocked pop-up in `ink`/`dim`. The left spacer grows by 30 per icon so the domain stays centred on the whole bar. | `AddrLight`, `CameraOn`, `PopupBlocked`, `SavePassword`, `Zoom` |
| Page icons (owner spec 2026-12-31, supersedes the row above) | Inside the pill, right: the page icons (star, password key, zoom, cookies, share, the ad blocker shield, reading mode...) are hidden at rest and fade/slide in (150 ms, ease-out, 20 ms apart) while the pointer is over the bar; they hide 250 ms after it leaves and while the address is focused or edited. They overlay their space, so the centred domain never moves. No blocked count on the shield. An icon that needs attention (a "Save password"-style chip, an anchored message, its bubble open) stays visible until dealt with; blocked pop-ups, camera or microphone in use, blocked downloads and permission chips always show. Outside the pill, right: the ⋯ menu and pinned buttons are static; downloads (while downloading or recently finished), extensions (only with at least one installed), media (while playing) and the side panel appear right next to the pill only when needed, and the pill's width glides (180 ms) to make room. Reduced motion: no fade, slide or glide. | `AddrCentred`, prototype |
| Small window | Same rules at 560 wide | `AddrNarrow` |
| Right-click | The original "The address bar" menu, now in place. "Always show full address" switches the bar to the original design. | `AddrMenu` |
| Setting | Settings, Appearance, "Address bar: Centred \| Full address". Centred is the default. | `SettingsLight` |

Sheet: `design/pictures-new/AddressBar.png`.

Prompts that come from the site (permissions, About this site) now open centred under the lock (`left = barCentre − width/2`). Prompts about the browser's own icons (password key, zoom, pop-up blocked) open under the right end of the bar.

### 2.2 Prompt card

The prompt card is the one shape from `Dialogs.png`:

- Background `pop`, radius 18, padding 18, gap 14, `edge` shadow.
- A title (500), with an optional second line in `dim`, or in `caution`/`live` for warnings.
- Optional labelled fields (34 high, `sel`, fully round, label column 72–80 wide in `dim`).
- Optional rows. Buttons are right-aligned pills. The main button is `ink` with `base` text; the others are `sel`.
- In permission prompts the buttons are equal, so no button pushes the user.

Anchors:

| Anchor | Use |
|---|---|
| Under the bar centre | The site asks |
| Under the bar's right end | Browser icons |
| Under the menu button | Browser messages: restore, update, downloads |
| Page centre at y = 220 with scrim | The page has to wait: alert, confirm, beforeunload, HTTP auth, unresponsive |

### 2.3 Menu panel

Menu panels use the same card with padding 8 and no buttons. They contain:

- Rows 32 high, radius 10, with 16 px icons in `dim` and shortcuts in `dim` on the right.
- A `chevron-right` on rows that open a submenu.
- A `check` on the picked row.

Two-line rows (48 min height) are used for downloads, profiles and workspaces. Progress is a 2 px track in `sel` with fill in `ink`, under the second line.

### 2.4 Other components (from the original design)

| Component | Spec |
|---|---|
| Tab strip | See §1.3. Close button only on the current tab and the hovered tab. Pinned tabs are icon-only and come first. Speaker icons at 14 px. |
| Hover card | 256 wide, `pop`, radius 18. Contains a 140-high page thumbnail (radius 12), title and host. *(New)* Sleeping tabs add a `moon` line: "Sleeping. 140 MB freed". Sleeping tabs are drawn at 50 % opacity in the strip. |
| Find bar | 320 × 44, radius 22, top-right at y 86. Shows count text in `dim` and chevron up, chevron down and close. *(New)* With no hits it reads "No matches". |
| Segmented pick | 28 high pills; picked = `sel` and `ink`, others transparent and `dim` |
| Error page | Max 480 wide, top padding 150. Optional 24 px caution triangle, 28/34 title, 15/23 body in `dim`, `fill` pill buttons (36 high), and the error code in Geist Mono 12 `dim`. |
| Swipe arrow *(new)* | A 48 px circle in `pop` with `edge` shadow and a 20 px arrow, 20 px from the left edge, vertically centred |

---

## 3. Inventory: original screens and the Chromium surface each maps to

Chromium paths are relative to `src/`. **[U]** marks paths that still need checking against the Chromium revision we build on.

### 3.1 Window

| Picture | Surface | Chromium area |
|---|---|---|
| Main | Whole window, clickable | `chrome/browser/ui/views/frame/browser_view.cc` |
| NewTab | New tab page (empty, bar focused) | Custom NTP WebUI (`chrome://newtab`, PLAN §6.4) |
| Groups | Tab strip with groups, pinned and muted tabs | `chrome/browser/ui/views/tabs/tab_strip.cc`, `tab_group_header.cc` |
| GroupEdit | Tab group editor bubble | `tabs/tab_group_editor_bubble_view.cc` |
| TabMenu | Tab context menu | `chrome/browser/ui/tabs/tab_menu_model.cc` |
| SideTabs | Vertical tabs | `views/tabs/vertical/…` (`vertical_tab_strip_region_view.cc`) [U] |
| Split | Split view | `chrome/browser/ui/views/frame/multi_contents_view.cc` [U] |
| SearchTabs | Tab search bubble | `chrome/browser/resources/tab_search/` (WebUI) |
| Typing | Omnibox popup | `views/omnibox/omnibox_popup_view_views.cc`, `omnibox_result_view.cc` |
| Menu, More | App menu and "More" submenu | `chrome/browser/ui/toolbar/app_menu_model.cc`, `views/toolbar/browser_app_menu_button.cc` |
| SideList | Side panel (reading list) and bookmarks bar | `views/side_panel/`, `views/bookmarks/bookmark_bar_view.cc` |
| NotSecure | Page info bubble, insecure | `views/page_info/page_info_bubble_view.cc` |
| Permission | Permission prompt (location) | `views/permissions/permission_prompt_bubble_base_view.cc` |
| Find | Find bar and download icon | `views/find_bar_view.cc`, `views/download/bubble/` |
| Reading | Reading mode | `chrome/browser/resources/side_panel/read_anything/` |
| Private | Incognito window | Frame and omnibox incognito styling |
| Narrow | Window at 560 px | Layout constants |
| TabPreview | Tab hover card | `views/tabs/tab_hover_card_bubble_view.cc` |
| SavedGroups | Saved tab groups on the bookmarks bar | `views/bookmarks/saved_tab_groups/` |
| SeveralTabs | Multi-select tab menu | `tab_menu_model.cc` |
| MoveTab | Move tab to window submenu | `tab_menu_model.cc` |
| NameWindow | Name window dialog | `views/frame/browser_frame…` / `name_window` dialog [U] |
| FullScreen | Fullscreen exit hint | `views/exclusive_access_bubble_views.cc` |
| SiteSearch | Omnibox keyword mode | `views/omnibox/omnibox_view_views.cc` keyword chip |
| Share | Copy link and QR code bubble | `views/qrcode_generator/`, `sharing_hub` |
| Playing | Global media controls | `views/global_media_controls/` |
| SmallPlayer | Picture in picture | `views/overlay/video_overlay_window_views.cc` |
| Cast | Cast dialog | `views/media_router/cast_dialog_view.cc` |
| Spelling | Text-box context menu with spelling | `chrome/browser/renderer_context_menu/render_view_context_menu.cc` |
| AppWindow | PWA window | `views/frame/web_app_frame_toolbar_view.cc` |
| ExtensionOpen | Pinned extension popup | `views/extensions/extensions_toolbar_container.cc` |

### 3.2 Orbverse pages (WebUI)

| Picture | Page |
|---|---|
| Settings, SettingsPrivacy, SettingsSites, SettingsData, SettingsColour, SettingsShortcuts, SettingsAddresses, AddressForm, SettingsCards, SettingsFonts, SettingsCaptions, SettingsWords, About | `chrome://settings/*` (`chrome/browser/resources/settings/`) |
| History | `chrome://history` |
| Downloads | `chrome://downloads` |
| Bookmarks | `chrome://bookmarks` |
| Passwords | `chrome://password-manager` |
| Extensions, ExtensionPage, ExtensionKeys | `chrome://extensions` |
| Clear | `chrome://settings/clearBrowserData` (shown as its own page) |
| Print | Print preview (`chrome/browser/resources/print_preview/`) |
| Welcome | `chrome://intro` / first run (`chrome/browser/ui/views/first_run…`) [U] |
| Offline, NotPrivate, Dangerous, Stopped | Net error page (`components/neterror/`), SSL interstitial (`components/security_interstitials/`), Safe Browsing interstitial, sad tab (`chrome/browser/ui/views/sad_tab_view.cc`) |
| Tasks | Task manager (`views/task_manager_view.cc`) |
| Flags | `chrome://flags` |
| Version, Graphics | `chrome://version`, `chrome://gpu`. These two are the worked examples of the "shared layout" used for 75 internal pages. |
| InternalPages | `chrome://chrome-urls` (shown as `orbverse://pages`) |
| PdfViewer | `chrome/browser/resources/pdf/` |
| ViewSource | `view-source:` |

### 3.3 Spec sheets

| Sheet | Contents |
|---|---|
| Foundations | Tokens |
| Icons | Lucide icon map |
| Menus | 12 context menus |
| Dialogs | 15 prompts |
| Features | Every Chromium feature and where it went |
| PagesMap | Every `chrome://` page and how it is handled |

---

## 4. Gap analysis

| Surface | Status before | Now | Extends | Picture(s) |
|---|---|---|---|---|
| Safari-style centred address bar: rest, hover, slide, focused, typing, loading, not secure, private, empty, light, narrow | Missing (the original bar is left-aligned with the path) | **New** | Main, Typing, NotSecure | `AddressBar`, `AddrCentred`, `AddrHover`, `AddrSliding`, `AddrFocused`, `AddrTyping`, `AddrLoading`, `AddrNotSecure`, `AddrPrivate`, `AddrNewTab`, `AddrLight`, `AddrNarrow` |
| Address bar right-click | Partly (Menus sheet) | **New** | Menus | `AddrMenu` |
| Page context menu | Partly (Menus sheet) | **New** | Menus | `MenuPage` |
| Link, image and selected-text menus | Partly (Menus sheet) | **New** | Menus | `MenuLink` (light), `MenuImage`, `MenuText` |
| Text-box, tab, tab-group, bookmark and extension menus | Covered (Spelling, TabMenu, GroupEdit, SavedGroups) or sheet | Unchanged | — | — |
| Download bubble while running | Partly (icon in Find; Downloads page) | **New** | Find, Downloads | `DownloadBubble` |
| Dangerous download warning | Partly (Dialogs card) | **New** | Dialogs | `DownloadDanger` (light) |
| HTTP basic auth | Partly (Dialogs card) | **New** | Dialogs | `SignIn` |
| JS alert, confirm and prompt | Partly (Dialogs cards) | **New**: alert and confirm. Prompt stays on the sheet. | Dialogs | `Alert`, `Confirm` (light) |
| beforeunload "Leave this page?" | Partly (Dialogs card) | **New** | Dialogs | `LeaveSite` |
| Page unresponsive | Missing | **New** | Dialogs | `Unresponsive` |
| Certificate interstitial variants | Covered (authority invalid) | **New**: expired certificate | NotPrivate | `ErrCertDate` (light) |
| Page info bubble, secure | Partly (insecure variant only) | **New** | NotSecure | `SiteSecure`, `CameraOn` |
| Permission: location | Covered | — | Permission | — |
| Permission: camera and microphone (with device pick) | Missing | **New** | Permission | `AskCamera` |
| Camera or microphone in use | Partly (Features lists `camera`/`mic` icons) | **New** | NotSecure | `CameraOn` |
| Permission: notifications | Missing | **New** | Permission | `AskNotify` (light) |
| Permission: clipboard | Missing | **New** | Permission | `AskClipboard` |
| Pop-up blocked | Missing | **New** | — | `PopupBlocked` |
| Password save and update | Partly (Dialogs card) | **New** | Dialogs | `SavePassword`, `UpdatePassword` (light) |
| Autofill dropdown | Missing (Dialogs has "Use your saved address?") | **New** | Dialogs | `Autofill` |
| Save payment card | Missing | **New** | SettingsCards | `SaveCard` |
| Zoom bubble | Partly (zoom row in the menu) | **New** | Menu | `Zoom` |
| Find with no results | Partly (logic only) | **New** | Find | `FindNone` |
| Sad tab / crash | Covered (Stopped) | — | — | — |
| Out of memory | Missing | **New** | Stopped | `ErrMemory` |
| Restore pages after crash | Partly (Dialogs card) | **New** | Dialogs | `RestorePages` |
| Update available / relaunch | Partly (Dialogs card "An update is ready") | **New**: reworded for an opt-in GitHub check | Dialogs, About | `UpdateReady` |
| Error pages: DNS, timeout, blocked | Missing (only offline) | **New** | Offline | `ErrNoSite`, `ErrTimeout`, `ErrBlocked`. Connection reset is defined in data (`FAULTS.reset`) but not drawn. |
| Profile picker and switcher (local, no accounts) | Missing; left out as "accounts" | **New**, needs owner decision | Menu | `ProfilePicker`, `ProfileSwitch`, `Profiles` |
| Workspaces: switcher, create, manage, export and import | Missing | **New** | Menu, Settings | `WorkspaceSwitch`, `WorkspaceNew`, `Workspaces` |
| Reading list | Covered (SideList) | — | — | — |
| Tab hover card | Covered | — | — | — |
| Tab audio and muted | Covered (Groups, Playing) | — | — | — |
| Sleeping (discarded) tabs | Missing | **New** | TabPreview | `Sleeping` |
| Overscroll back and forward arrow | Missing | **New** | — | `SwipeBack` |
| Right-drag mouse-gesture trail | Missing | Skipped. PLAN §7.1 recommends an extension in v1. | — | — |
| AI Mode search option | Missing | **New** (off by default) | Typing | `AiModeSuggest` |
| AI side panel | Missing | **New**: setup state (off by default) | SideList | `AiPanel` |
| First run | Covered (Welcome, one page) | — | — | — |
| Default-browser prompt | Partly (button on Welcome) | **New** | Dialogs | `DefaultBrowser` |
| `orbverse://pages` list | Covered (InternalPages) | — | — | — |
| Empty history, downloads and bookmarks | Partly (generic "Nothing here yet") | **New**: specific wording | History etc. | `HistoryEmpty`, `DownloadsEmpty` (light), `BookmarksEmpty` |
| Light theme of key screens | Partly (11 light originals) | **New**: menu, new tab, settings, plus light variants above | — | `MenuLight`, `NewTabLight`, `SettingsLight` |
| 1366 × 768 laptop | Missing (1200 and 560 only) | **New** | Groups | `Laptop` (1366 × 768) |
| Loading state | Partly (2 px bar in code) | **New** | — | `AddrLoading` |
| Picture in picture, media hub, cast, fullscreen hint | Covered | — | — | — |
| Translate | Removed (needs Google) | Skipped | — | — |
| OS file picker | OS-owned | Skipped | — | — |
| JS `prompt()`, external protocol, screen share picker, Bluetooth, extension install, passkey | Partly (Dialogs cards only) | Not placed in the window. The cards are enough to build from. | Dialogs | — |
| Skeleton loading of Orbverse pages | Missing | Not drawn. Orbverse pages are local and fast. | — | — |

Totals: the design has 72 original pictures, 66 screens and 6 spec sheets. The checklist above has 51 surfaces. Before this work, 10 were covered, 20 partly covered, 19 missing and 2 skipped on purpose (Translate needs Google; the file picker belongs to the OS). 37 rows now have new pictures. 61 new pictures were made: 60 screens plus 1 sheet.

---

## 5. New screens

All new pictures are 1200 × 760, apart from `Laptop` (1366 × 768) and `AddressBar` (a 1280 wide sheet). They are in `design/pictures-new/`:

| Group | Files |
|---|---|
| Address bar | `AddressBar`, `AddrCentred`, `AddrHover`, `AddrSliding`, `AddrFocused`, `AddrTyping`, `AddrLoading`, `AddrNotSecure`, `AddrPrivate`, `AddrNewTab`, `AddrLight`, `AddrNarrow`, `AddrMenu` |
| Context menus | `MenuPage`, `MenuLink`, `MenuImage`, `MenuText` |
| Site asks | `AskCamera`, `CameraOn`, `AskNotify`, `AskClipboard`, `PopupBlocked`, `SiteSecure` |
| Passwords and forms | `SavePassword`, `UpdatePassword`, `Autofill`, `SaveCard` |
| Zoom and downloads | `Zoom`, `DownloadBubble`, `DownloadDanger` |
| Tabs and page | `Sleeping`, `FindNone`, `SwipeBack` |
| Browser messages | `RestorePages`, `UpdateReady`, `DefaultBrowser` |
| Page has to wait | `Alert`, `Confirm`, `LeaveSite`, `SignIn`, `Unresponsive` |
| Error pages | `ErrNoSite`, `ErrTimeout`, `ErrBlocked`, `ErrMemory`, `ErrCertDate` |
| Workspaces | `Workspaces`, `WorkspaceSwitch`, `WorkspaceNew` |
| Profiles | `ProfilePicker`, `ProfileSwitch`, `Profiles` |
| AI (off by default) | `AiModeSuggest`, `AiPanel` |
| Empty, light, laptop | `HistoryEmpty`, `DownloadsEmpty`, `BookmarksEmpty`, `MenuLight`, `NewTabLight`, `SettingsLight`, `Laptop` |

The new screens come from the design's own template (`main.html`), kit and sample data, so they share every token and component. The additions are:

- `src/extra.js`
- `boards-new.mjs`
- A generic prompt-card block, the centred-bar block, the AI aside and the swipe arrow in `main.html`
- Three rules in `style.css`
- "Workspaces" and "Profiles" rows in the app menu. The Profiles row shows only when there is more than one profile.

`app.js` changed only by appending icon names to `ICONS`. `more.js` is unchanged; `build.mjs` and `standalone.mjs` gained the icon names and the `extra.js` include.

Known limit: `ProfilePicker` shows the picker card on an empty frame. The real picker is its own small window, and its window buttons are not drawn.

---

## 6. Conflicts that need the owner's decision

1. **Centred address bar and the designer's guide.** `DESIGN-GUIDE.md` says the owner turned down a centred bar ("nah i think the existing is fine"). The owner's latest instruction asks for a bar that is "exactly like Safari". The new screens follow the latest instruction and make Centred the default. Full address stays available as a setting, so either choice is cheap to keep.
2. **Lock icon or tune icon.** The user asked for a security icon in the centred bar, so the new screens use a `lock`. The original design, and Chromium since M117, use the "tune" (sliders) icon, because users read a lock as "this site is safe". Pick one before M3.
3. **Accent colour and font.** The master prompt and PLAN §5.1 say accent `#0E7AFF` and Inter. The design is monochrome with no accent, uses Geist (the owner said "use Geist"), and shows `#0E7AFF` only in the logo. PLAN §5.1 also specifies 4/6 px radii, 1 px borders on popups, no shadows and borders between areas. The design uses 12/18/full-round corners, no lines and one soft shadow. Recommendation: the design wins for the UI. Keep `#0E7AFF` for the brand mark only, and update PLAN §5.1, the "custom accent" setting and the Inter-font tasks (PLAN §5.3, M5 "Inter UI font option").
4. **Sizes.** PLAN §5.4 targets a 36 px toolbar, a 28 px omnibox and 28 px buttons. The design uses a 44 px address row, a 36 px bar and 32 px buttons. The tab row is 40 with 32 px tabs in both.
5. **Profiles.** The design left local profiles out because it counted them as accounts. PLAN §2 and §6.6 keep local profiles. The new profile screens are drawn without any account or sync, but the owner has not confirmed them.
6. **Updates.** Ungoogled-chromium has no auto-updater, and PLAN plans an opt-in GitHub release check. The original "An update is ready / Restart" card implies auto-update. The new `UpdateReady` reads "A new version is out … Get it" to match the plan.
7. **Search engine.** DuckDuckGo, Google and Kagi in the designs are placeholder sample content. **Decided 2026-12-28: Google is the default** (PLAN D8, `docs/SEARCH.md`); the engine list is Google, Bing, DuckDuckGo, Brave Search, Ecosia (+ Perplexity). AI Mode is a non-default engine entry (PLAN §7.2). Later UI task: the new tab page search box wording ("Search Orbverse" in the latest design) is left as it is for now.
8. **Safe Browsing, translate and location.** The design draws a dangerous-site page, a "Translate" menu line and a location prompt. Each depends on a Google service that ungoogled-chromium removes. The design guide already flags these. Context menus still show "Translate" lines from the original sheet; remove them if Translate stays out.
9. **Workspaces placement.** PLAN mentions a workspaces side panel. The new design uses an app-menu submenu, a create card and an `orbverse://workspaces` page, and no extra chrome. This matches the minimalist brief, but the owner should confirm it.
10. **Page-modal scrim.** The design guide says prompts open "in the middle when the page has to wait" but defines no scrim. The new screens dim the page area only. This is a designer's choice to confirm.

---

## 7. Chromium feasibility notes per surface

Size: S = small, M = medium, L = large.

| Surface | Approach | Size | Risk |
|---|---|---|---|
| Colours | Override `kColorSys*` and the `kColor*` toolbar, tab, omnibox and bubble IDs in a final color mixer (PLAN §5.2), for both dark and light. Grey palette, no seed colour. | M | L |
| Geist UI font | Bundle Geist (OFL), load it privately at startup, and set the default `FontList` to Geist 13. WebUI pages use woff2. Same plan as PLAN §5.3 with Inter swapped for Geist. | M | M |
| Tab strip shape | 32 px tabs, 12 px radius, no separators, filled current tab. Patch `tab_style_views.cc` and the layout constants. | M | M |
| Address row 44, bar 36, round | `toolbar_view.cc` and `location_bar_view.cc` layout constants and background radius | S–M | L |
| **Centred omnibox (Safari)** | Unfocused: a custom layout in `LocationBarView`. Hide the path through `LocationBarModel` "simplified domain" (Chromium's `OmniboxView` already has `kOmniboxUIExperimentHideSteadyStateUrlPathQueryAndRef`-style elision [U]). Centre the elided text with the horizontal alignment of `OmniboxViewViews` and keep equal side insets. On focus, switch to left alignment and the full URL with select-all (native). Animate with `gfx::SlideAnimation`. Reload moves into the location bar as a trailing `PageActionIconView`-like button. | L | M |
| Lock or tune icon | `LocationIconView`, vector icon swap | S | L |
| Omnibox popup | Restyle `omnibox_result_view.cc` and the popup background, radius 18. No WebUI popup needed. | M | L |
| Context menus | Native `views::MenuItemView`. Radius and padding through `MenuConfig`; no separators (`ui::SPACING_SEPARATOR` or an empty gap item). Remove Google items. | M | M |
| Prompt cards and bubbles | `BubbleDialogDelegateView` sets the corner radius (18), button styles and margins through `ChromeLayoutProvider`. Main button styling through `ui::ButtonStyle::kProminent` colours (ink and base). | M | M |
| Permission prompts | Restyle `permission_prompt_bubble_base_view.cc`, with equal buttons. Anchor to the location icon, which is centred in the new bar: anchor rect = icon bounds. | S–M | L |
| Page info | Restyle `page_info_bubble_view.cc`. Permissions use segmented controls (custom view). | M | M |
| JS dialogs and HTTP auth | Tab-modal `JavaScriptTabModalDialogViewViews` and `LoginView`. Scrim via the web-contents-modal dialog host overlay [U]. | M | M |
| Download bubble | Native `download/bubble/`: restyle rows and the progress ring. A 2 px line under the icon replaces the ring. | M | L |
| Password, card and address save bubbles | Native `passwords/`, `autofill/` bubbles; restyle | M | L |
| Autofill dropdown | `autofill_popup_view_native_views.cc`; restyle | M | M |
| Zoom bubble | `zoom_bubble_view.cc`; restyle and use three equal buttons | S | L |
| Find bar | `find_bar_view.cc`: round 44 px, top right | S | L |
| Error pages | `components/neterror/resources/` HTML and CSS; reuse the Orbverse WebUI CSS tokens. SSL and Safe Browsing interstitials live in `components/security_interstitials/core/browser/resources/`. | M | L |
| Sad tab and out of memory | `sad_tab_view.cc` (Views): restyle labels and button | S | L |
| Sleeping tabs | Memory saver discards natively. Draw discarded tabs at 50 % opacity in `tab.cc` and add the hover-card line in `tab_hover_card_bubble_view.cc`. | S | L |
| Swipe arrow | `overscroll_navigation_overlay` / `content/browser/renderer_host/overscroll_controller` affordance: restyle (PLAN §7.1) | S–M | M |
| Hover card | Native; restyle the radius and the thumbnail corners | S | L |
| Restore and update messages | Restore pages is native (`session_crashed_bubble_view.cc`); restyle. Update is a new opt-in check (PLAN §8, M5) that uses the same bubble shape, anchored to the app menu button. | S / M | L |
| Default browser prompt | Native infobar → convert to the bubble style or keep the infobar restyled | S–M | M |
| Workspaces | New `WorkspaceService` (PLAN §6.5), an app-menu submenu (`app_menu_model.cc`), and an `orbverse://workspaces` WebUI page | L | M |
| Profiles | Native profile system with the sign-in UI removed. Restyle the profile picker WebUI (`chrome/browser/resources/signin/profile_picker/`) and the profile menu bubble. Hide everything about accounts. | M | M |
| AI Mode | Add a prepopulated engine entry and a suggestion row (`AutocompleteMatch` from a small provider) when enabled | M | M |
| AI panel | Side panel entry hosting a `views::WebView` (PLAN §7.2), off by default | M | M |
| Light theme | The same mixer with light values | S | L |
| 1366 × 768 | No special layout. Tabs shrink by the existing rule. | — | — |

---

## 8. Rebuilding the design

```bash
cd design/source
npm install          # lucide-static, htmlparser2, react@18, react-dom@18, @fontsource/geist, @fontsource/geist-mono, @fontsource/newsreader
node standalone.mjs node_modules ../Orbverse.html   # one offline HTML file; fonts are embedded as base64 woff2
node shoot.mjs       # renders every screen in boards-new.mjs to ../pictures-new/*.png (Playwright, 1200×760, scale 1)
node addressbar.mjs  # renders ../pictures-new/AddressBar.png from those pictures
```

`node shoot.mjs AddrCentred Zoom` renders only the named screens. The original pictures in `design/pictures/` were made by the designer's own renderer, so small text spacing can differ from the Playwright pictures. `design-files/` (the Claude Design canvas artboards) was not copied or regenerated.

## 9. Built-in ad blocker screens (added 2026-12-27)

Engineering plan: `docs/ADBLOCK-PLAN.md`. Eleven screens in `design/pictures-new/`, 1200 × 760 unless noted, drawn with the same template, kit and sample sites:

| File | What it shows |
|---|---|
| `AdblockBar` | Centred bar with the shield and blocked count (14 px `shield` + count in Geist 12, `dim`), right of the domain, before reload. The left spacer grows so the domain stays centred. |
| `AdblockPanel` | Shield panel, site on: site switch, three counts (ads, trackers, cookie notices), Standard \| Aggressive per site, Block scripts, Blocked so far, Something not working?, settings. Anchored under the bar's right end; the shield shows its pressed fill (`sel`). |
| `AdblockPanelOff` | Panel with the site turned off; the bar shows `shield-off` and no count. |
| `AdblockSnapshot` | "Blocked so far" sub-view (our equivalent of a privacy snapshot): totals on this device, this week, most blocked hosts, this page, Reset counts. |
| `AdblockFix` | "Something not working?" sub-view: Standard here, let scripts run, turn off, update lists. |
| `AdblockPanelLight` | The panel in light mode. |
| `AdblockPrivate` | Panel in a private window: blocking on, "Counts from private windows aren’t kept." |
| `AdblockOtherBlocker` | Panel with the one-time note when another blocker extension is on. |
| `AdblockPrivacy` | Settings, Privacy (light) with the new "Ad blocker" row. |
| `AdblockSettings` | Settings, Privacy, Ad blocker (1200 × 1400): switch, mode, blocked-so-far line, lists with status, update, allowed sites, your rules, add a list. |
| `AdblockRules` | Your rules: one rule per row in Geist Mono, add, import, export. |

No new-tab counter: the new tab page is empty by design, so a widget would not fit.

Motion (D5): shield fades in 150 ms on the first block; count cross-fades 120 ms; on/off cross-fades shield ↔ shield-off 160 ms; panel sub-views glide horizontally 180 ms ease-out; none under reduced motion.

Source changes: `src/extra.js` (settings pages, the shield in the centred bar, card additions: back arrow, title switch, a row of large counts, a sub line), `src/main.html` (the shield slot and those card blocks), seven icon names appended to `ICONS` in `src/app.js` and `NAMES` in `build.mjs` (`shield-off`, `shield-check`, `arrow-left`, `cookie`, `eye-off`, `list-filter`, `wrench`), and the boards in `boards-new.mjs`. Other screens re-render pixel-identical. Note: `node standalone.mjs` imports `build.mjs`, which rewrites `design-files/`; those files were restored with `git checkout` and are not part of this change.

## 10. Design update 2026-12-28

The owner sent an updated design package. What changed in the repository:

- `design/DESIGN-GUIDE.md` is replaced by the new guide (it supersedes the first one; the first is in git history). `design/pictures/` gains the new screens (113 in all): the new tab page (`NewTab*`, `ShortcutAdd`, `ShortcutMenu`), `PrivateNewTab`, `Logo`, `SettingsNewTab` and the `Results*` set; 11 existing pictures were redrawn. `design/All screens.html` is the designer's index.
- `design/logo/` holds the owner's official logo files byte for byte: wordmark (dark and light, SVG and transparent PNG), icon SVG, PNG sizes 16 to 512 and `orbverse.ico`. Ring `#0E7AFF` (only in the logo), dot `#858585`, letters `#D4D4D4` on dark and `#1E1E1E` on light.
- `design/source/` takes the new readable source (new `newtab.js`, `searchbar.html`, `results.js`, `ai.js`, the backgrounds `dusk.svg`, `frost.svg`, `pines.svg`, `src/logo/` and others). The repository's own additions were merged in, not lost: `src/extra.js` still loads after `more.js` (now after `ai.js`) in both `build.mjs` and `standalone.mjs`; `boards-new.mjs` is still pushed onto the boards; the extra icon names stay appended to `ICONS` (`src/app.js`) and `NAMES` (`build.mjs`); the address-bar block in `src/main.html` keeps the repository's version (centred bar with the slide and the ad-blocker shield, driven by `extra.js`), and the gesture and card blocks sit next to the new Customise panel, shortcut dialog and toast. `extra.js` no longer adds its own "Address bar" row, because the new `kit.js` has one. `design/Orbverse.html` was regenerated (`node standalone.mjs node_modules ../Orbverse.html`) and every screen loads without script errors. `design-files/` is the designer's copy from the package. `design/pictures-new/` is unchanged.

Owner decisions that override the new guide:

| Topic | Guide says | Decided |
|---|---|---|
| Default search engine | Not decided; DuckDuckGo placeholder | Google. A search opens Google's own results page. |
| Orbverse's own results page (`Results*`) | Designed in full | Deferred to a future "Orbverse Search" (v2). Not implemented in v1. |
| Accounts | None | Skipped for v1. |
| Address bar | Centred or full, not decided | Centred (Safari style) with the lock icon. |
| Translate | Menu, More | Not in the menu. |
| Exit | Not drawn | In the menu. |

The new tab search box still says "Search Orbverse" and names no engine, but it searches with the default engine (Google). Implementation notes are in `docs/M1-IMPLEMENTATION.md`, "Round 4 (WebUI)".

## 11. Prototype update 2026-12-28 (matches v1 code)

`design/Orbverse.html` now shows Orbverse 1 as the code builds it (docs/M1-IMPLEMENTATION.md rounds 1–4, "Default browser", "Link preview"; docs/NTP-PROMPT-BOX.md; docs/SEARCH.md; the status sections of ADBLOCK-PLAN, SECURITY-SPEED-PLAN, SPEED-PLAN, WORKSPACES-PROFILES-PLAN and WIDEVINE). The v1 behaviour lives in one new file, `design/source/src/v1.js`, loaded after `extra.js` (both `build.mjs` and `standalone.mjs`), plus small template edits. New pictures are `design/pictures-new/V1_*.png`; `design/All screens.html` has a new first section "Orbverse 1, as built in code" linking them.

What changed:

- **New tab page.** The "Search Orbverse" field is replaced by the approved prompt box (`src/searchbar.html`, mock-ups `NtpPrompt_*.png`): "Ask anything", AI Mode | Search chips (AI Mode first), round send button (dim when empty, `ink` with text). Typing opens the list inside the box: "Ask AI Mode: …" (or "Search Google: …") with the Enter hint, Google-style suggestions (stand-ins), one history row; shortcuts and lists move down and fade to 35 % while the logo stays put. Arrows, Enter, Esc, chip switching and the send button work. A search opens Google (`g:` pages, see below). Private window: same box without the list, the honest text, and "Block cookies from other sites" shown on and disabled ("Always on in private windows. If a site doesn’t work, allow it from the address bar."). Screens `V1_NewTab`, `V1_NewTabTyping`, `V1_NewTabSearch`, `V1_NewTabLight`, `V1_NewTabPicture`, `V1_PrivateNewTab`.
- **Address bar.** Centred everywhere: the bar also stays centred (with the search icon and hint, and the private mark) while the cursor is in the new tab page's box. Internal pages show `orbverse://…` (display alias, webui/0016: the address bar text only; the pages, history and bookmarks keep `chrome://`, and typing `orbverse://settings` opens chrome://settings); the future results page keeps `orbverse://search`. Settings › Appearance › Address bar still switches Centred | Full address.
- **Search.** Google is the default everywhere (engine pickers list Google, Bing, DuckDuckGo, Brave, Ecosia, Perplexity; the DuckDuckGo/Kagi placeholders are gone from `kit.js`). Settings › Search: "Show search suggestions" (on) and "Clean results (Web view)" (off, shown only with Google). Address-bar typing shows "… Google Search" and Google suggestions. A search opens a clearly labelled stand-in for Google's page at `www.google.com/search?q=…` (`&udm=50` for AI Mode, `&udm=14` with Clean results); the prototype does not draw Google's pages. `V1_AddrTyping`, `V1_Google`, `V1_GoogleAI`, `V1_SettingsSearch`.
- **Orbverse results page (`Results*`).** Kept, marked "Future — Orbverse Search v2 (not in v1)": a marker on the page in the prototype, the same marker stamped on `design/pictures/Results*.png`, screen titles prefixed in `standalone.mjs`, and the section renamed in `All screens.html`.
- **Menu.** Exit (Lucide `log-out`) after Settings; "Translate to English" removed from the page menu and "Translate pages" from Settings › Languages; "Private" wording as before. `V1_Menu`.
- **Link preview.** Alt+click on a link (the article now has "Read next" links; the Google stand-in's links too) or "Preview link" in the link menu (under "Open in split view", only while the setting is on) opens the card: 18 px corners, header with site, title, "Open in tab" pill (Lucide `external-link`) and close; Esc, the close button or a click outside closes it; "Open in tab" moves the page into a tab after this one. Settings › Appearance › "Preview links with Alt+click". `V1_LinkPreview`, `V1_LinkPreviewLight`, `V1_LinkMenu`.
- **Default browser.** `chrome://welcome` as built: "Make it yours" › "Default browser" (Make default → "Windows Settings is open. Choose Orbverse there." → "Orbverse is default"), then Start browsing. The one-time "Open links in Orbverse?" bubble; Settings › On startup › Default browser "Links in other apps open in Orbverse". `V1_Welcome`, `V1_DefaultBubble`, `V1_SettingsStartup`.
- **Settings.** Segmented picks as before (Mode, Tabs, Address bar, Font size, Page zoom); Colour page names Grey and the eight hues. Privacy (security phase 2): Ad blocker, Protections (Fingerprinting Off/Standard/Strict, Remove tracking from links, campaign tags, sites with protections off), Security (dangerous-site warnings, Enhanced security + Strict, Secure DNS On/Strict/Off, provider Quad9/Cloudflare/Mullvad/NextDNS with Quad9 default, breach check), Delete when Orbverse closes. The code uses drop-downs for the fingerprinting, DNS and provider rows; the prototype draws them as segmented picks. Performance (speed round 2): Memory saver + How soon Later/Balanced/Sooner with the time under the label, Keep these sites awake, Energy saver, Preload pages, Speed report. Site settings › Protected content › "Play protected video (Netflix, Prime Video…)" on. `V1_SettingsAppearance`, `V1_SettingsColour`, `V1_SettingsPrivacy`, `V1_SettingsPerformance`, `V1_SettingsProtected`.
- **Reachable screens.** The ad blocker is on by default, so the shield and count show on every web page; clicking it opens the panel, whose rows lead to Ad blocker settings and the speed report. New `chrome://speed-report` page (`V1_SpeedReport`, example numbers). Workspaces: the menu's Workspaces panel switches Home / Work / Trip and opens Manage workspaces; profiles as before. The click-through (`Main`) starts with one sleeping tab (50 %); the tab menu has "Keep this site awake" / "Let this site sleep". `V1_Main`, `V1_ShieldPanel`, `V1_TabMenu`, `V1_Workspaces`, `V1_Sleeping`.
- **Accounts.** None in the prototype (nothing to remove; the HTTP-auth "SignIn" prompt is a site's password dialog, not an account).

### Animations

All in `src/style.css` plus a small part of `src/v1.js`; every one is off under `prefers-reduced-motion: reduce` (the state jumps to its end).

| Where | What | Timing | How to see it |
|---|---|---|---|
| Address bar | lock + domain glide left, the rest of the address fades in, then the text is selected; Esc or blur glides back; navigation snaps | 180 ms, cubic-bezier(.4,0,.2,1) | click the bar, then Esc |
| Load line | 2 px line grows in ~200 ms steps while loading, fades out at the end | steps over 0.9 s; fade 220 ms | open a link, shortcut or search |
| Tabs | a new tab grows open, a closed tab narrows shut; hover and active fills fade; sleeping tabs fade to 50 % | width 200 ms (close 180 ms); fills 120 ms; opacity 200 ms | Ctrl+T, close a tab, tab menu › Let this site sleep |
| Hover card | fade + 4 px slide | 150 ms | point at a tab |
| Menus, context menus, prompts, shield panel, download/zoom/permission/default-browser cards, side panels | fade + 6 px slide in; fade out before closing; "More" only fades | 150 ms in, 120 ms out, ease-out | open and close the menu, the shield, a right-click menu |
| New tab prompt box | suggestion list opens and closes (height + fade); the page below glides down and fades to 35 %; send button colour | 150 ms | type in the box, Esc |
| Link preview | fade + scale from 96 %; closing is instant (as in the code) | 150 ms | Alt+click a link |
| Workspace switch | tab strip fades out and back with an 8 px glide; page dips to 85 % | 100 ms + 180 ms; dip 140 ms | menu › Workspaces › Work |
| Switches, segmented picks, rows | knob glides; the picked fill slides to the new choice; row and button hovers fade | 150 ms; 150 ms; 120 ms | any Settings page |

Not animated: dragging tabs to reorder (the prototype has no tab drag).

Rebuild as in section 8. Note that `standalone.mjs` imports `build.mjs`, which rewrites `design/source/design-files/`; those were restored to the designer's copy (`git checkout design/source/design-files`) and are not regenerated. Every one of the 211 screens loads without script errors (Playwright), and the interactions above were driven with Playwright, including with reduced motion.

### Prototype update 2026-12-29 (features merged after the 2026-12-28 update)

The prototype now also shows what was merged after the update above: the "+" menu (docs/NTP-PROMPT-BOX.md), security phase 3 (`security/0021`–`0026`), speed round 3 (`speed/0012`, `0013`), adblock round 3 and WebUI round 5 (`webui/0016`–`0019`, docs/M1-IMPLEMENTATION.md "Round 5 (WebUI)"). The code is a new block at the end of `design/source/src/v1.js`, plus template edits in `src/searchbar.html` (the "+" button and menu) and `src/main.html` (lock-icon bubble rows, shield classes), four Lucide names in `build.mjs` (`image-plus`, `paperclip`, `palette`, `file-pen-line`) and the shield motion in `src/style.css`. Fifteen new screens in `boards-new.mjs`, pictures `design/pictures-new/V1_*.png`, listed at the end of the first section of `design/All screens.html`.

- **"+" menu in the new tab prompt box.** A 34 px round "+" (`sel`, `dim` Lucide `plus`, `aria-label` "Add", `aria-haspopup="menu"`, `aria-expanded`) left of the AI Mode | Search chips. It opens a 240 px `pop` card 8 px under the box (18 px corners, 8 px padding, two groups 8 px apart, 32 px rows with 12 px highlights): Add images (`image-plus`), Add files (`paperclip`), Create images (`palette`), Canvas (`file-pen-line`). Esc, a click outside, a second click on "+" or Tab away close it; Up/Down wrap, Home/End jump, Enter picks; Up/Down on "+" open it at the last/first item; Esc and picking return focus to "+" (when focus was on "+" or in the menu; with the cursor in the box it stays there). Opening it closes the suggestion list, typing closes the menu. Items open labelled stand-ins in the same tab: Add images `lens.google.com/`, Add files `www.google.com/search?udm=50` plus `&q=<typed text>`, Create images and Canvas `gemini.google.com/app` (typed text not passed). Same button and menu on the private window's page and on a background picture. Screens `V1_NewTabPlus`, `V1_NewTabPlusLight`, `V1_NewTabPlusPicture`, `V1_PrivateNewTabPlus`, `V1_PlusLens`, `V1_PlusFiles`, `V1_PlusGemini`.
- **Lock-icon bubble (page info).** Under the site name, on http(s) pages: "Protections for this site" (Lucide `shield`, `shield-off` when off; "Blocks trackers, fingerprinting and tracking in links" / "Off for this site, including dangerous-site warnings"), "Forget this site when I close it" (`cookie`; "Cookies and site data are deleted when its last tab closes" / "Keeps you signed in and remembers settings"), "Keep this site awake" (`moon`; "Its tabs never sleep" / "Its tabs can sleep when you don’t use them", the same list as the tab menu's Keep this site awake), a 1 px line, then the permissions and All site settings as before. Forget and Keep awake are not shown in private windows (regular profiles only in the code). Turning Protections off reloads the page (load line) and the shield shows `shield-off` without a count; Alt+Shift+S does the same for the shown site with no other confirmation. Settings › Privacy › "Sites with protections turned off" counts them. The centred bar's lock is not a separate button in the prototype, so the bubble opens from the boards (`panel: 'site'`) or in Full address mode. Screens `V1_SiteInfo`, `V1_SiteInfoOff`, `V1_SiteInfoLight`, `V1_PrivateSiteInfo`.
- **Settings › Privacy.** "Ask sites not to sell or share my data" (on) after "Also remove campaign tags", with "Sends the Global Privacy Control signal with every visit. In some places, sites are required by law to honour it." (0021). "Check passwords for breaches" now reads "Once a week, and when you run Password Checkup, …" (0022). The Ad blocker row shows Off when the ad blocker is off. `V1_SettingsPrivacy`.
- **Save password?** "This password is easy to guess. Change it on this site to a stronger one." in `dim` under the fields while the password is weak (0023); saving is unchanged. `V1_SavePasswordWeak`.
- **orbverse://.** The address bar now really shows `orbverse://…` for internal pages, at rest and while editing (the earlier text above described it before the prototype did); tab hover cards and page info keep chrome://, as in the code. orbverse://pages lists the code's everyday pages in its order with real addresses (`orbverse://password-manager`, `orbverse://settings/clearBrowserData`, `orbverse://certificate-manager`; Workspaces, Profiles, Ad blocker added; no Task manager row) and "For fixing and testing" gains Speed report and Ad blocker details. `V1_InternalPages`, `V1_SettingsAddress`.
- **Settings round 5.** The "Search settings" field under each section title and subpage title was already drawn. Appearance's Text set is now Font size, Fonts, Page zoom (Round 5 order); Appearance › New tab page hides "Shortcuts show" while Shortcuts is off. `V1_SettingsAppearance`, `V1_SettingsNewTab`.
- **Welcome.** "Block ads and trackers" (on, "Pages load faster. Change it any time in Settings, Privacy.") under Default browser in "Make it yours"; it is the same switch as Settings › Privacy › Ad blocker, so turning it off removes the shield from the address bar. `V1_Welcome`.
- **Speed report.** "Browser processes" (Browser, Graphics, Network, audio and other helpers; example numbers) after Tab memory, and "Settings that affect speed" (Memory saver "Balanced, after 1 hour", Energy saver, Preload pages, Sites kept awake), read from the Performance settings, before the Performance settings link. `V1_SpeedReport`.

Added to the animation table:

| Where | What | Timing | How to see it |
|---|---|---|---|
| "+" menu | fade + 6 px slide in; fade out before closing; highlight fades | 150 ms in, 120 ms out, ease-out; 120 ms | click "+" in the new tab box, Esc |
| Ad blocker shield | on a page load the shield fades in at the first block, then each new count fades up from 35 % (at most 4 a second); tab switches and the first paint don't animate | 150 ms ease-out; 120 ms ease-out | open a link or reload a page |
| Lock-bubble switches | knob glides, track fades (as the Settings switches) | 150 ms | lock bubble screens |

All of these are off under `prefers-reduced-motion: reduce` (the shield then shows the final count at once). Rebuilt as in section 8 (`design-files/` restored afterwards). All 226 screens load without script errors (Playwright), and the "+" menu (mouse, arrows, Home/End, Esc, click outside, Tab, focus return, typed text, private window), the bubble switches, Alt+Shift+S, the Welcome switch, the shield motion, the New tab page settings and orbverse:// editing were driven with Playwright, with and without reduced motion.

### Prototype update 2026-12-29, extras (features merged later the same day)

The prototype now also shows the extras block and the built welcome flow: the command bar (`extras/0001`, FEATURES-EXTRAS-PLAN §1.9), split view (`extras/0020`, `0021`, §2.6), reading mode (`extras/0022`–`0024`, §3.7), the screenshot tool, auto picture-in-picture and the leftovers (`extras/0040`–`0047`, §6f), the overlay scrollbars (§13) and the six-step `chrome://welcome` (ONBOARDING-PLAN, "Build status"). Wording is taken from `orbverse_cmdbar_strings.grdp`, `orbverse_split_reading_strings.grdp`, `orbverse_capture_strings.grdp` and `orbverse_default_browser_strings.grdp`. Code: one new file, `design/source/src/xtras.js` (loads after `onboard.js` in `build.mjs` and `standalone.mjs`), two new templates, `src/xtras.html` (overlays in the page area, `@@xtras@@`) and `src/reader.html` (the reading view inside a pane, `@@reader@@`), edits in `src/onboard.js` / `src/onboard.html` (built welcome behaviour), `src/main.html` (pane container, split pill in the tab strip, two More rows, the chart row), `src/newtab.js` (tile hue), `src/style.css` (motion and scrollbars), Lucide names in `build.mjs`, and `shoot.mjs` (optional `mouse` per board; headless Chromium no longer hides scrollbars). 32 new boards at the end of the v1 part of `boards-new.mjs`, pictures `design/pictures-new/V1_*.png`, a new section in `design/All screens.html`.

- **Welcome flow (built).** `chrome://welcome` now always shows the six steps (`V1_Welcome` is step 1; the old one-page Welcome is gone). Step 2 lists one row per detected profile (Chrome "Person 1" and "Work", Edge, Firefox; the radio group moves with the arrow keys). Import shows per-item rows with counts ("412 bookmarks", "38 passwords", "2,104 pages", "156 entries"). Chrome's passwords are App-Bound: the row reads "Locked to Chrome" with an **Import file** pill (opens `orbverse://passwords/settings`, standing in for `chrome://password-manager/settings?import=true`) and the help line under the rows. Firefox while it is open: every row reads "Close Firefox to import" with **Retry** (the heading already says "Imported from Firefox", as the code does when the importer ends at once); Retry imports. Continue works while importing; when the import finishes on a later step, a 4 s notice "Imported from Chrome" shows at the bottom (96 px up). Once done there is no Skip. The Pin row is hidden (no Windows token yet), so step 5 shows Default browser only and the one-line note "Windows asks you to confirm. Orbverse can’t change it on its own." Step 5 is skipped (forward and back) when Orbverse already is the default, unless it was already shown. Skip setup on Hello goes to You’re set (the shortcuts), not straight to the new tab page. Esc: Get started on Hello, Start browsing on You’re set, otherwise skips the step; nothing while Windows is asked. You’re set lists all four shortcuts. `V1_Welcome`, `V1_Welcome_Import`, `V1_Welcome_Importing`, `V1_Welcome_ImportChrome`, `V1_Welcome_ImportFirefox`, `V1_Welcome_Toast`, `V1_Welcome_Default`, `V1_Welcome_Done`. The `Onboard_*` boards stay as the design reference (with the Pin row); their pictures were not redrawn.
- **Command bar.** Ctrl+K anywhere (also with nothing focused), or menu › More › "Command bar  Ctrl K" (after Search tabs). Centred 8 px under the address row, `min(600, window − 32)` wide, up to `min(560, height − 140)` high, the list scrolls (Views overlay scrollbar). Field, section labels, 36 px rows, matched characters in 600, the selected row's verb (Switch, Run, Open) with `corner-down-left`, shortcuts in Geist Mono, the footer hints. Sections in the code's order Open tabs, Actions, Settings, History, Bookmarks (caps 5/4/3/4/3), Actions first when the best match is an action, "Search Google for “…”" last; "No matches" then the search row; a leading `>` limits to actions. Matching as `command_bar_matcher.cc`: text prefix, word prefix, substring, then a subsequence of at least 3 characters within 3× the query length. Empty state: Recent (up to 3 actions, not in private windows), 5 other open tabs, then Take a screenshot, Open split view, Reading mode. Unavailable actions are hidden (split rows only while split, the mode in use, Protections not in private windows). Up/Down wrap, PgUp/PgDn jump a section, Enter runs, Shift+Enter opens a tab/history/bookmark result in a new tab, Alt+Enter opens it in split view, Esc clears then closes, Tab stays in the field, a click outside closes; focus goes back. The count is announced in a polite live region. `V1_CommandBar`, `V1_CommandBarEmpty`, `V1_CommandBarEmptyLight`, `V1_CommandBarActions`, `V1_CommandBarNone`, `V1_MoreMenu`.
- **Split view.** Alt+Shift+N, the command bar or the menu. Two panes 8 px apart, 12 px inner corners, no outlines. The divider handle (4 × 32, radius 2) is hidden at rest, `off` on hover, `dim` while dragged or focused; drag to resize (20–80 %), arrow keys when focused, **double-click = equal sizes**. The mini toolbar pill (32 high, favicon 14, host, 24 px `sel` menu button with `ellipsis`) sits 12 px from the inactive pane's bottom corner; its host goes to that side. Its menu: Swap sides, Stack top and bottom / Side by side, Equal sizes ("Double-click"), gap, Separate views, Close this side. In the tab strip the split is **one pill**: the two tabs sit next to each other, 2 px apart on `fill`, the active half `sel` mixed 50 % into `fill`. The prototype also draws the `columns-2` 14 icon on the active half, which the code does not draw yet (§2.6, "Not done"). Clicking the other half makes it active and keeps the panes where they are. `V1_Split`, `V1_SplitMenu`, `V1_SplitStacked`, `V1_SplitLight`.
- **Reading mode.** F9 (also Alt+Shift+R), the command bar or More › Reading mode: the tab's page becomes the restyled reading view. Toolbar row 48 px: `book-open` "Reading mode"; font menu "Geist ⌄" (Geist, Serif, Sans, Mono; Geist default), smaller and larger text, Colours (Default, Light, Dark; Default follows the window), Line spacing (Standard, Loose, Very loose), images, Read aloud, side panel, close. Chromium's toolbar and menus are kept and only restyled (the plan's single "Text and colours" card is not built), and there is no "site · N min read" byline. Column 648, 44 px top, title 2.12 em / 1.22 weight 500, images radius 12. Esc closes a menu, then the view. `V1_Reading`, `V1_ReadingFont`, `V1_ReadingColours`, `V1_ReadingSerifDark`.
- **Screenshot.** Ctrl+Shift+S, More › Screenshot (after Save page as) or the command bar (Take a screenshot, visible area, full page, selection). The capture bar (16 px under the address row): Selection | Visible area | Full page and Cancel (Esc); Left/Right move, Enter picks, in Selection Enter takes the visible area. Selection: scrim .45 over the page, drag a box (1.5 px `#F2F2F2` edge, corner dots, the size pill in Geist Mono). Visible and Full page capture at once; the bar hides before the capture. Result card under the menu button (340 wide): "Screenshot", close, the 180 px thumbnail, the caption "Full page · tidelines.example · 1,200 × 4,180", **Save** (`sel`) and **Copy** (main, focused first). Copy and Save close the card and show the toast "Copied" or "Saved to Downloads". `V1_ScreenshotBar`, `V1_ScreenshotSelect`, `V1_ScreenshotCard`, `V1_ScreenshotCardLight`, `V1_ScreenshotSaved`.
- **Toasts.** Browser toasts sit at the **top centre of the page** (Chromium's place, owner decision Q7): 40 high pill, icon, text. Alt+Shift+S (and the command bar row) shows "Protections off for tidelines.example" / "Protections on for …" with **Undo** and a close button; Undo flips back and reloads. The lock-bubble switch shows no toast (as in the code). The code has not restyled Chromium's toast view yet (§6f); the prototype draws the design's toast. `V1_ProtectionsToast`.
- **Settings and pages.** Appearance: "Pop out playing videos when you switch tabs" (off; "A video with sound keeps playing in a small window. Video calls ask first.") after "Preview links with Alt+click"; with it on, a playing video moves to the small video window when you switch tabs and back when you return. Privacy › Delete when Orbverse closes: "Sites forgotten when closed" with a count opens the list inline, one row per site with a **Remove** pill (`aria-label` "Remove tidelines.example"), or the empty line "None. Turn on “Forget this site when I close it” in a site’s lock-icon menu." The private window's new tab page shows the list with search suggestions only (first row "Ask AI Mode: …" or "Search Google: …", then Google's suggestions, never history), and none while suggestions are off. New tab shortcut tiles take their hue from the site (FNV-1a of the domain, mod 8, plus 1, in the order blue, orange, cyan, pink, green, purple, yellow, red; grey without a domain), so a tile keeps its colour when tiles move; the sample hosts stand in for registrable domains. Speed report › Startup: "Last 10 starts" with ten 4 px bars (`dim`, the latest `ink`), "Median 635 ms · fastest 410 ms" and **Clear** ("No starts measured yet" after). `V1_SettingsAppearance`, `V1_SettingsForgotten`, `V1_PrivateNewTabSuggest`, `V1_NewTab`, `V1_SpeedReport`.
- **Scrollbars.** Thin overlay scrollbars everywhere in the prototype (§13, `Scrollbar.png`): no track or arrows; a 3 px `off` pill that shows while you scroll (gone 0.9 s after) or move the pointer over the area, 9 px `dim` when you point at it, 40 % `ink` over `dim` while dragging. Browser UI lists (command bar, side panel) use the Views style: 4 px, 2 px from the edge, 8 px on hover. Under forced colours the CSS hands back to the native scrollbar (not checked on a high-contrast theme). The prototype cannot animate the width change (CSS scrollbars don't transition) and does not draw the hover track with arrows. `V1_Scrollbar`, `V1_ScrollbarHover`, `V1_ScrollbarLight`.

Added to the animation table:

| Where | What | Timing | How to see it |
|---|---|---|---|
| Command bar | fade + 6 px slide in; fades out before closing; list height not animated | 150 ms in, 120 ms out, ease-out | Ctrl+K, Esc |
| Split divider handle | fades in on hover, darker while dragged | 120 ms | point at the gap between panes |
| Split menu, reading-mode menus, capture bar, result card | `popin` (fade + 6 px slide) | 150 ms ease-out | open them |
| Selection scrim | fades in | 120 ms | Ctrl+Shift+S |
| Reading view | fades in | 150 ms ease-out | F9 |
| Toasts | `popin` | 150 ms | Alt+Shift+S, Copy |
| Welcome import notice | scales from 85 % and fades | 150 ms | Continue during an import |

All of these are off under `prefers-reduced-motion: reduce`. Rebuilt as in section 8 (`design-files/` restored afterwards). All 268 screens load without script errors (Playwright), and the command bar (Ctrl+K from the page body, typing, arrows and wrap, Tab, `>`, no matches, Enter, Alt+Enter, Esc twice, click outside, Recent, the More row), split view (drag, double-click, menu items, Alt+Shift+N, one pill, Close this side), reading mode (F9, fonts, colours, text size, Esc, from the command bar), the screenshot tool (drag a selection, focus on Copy, toasts, arrows + Enter, Full page, Esc), Alt+Shift+S with Undo, the new settings rows, the private suggestions, stable tile hues, the speed report's Clear, auto picture-in-picture and the welcome flow (profiles, Chrome locked passwords, Firefox Retry, the later notice, step 5 skipped and hidden Pin, Skip setup, Esc rules) were driven with Playwright, with and without reduced motion.

## 12. First-run onboarding design (added 2026-12-29; built since, see §11 "extras")

Six steps that replace the one-page Welcome: Hello, Bring your stuff, Make it yours, Private by default, Open links in Orbverse (default browser + pin), You’re set. Spec, Chromium 159 mapping and open questions: `docs/ONBOARDING-PLAN.md`. Prototype: `design/Orbverse.html#Onboard_1_Hello` (source `design/source/src/onboard.js`, `src/onboard.html`, the onboarding block in `src/style.css`, boards at the end of `boards-new.mjs`); pictures `design/pictures-new/Onboard_*.png` at 2×; listed in `design/All screens.html`. The flow shows only on boards with `ob` in their start state, so `V1_Welcome` and every other screen are unchanged. All 236 screens load without script errors (Playwright).

## 13. Scrollbars (added 2026-12-29)

Picture: `design/pictures-new/Scrollbar.png` (before and after, dark and light, idle, hover and dragging). Patches `ui/0025`–`0027`; how it works in docs/M1-IMPLEMENTATION.md "Scrollbars".

The owner did not like Chromium's default Windows scrollbar (classic Fluent: a 15 px track that is always visible, with arrow buttons). Orbverse uses overlay scrollbars instead, in web pages, Orbverse pages and browser UI:

| Where | At rest | Hover | Dragging |
|---|---|---|---|
| Web pages and Orbverse pages (Blink Fluent overlay) | 3 px pill in `off`, no track; fades out shortly after scrolling stops | 9 px pill in `dim`; 15 px track on `base` with small arrows (Windows 11 style) | 9 px pill, 40 % `ink` over `dim` |
| Browser UI: bubbles, dialogs, side panel, lists in prompts (Views overlay) | 4 px pill in `off`, 2 px from the edge, no outline | 8 px pill in `dim` | 8 px pill in `dim` |
| WebUI pages that draw their own thin scrollbar (side panel, tab search) | their own shape, thumb in `off` | unchanged | unchanged |

Rules:

- Accessibility wins. With Windows Settings › Accessibility › Visual effects › "Always show scrollbars" on, every surface keeps the classic scrollbar (track and arrows), in the Orbverse colours (track and corner `base`, thumb and arrows `off`, hover `dim`). The setting applies at once to web pages; browser UI picks it up for newly opened views.
- High contrast, forced colours and installed themes keep the native scrollbar colours.
- Sites keep their own scrollbars. Pages that use `scrollbar-color`, `scrollbar-width` or `::-webkit-scrollbar` are drawn as the site asks; Orbverse only changes the defaults.
- Orbverse pages have no custom scrollbar CSS: they use the native overlay scrollbar.
- Menus have no scrollbar (long menus scroll with the arrow rows at the top and bottom, unchanged), and the address-bar suggestion list does not scroll.

## 14. Global style layer (added 2026-12-30)

The first real build showed Chromium surfaces nobody had restyled (owner reports: Tab search, thick white focus rings on drop-downs, fields and the picked Settings section, the media controls panel). `patches/orbverse/style/` is a base layer under every surface, so Chromium pages and bubbles that have no design of their own still follow the tokens and shapes above. It sits at the end of `patches/series` ("# orbverse/style global").

| Patch | What it covers |
|---|---|
| `style/0001` | **Focus and outlines, native and WebUI.** A second colour mixer, `AddOrbverseStyleColorMixer()`, runs right after `AddOrbverseColorMixer()` (themes, high contrast and forced colours skipped). Focus rings are `dim`, not `ink` (`kColorSysStateFocusRing`, `kColorFocusableBorderFocused`; WebUI's `--cr-focus-outline-color` follows). Field, drop-down and button outlines are transparent; drop-downs are filled like fields (`sel`); slider tracks `sel`; Tab search background `pop`. `views::Combobox` and `views::Textfield` draw their focus ring only for keyboard focus (Tab), not on a click. |
| `style/0002` | **Shared WebUI controls** (`ui/webui/resources/cr_elements`, used by every chrome:// page and WebUI bubble). `--orbverse-base/fill/pop/sel/ink/dim/edge` variables over `--color-sys-*`; 32 px `sel` pill buttons (main button `ink`); round `fill` fields with no underline; `pop` dialogs and menus with 18 px corners, the `edge` shadow and 18 / 14 padding; menu rows 32 high with 10 px corners and gaps instead of lines; side lists (`cr-nav-menu-item`) in `dim` with the picked row `ink` on `sel`; `fill` drop-downs; a `pop` toast pill; `pop` tooltips with 10 px corners. Focus rings only on `:focus-visible`. |
| `style/0003` | **Tab search** (Ctrl+Shift+A) as `SearchTabs.png`: `sel` search pill, one-line 34 px rows (16 px icon, title, host in `dim`), labels in `dim`, no tiles, times or lines; internal pages read `orbverse://…`. |
| `style/0004` | **Media controls panel**: 12 px corners, 64 px artwork, 32 px `ink` play button, 16 px icons, 13 px text with a medium title. **Live Caption is off everywhere** (`captions::IsLiveCaptionFeatureSupported()` returns false): it needs Google's speech model (SODA), which this build never downloads. The panel's Live Caption and Caption settings rows and Settings › Accessibility's Live Caption rows go away; Windows caption preferences stay. |
| `style/0005` | **chrome://version** as `Version.png`: Geist Mono labels in `dim`, values in `ink`, 44 px rows, no logo or colons. |
| `polish/0005` | **Colours reach every page.** In 159, Settings, History, Downloads, Bookmarks, Extensions, Password Manager, Management and Certificate manager load `chrome://theme/colors.css` only with the WebUI refresh 2026 feature (off), so the `--color-sys-*` variables this layer reads were missing and Google blue fallbacks showed (screenshot run 53213564177). They now always load it. The upstream fallbacks (`--cr-fallback-color-*`) and the `--google-blue-*` palette in `cr_shared_vars.css` are the tokens in light and dark (primary `ink` on `base`, containers `fill`, outlines `off`, errors `live`), so pages without colors.css (Flags, internal pages, PDF viewer, print preview before load) are monochrome too. chrome://flags, warning and error page links, and the switch follow the tokens; the Downloads empty page has no illustration. |

Already covered elsewhere, so the layer leaves it alone: page layout, Geist and the switch (webui/0001, 0005, extras/0022); History, Downloads, Bookmarks and Extensions pages (webui/0007–0010, 0014, 0015); internal pages through `text_defaults.css` (webui/0011); native colours, menus, prompt cards, permission prompts, the zoom, find, download, hover-card and autofill surfaces (theme/0001, ui/*).

Known gaps (still Chromium):

- **Native font.** Views draws browser UI with the Windows UI font (Segoe UI Variable). Geist is bundled only as a WebUI woff2 (extras/0022); Skia's DirectWrite font manager uses the system font collection, so Views cannot use a private font without a custom font collection. Sizes and weights follow the design (ui/0016 and style/0004 use 13 px body and 13 px medium titles).
- **Internal page favicons** (blue Settings gear, Extensions puzzle piece and so on) are Chromium's PNG resources. They show in tabs, Tab search and History. Replacing them needs new monochrome assets.
- **Tab search width** is set by the native bubble (320 px). The design is 360 px.
- **Pages with their own layout** (Password manager, Print preview, Flags and other internal pages) only get the shared controls from style/0002 and the colours from polish/0005, not a page-specific layout.
- **Error page font.** Net error pages and warnings are not WebUI and cannot load the bundled Geist, so they use the system UI font.

## Rule: no Chromium UI (owner, 2026-12-31)

Every surface a user can see must be Orbverse: name, logo, Lucide icons,
colours, Geist type, spacing, motion. No screen, bubble, menu, dialog or page
may keep Chromium's look or wording. New Chromium surfaces met in testing are
bugs. Exceptions only where Orbverse cannot draw the UI: Windows system dialogs
(file picker, print system dialog, Windows Settings), and developer tools
(DevTools), which keep their own look.
## 15. Icons (added 2026-12-30)

Owner rule: the browser UI uses **only Lucide icons** (lucide-static 1.96.0, ISC; licence in `src-overlay/third_party/orbverse_lucide/LICENSE`, credits entry, NOTICE), drawn at stroke 1.5 on Lucide's 24 px grid with round caps and joins.

How the code gets there:

- `src-overlay/components/vector_icons/orbverse/*.icon` are Lucide icons that Orbverse code uses by name (`vector_icons::kOrbverse<Name>Icon`, listed in `components/vector_icons/BUILD.gn` by ui/0004, extras/0040 and icons/0006).
- `patches/orbverse/icons/0001`–`0004` (generated by `scripts/lucide_icons.py`, do not edit by hand) replace the content of about 400 of Chromium's own `.icon` files with the Lucide drawing, so every caller of e.g. `kSearchIcon`, `kZoomPlusChromeRefreshOldIcon` or `kVolumeUpChromeRefreshOldIcon` draws Lucide with no code change. Both variants of each icon (rounded and `*_old`) are replaced. The 24 px drawing is scaled to the icon's own default canvas so callers that rely on the default size keep their layout; `FLIPS_IN_RTL` is kept. To add an icon: add the upstream path to `MAPPING` and re-run `scripts/lucide_icons.py --lucide <lucide-static>/icons --cache <dir>`.
- icons/0005: zoom bubble minus / plus icon buttons (18 px, 32 px high), toolbar icons 18 px, address bar icons 16 px. icons/0006: page context menus get a Lucide icon column; Cast, Lens and Google image search rows are hidden; "Screenshot" follows Print. icons/0007: bookmark bubble header with the Lucide star, media panel 18 px icons in 32 px buttons. icons/0009 (generated too): the WebUI iconsets `cr:`, `cr20:` (ui/webui/resources/cr_elements/icons.html.ts) and `settings:`, `settings20:` get Lucide `<g>`s (viewBox 0 0 24 24, 1.5 stroke), so the Settings side list, rows and common page buttons draw Lucide. icons/0008: tab group editor bubble with a filled pill name field (dim focus ring), app-menu-style rows with Lucide icons (square-plus, app-window, square-x, ungroup, trash-2) and no "automatically save" footer.

Main mapping (Chromium icon → Lucide): back/forward `arrow-left`/`arrow-right`, reload `rotate-cw`, stop and every close `x`, home `house`, app menu `ellipsis`, extensions `puzzle`, downloads `download`, profile `circle-user-round`, media `music`, tab search `chevron-down`, new tab `plus`, lock `lock`, http info `info`, not secure `triangle-alert`, dangerous `octagon-alert`, page info tune `sliders-horizontal`, bookmark star `star` (filled when saved), zoom `zoom-in`/`zoom-out`, third-party cookies `eye-off`/`eye`, install app `monitor-down`, translate `languages`, share `share-2`, QR code `qr-code`, passwords `key-round`, cards `credit-card`, location `map-pin`, intent picker / open in new `external-link`, find `text-search`, reading mode `book-open`, camera `video`, microphone `mic`, notifications `bell`, sound `volume-2`/`volume-x`, Bluetooth `bluetooth*`, USB `usb`, screen share `app-window`, recording `circle-dot`, picture in picture `picture-in-picture-2`, product icon `circle-dot`, sync `refresh-cw`, settings `settings`, history `history`, incognito `hat-glasses`, pins `pin`/`pin-off`, media transport `play`/`pause`/`skip-back`/`skip-forward`/`rotate-ccw`. The full list is `MAPPING` in `scripts/lucide_icons.py`.

Not Lucide yet: window caption buttons (drawn by Windows-style code, not vector icons), site favicons and Chromium's PNG page favicons (§14), multi-colour Google logos (unused in this build), checkbox/radio glyphs of native controls, rarely seen icons not in `MAPPING` (VR/AR, serial/HID, smart cards, enterprise badges), WebUI icons outside the shared `cr`/`cr20` and Settings `settings`/`settings20` iconsets (other pages keep their own sets), and unmapped ids in those sets (e.g. the Google "G"). The centred lock and in-bar reload are 14 px in omnibox/0001 and omnibox/0003.

## 16. Tab archive (added 2026-12-30)

Owner-approved feature, spec in `docs/TAB-ARCHIVE.md`; pictures `design/pictures-new/TabArchive*.png` (rendered from an HTML mock).

- **Archive button**: first item of the tab strip (left of the first tab) and, with vertical tabs, in the strip header next to the collapse button (under it when collapsed). 32 px, fully round, Lucide `archive` 16 px in `dim` (`ink` on hover), `sel` on hover. Hidden while the archive is empty.
- **Archive dot**: 6 px at the icon's top-right while tabs were archived since the panel was last opened; 150 ms fade, none under reduced motion. It is the one place outside the logo that uses the ring blue `#0E7AFF` (owner spec), an exception to "no accent colour" (§1.1).
- **Teaching card** "Idle tabs are archived" (once per profile): prompt card shape (§2.2), 320 wide, 18 px archive icon, title 500, x, body in `dim`; never takes focus.
- **Panel**: `pop` card, radius 18, padding 8, 360 wide, under the button. Round `sel` search field 34 high; sections Today / Yesterday / Earlier in 12/500 `dim`; rows 36 high, radius 10 (favicon, title `ink`, site `dim`, time `dim`); one highlight (hover or arrows) with an x in place of the time; footer count in `dim`, "Clear archive" (`sel` pill) and "Reopen all" (main pill).
- **Settings > Performance**: "Archive idle tabs" as 28 px pills (12 hours / 1 day / 3 days / 1 week / Never) and the "Include tabs in groups" switch.
