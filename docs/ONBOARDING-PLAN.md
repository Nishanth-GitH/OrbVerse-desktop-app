# First-run onboarding: design and plan

Status: **built** (src-overlay only, no patch; see "Build status" at the end). The six steps replace the one-page
Welcome at `chrome://welcome`. Not yet compiled in CI. The prototype and pictures below stay the visual reference.

The owner approved the flow and the rules: simple, minimal, monochrome plus the logo accent `#0E7AFF`, Geist, Lucide, smooth
100–220 ms animations, reduced motion respected, every step skippable, Back, Skip, Esc and progress dots.

## Where to see it

| What | Where |
|---|---|
| Clickable prototype | `design/Orbverse.html#Onboard_1_Hello`. Click through every step. The other `Onboard_*` screens open a given state. They are also listed in `design/All screens.html`, in the section "First-run onboarding (design, not built yet)". |
| Pictures (1200 × 760 at 2×, so 2400 × 1520) | `design/pictures-new/Onboard_1_Hello.png`, `Onboard_2_Import.png`, `Onboard_2_Importing.png`, `Onboard_2_Imported.png`, `Onboard_3_Look.png`, `Onboard_3_Look_Light.png`, `Onboard_4_Private.png`, `Onboard_5_Default.png`, `Onboard_5_Default_Done.png`, `Onboard_6_Done.png` |
| Prototype source | `design/source/src/onboard.js` (logic, loads after `v1.js`), `design/source/src/onboard.html` (template, `@@onboard@@` in `src/main.html`), the "First-run onboarding" block at the end of `src/style.css`, and the boards at the end of `boards-new.mjs`. `shoot.mjs` takes optional `scale` and `wait` per board. |

The onboarding shows only on boards whose start state has `ob`. Every other screen, including `V1_Welcome`, keeps the page
v1 builds. Settings changed in the flow (mode, colour and the privacy switches) are the same state that the prototype's
Settings pages use, so they carry over.

Rebuild as in docs/DESIGN.md section 8:
`node standalone.mjs node_modules ../Orbverse.html`, then `git checkout design-files`, then `node shoot.mjs Onboard_1_Hello …`.

## Layout and shared parts

- **Page.** A full tab at `chrome://welcome` (shown as `orbverse://welcome`), with the normal window around it. The tab title
  is "Welcome to Orbverse" and the tab icon is the logo. The background is `base`, so it follows the mode and window colour.
- **Column.** 560 wide and centred, with 32 padding at the sides.
- **Progress.** A row of 6 dots at the top, centred in a 72-high band. Each dot is 6 × 6 with a 3 radius and a 6 gap. The
  current step is a 20 × 6 pill in `#0E7AFF`. Steps already done are `dim` at 90 %, and steps still to come are `off` at 55 %.
  The row has `role="img"` and the label "Step N of 6".
- **Step content.**
  - Steps 2–5 start 16 below the dots. Each has an h1 (24/32, weight 500, −0.02 em) and a `dim` 13/20 line 6 below it, then
    24 (20 on steps 4–5) to the controls.
  - Steps 1 and 6 are centred in the column, both across and down.
- **Footer (steps 2–5).**
  - It sticks to the bottom of the page, with padding `20 0 32` on `base`.
  - Left: "Back" (Lucide `chevron-left` 16 and the text), a ghost button.
  - Right: "Skip" (ghost) and the main button.
  - Ghost buttons are 36 high, 18 radius, `dim` text, with `fill` and `ink` on hover. The main button is 36 high, 18 padding,
    an `ink` pill with `base` text, weight 500.
- **Rows.**
  - Step 2 rows are 52 high (picker) or 40 high (checkboxes, progress). Steps 4–5 rows are 56 high.
  - A row has an 18 px Lucide icon in `dim`, a title in `ink`, a `dim` second line, and its control at the end.
  - There are no lines between rows, as in the rest of Orbverse.
- **Accent.** `#0E7AFF` is used only for the current progress dot, checked checkboxes, the picked radio, "done" checks, the
  import progress line and the logo ring. Buttons and switches stay monochrome (`ink`), as everywhere else.

## Steps

### 1. Hello (`Onboard_1_Hello`)

| | |
|---|---|
| Copy | **Welcome to Orbverse** (32/40, weight 500, −0.025 em) · *Maximum capability. Minimum interface.* (15/24, `dim`) · small print, 12/18 `dim`: "About a minute. Every step can be skipped, and changed later in Settings." |
| Controls | **Get started** (main button, at least 160 wide); **Skip setup** (ghost button under it). There is no footer and no Back. |
| Logo | An inline SVG copy of `design/logo/orbverse-icon.svg` at 72 px, with the same path, mask and colours. |
| Animation | The ring draws along its own path (`pathLength=1`, dash offset 1 to 0) in 480 ms, `cubic-bezier(.4,0,.2,1)`, starting at 60 ms. The dot settles from (+10, −12) at 50 % scale to its place in 220 ms, `cubic-bezier(.2,0,0,1)`, starting at 420 ms. Then the title, tagline, buttons and small print rise 6 px and fade in, 220 ms each, at 220 / 280 / 340 / 400 ms. Everything has finished by about 640 ms. This is the one sequence longer than 220 ms; each part stays within 100–480 ms. |
| Skip | "Skip setup" ends the flow with the defaults: the privacy settings stay on, nothing is imported and nothing is asked of Windows. It opens the new tab page, as Start browsing does. |
| Esc | Same as Get started (it skips this step). |

### 2. Bring your stuff (`Onboard_2_Import`, `_Importing`, `_Imported`)

| | |
|---|---|
| Copy | **Bring your stuff** · "Copy what you use from another browser. It all stays on this device." |
| Picker | Heading "Found on this PC", then one radio row per detected browser: a 32 px `sel` circle with the initial (C, E, F; no brand logos), the name, and the profile ("Profile: Person 1") in `dim`. The picked row gets a `fill` background and an 18 px radio with a `#0E7AFF` ring and dot. This is `role="radiogroup"` with arrow keys moving between rows. Order: the current default browser first, then Chrome, Edge, Firefox. A browser with several profiles gets one row per profile. |
| What | Heading "What to bring", then a 2 × 2 grid of checkboxes: Bookmarks, Passwords, History (all on) and Autofill (off). Checked boxes are 18 px with a 5 radius, filled `#0E7AFF`, with a white Lucide `check` 12. An item the source can't give is hidden, not disabled. |
| Note | "Not listed? Import a bookmarks or passwords file any time in Settings › Import." |
| Footer | Back · Skip · **Import**. Import is disabled while no box is checked. |
| Importing | The picker is replaced by a row with the browser's initial, "Importing from Chrome…" and "You can carry on. It finishes in the background.", then a 2 px progress line (`fill` track, `#0E7AFF` bar, width transition 200 ms), then one 40-high row per chosen item. A row shows "Importing…" with a spinning Lucide `loader-circle` (800 ms a turn), "Waiting" with a `circle` in `off`, or its count with a `#0E7AFF` `circle-check`, for example "412 bookmarks". The main button becomes **Continue**, and you can leave while it runs. The section is `aria-live="polite"`. |
| Done | "Imported from Chrome" · "Everything is saved on this device." All rows are checked with their counts. The footer has Back and **Continue**, and no Skip. |
| Errors (not drawn) | When a source is open and locks its files, the row says "Close Firefox to import passwords" with a Retry button. An item that fails says "Couldn’t import" in `dim`, and the rest go on. With no browser found, the step shows "No other browsers found on this PC." and the file note, and the main button is Continue. |

### 3. Make it yours (`Onboard_3_Look`, `Onboard_3_Look_Light`)

| | |
|---|---|
| Copy | **Make it yours** · "Pick a mode and a window colour. You see it as you pick." · at the end, "Change these any time in Settings › Appearance." |
| Preview | A 184-high stage (18 radius, `fill` mixed 70 % into `base`) holding a mini browser window, 440 wide, 12 top corners, with a soft shadow: a tab row (the current tab on `fill` with a blue ring as its icon), a round address bar, and a new tab page drawn as a title line, a search pill and five shortcut tiles. It uses the window's own colour tokens, so it is exactly what the chosen mode and colour give. The page itself changes too. Colours cross-fade over 180 ms. The preview is `aria-hidden`; the controls carry the meaning. |
| Mode | Segmented System \| Light \| Dark (30-high pills, `sel` when picked; the fill slides over 150 ms as in Settings). **System is the default.** With System picked, "Follows Windows" shows under the label. This is `role="group"` with `aria-pressed`. |
| Window colour | Nine 32 px buttons, each with an 18 px dot: Grey (default), Blue, Red, Yellow, Green, Pink, Purple, Cyan, Orange. They use the dark or light value of the tab-group hues from DESIGN 1.1. The picked one has a 2 px `ink` inner ring, and its name shows under the label. Each has `aria-label` (the hue name) and `aria-pressed`. |
| Footer | Back · Skip · **Continue**. Changes take effect at once, so Skip keeps whatever was picked. |

### 4. Private by default (`Onboard_4_Private`)

| | |
|---|---|
| Copy | **Private by default** · "These are already on. They make tracking harder, but they don’t make you anonymous." · at the end, "Change any time in Settings › Privacy." |
| Rows (switch on) | `shield` **Block ads and trackers**: "Pages load faster and use less data". `lock` **Secure DNS (Quad9)**: "Encrypts the names of sites you look up, and blocks known dangerous ones". `fingerprint` **Fingerprinting protection**: "Makes small changes to what sites can measure about your device". `link-2-off` **Remove tracking from links**: "Takes identifiers such as fbclid and gclid out of links you open". `hand` **Ask sites not to sell my data**: "Sends Global Privacy Control. In some places, sites must honour it." |
| Switches | The Settings switch: 36 × 22, knob 16, `ink` track when on, knob glide 150 ms. `role="switch"`, `aria-labelledby` the row title. |
| Wording rules | No "anonymous", "untraceable" or "invisible". Wording matches Settings › Privacy (security phase 2 and 3). |
| Footer | Back · Skip · **Continue** |

### 5. Open links in Orbverse (`Onboard_5_Default`, `Onboard_5_Default_Done`)

| | |
|---|---|
| Copy | **Open links in Orbverse** · "Make Orbverse your default browser and keep it one click away." · at the end, "Windows asks you to confirm both. Orbverse can’t change them on its own." |
| Default browser | `globe` "Default browser" / "Links in other apps open in Orbverse" / **Make default** (a 32-high `sel` pill). After a press: "Windows Settings is open. Choose Orbverse there." with the button dimmed (`aria-disabled`). When Windows reports the change: a `#0E7AFF` `circle-check` 16 and **Orbverse is default** (`role="status"`), popping in over 150 ms. The second line is `aria-live="polite"`. Same strings as today (`IDS_ORB_WELCOME_*`). |
| Pin to taskbar | `pin` "Pin to taskbar" / "Open Orbverse from the taskbar" / **Pin**. After a press: "Windows is asking you to confirm." When done: the check and **Pinned**. If Windows says no, or pinning can't be offered, the row is hidden (see below); there is never an error here. |
| Skipping | If Orbverse already is the default and already pinned when the step is reached, the step is skipped automatically. If neither can be offered (for example a policy controls the default, or a portable build that can't pin), it is also skipped. |
| Footer | Back · Skip · **Continue** |

### 6. You’re set (`Onboard_6_Done`)

| | |
|---|---|
| Copy | A 48 px `fill` circle with a `#0E7AFF` `check` 22 · **You’re set** (28/36) · "A few keys worth knowing." |
| Shortcut chips | A 2 × 2 grid with an 8 gap. Each chip is 52 high, 14 radius, on `fill`, with the label on the left and keycaps on the right (Geist Mono 12/24, 24 high, 7 radius, `sel`): Command bar `Ctrl` `K` · Address bar `Ctrl` `L` · Split view `Alt` `Shift` `N` · Screenshot `Ctrl` `Shift` `S`. The list is a `<ul>` labelled "Keyboard shortcuts". The chips rise in 60 / 100 / 140 / 180 ms after the step glides in. |
| Controls | Back (ghost) · **Start browsing** (main button, at least 160 wide). Start browsing replaces the page with the new tab page (`StartBrowsing()`, as today). There is no Skip. Esc does the same as Start browsing. |
| Shortcuts not built yet | Ctrl+K (command bar) and Ctrl+Shift+S (screenshot) come from docs/FEATURES-EXTRAS-PLAN.md items 1 and 4. Until they ship, their chips are left out (the grid becomes 1 × 2). Alt+Shift+N (split view) and Ctrl+L are Chromium's own and are always there. |

## Motion

| What | Timing | Reduced motion |
|---|---|---|
| Step change | The new step glides in 16 px from the right (from the left when going Back) and fades in, 220 ms, `cubic-bezier(.2,0,0,1)`. The old step is removed at once. | No glide or fade |
| Progress dots | width, colour and opacity, 180 ms | instant |
| Logo (step 1) | as described in step 1 | the logo is drawn complete, and the text shows at once |
| Checks and done states | scale from 85 % and fade, 150 ms | instant |
| Import spinner | one turn every 800 ms, linear | it stays still |
| Switches, segmented picks, hovers | 150 / 150 / 120 ms (the Settings timings) | instant |
| Preview colours | 180 ms | instant |

The real page uses `@media (prefers-reduced-motion: reduce)` for this, as the other Orbverse WebUI pages do. Chromium maps
the Windows setting "Animation effects" to it.

## Keyboard and accessibility

- **Tab order.** Progress (not focusable), then the step's controls in reading order, then Back, Skip and the main button.
- **Focus on a step change.** When a step changes, focus moves to its h1 (`tabindex="-1"`, no visible ring), so screen
  readers announce the new step. The document title stays "Welcome to Orbverse".
- **Esc.** Skips the current step. On step 1 it does the same as Get started, and on step 6 the same as Start browsing.
  It does nothing while a Windows dialog is up.
- **Back.**
  - Alt+Left and the browser's Back button go to the previous step. Each step is its own history entry:
    `chrome://welcome/import`, `/look`, `/privacy`, `/default`, `/done`, using `history.pushState`.
  - Forward works the same way.
  - A reload stays on the current step.
- **Enter and Space** activate the focused control (native buttons). The browser picker is a radiogroup, so arrow keys move
  between rows and Space picks one.
- **Contrast.** Text is `ink` or `dim` on `base`, as in Settings, which keeps the 4.5:1 rule on every tint. `#0E7AFF` is used
  only for non-text marks, where 3:1 is enough (3.7:1 on light `base`, 4.4:1 on dark).
- **Targets.** At least 32 × 32 everywhere. The checkbox rows and radio rows are clickable across their whole width.
- **Live regions.** The import progress, and the Default and Pin result lines, are polite live regions.
- **High contrast (Windows).** The prototype draws dots, checkbox fills and switch tracks as backgrounds. Under
  `forced-colors` those vanish, so the build must give them `forced-color-adjust` or system-colour borders
  (`CanvasText`, `Highlight`) [U: check on a high-contrast theme].

## What Chromium 159 gives us, and what we write

[V] means checked against `raw.githubusercontent.com/chromium/chromium/159.0.8154.112/`. [U] means not verified.

### Page and first-run plumbing

- **Today.** `defaultbrowser/0006` makes the first-run tab `chrome://welcome/` in `chrome_browser_main.cc`. The page is
  `src-overlay/chrome/browser/ui/webui/orbverse/welcome/` (WebUIController and mojo `PageHandler`, `webui/0020`) and
  `src-overlay/chrome/browser/resources/orbverse/welcome/` (Lit).
- **The new flow** stays on the same URL and handler. The Lit app gets one element per step and a small router on
  `location.pathname`. New mojo methods are listed below.
- `first_run::IsChromeFirstRun()` and `--no-first-run` keep working, because nothing changes there.

### Step 2: importer

- **What Chromium imports from.**
  - `ImporterList::DetectSourceProfiles(locale, include_interactive_profiles, callback)` in
    `chrome/browser/importer/importer_list.{h,cc}` [V].
  - On Windows it detects only **Firefox**, **IE** and **legacy (EdgeHTML) Edge**, plus a bookmarks HTML file [V].
  - `user_data_importer::ImporterType` (`components/user_data_importer/common/importer_type.h`) is `TYPE_IE`,
    `TYPE_FIREFOX`, `TYPE_BOOKMARKS_FILE` and `TYPE_EDGE` [V].
  - `TYPE_EDGE` only works if `importer::EdgeImporterCanImport()` finds the old EdgeHTML store, and it brings favourites
    only [V]. Current Edge (Chromium) and **Chrome are not supported by upstream**.
- **What Firefox gives.**
  - History, bookmarks ("favourites") and autofill form data, plus passwords on Windows, through NSS (`logins.json`) [V].
  - It runs in a utility process. `ExternalProcessImporterHost::StartImportSettings()` and `ProfileWriter` take care of
    this, and they report per-item start and end (`NotifyItemStarted` / `NotifyItemEnded`) [V]. Those events drive the
    progress rows.
  - Items are the `user_data_importer::ImportItem` bits `HISTORY`, `FAVORITES`, `PASSWORDS` and `AUTOFILL_FORM_DATA` [V].
- **The Settings import dialog already uses this.**
  - `chrome/browser/ui/webui/settings/import_data_handler.{h,cc}` [V] handles `initializeImportDialog`, `importData` and
    `importFromBookmarksFile`, sends the `import-data-status-changed` event, and stores the choices in the
    `prefs::kImportDialog*` booleans [V].
  - The Welcome handler should reuse the same calls, or embed `ImportDataHandler` as a second handler on the Welcome
    WebUI, so that we don't fork the logic.
- **Chrome and Edge (Chromium) need our own importer.** This is the biggest work item in the flow. The proposal is a new
  `TYPE_CHROMIUM_FAMILY` source in `src-overlay`:
  - Detect `%LOCALAPPDATA%\Google\Chrome\User Data` and `…\Microsoft\Edge\User Data`, and read `Local State` →
    `profile.info_cache` for profile names.
  - **Bookmarks.** Parse the `Bookmarks` JSON (`bookmarks::BookmarkCodec`).
  - **History.** Copy `History` (SQLite) to a temp file first, because the browser locks it while running. Read `urls`
    and `visits`.
  - **Autofill.** From `Web Data` (`autofill` table).
  - **Passwords.** From `Login Data`. The values are AES-GCM encrypted. The key is in `Local State`
    (`os_crypt.encrypted_key`) and is protected by DPAPI for the same user.
    - [U] Chrome's App-Bound Encryption (v20 values, Chrome 127+) is documented for cookies. Whether it also covers
      `Login Data` in current Chrome and Edge must be checked on real profiles.
    - If it does, passwords can't be read directly. The flow then offers the honest route instead: "Export passwords from
      Chrome (Settings › Passwords › Export) and choose the file". That file goes through Chromium's CSV importer,
      `password_manager::PasswordImporter` (`components/password_manager/core/browser/import/password_importer.h`) [V].
  - Run the importer in the existing importer utility process, so it is sandboxed like Firefox.
  - Size: about 4–6 days with tests.
- **Counts for the done state.** `ProfileWriter` doesn't return counts [U: check whether `ImporterHost` observers report
  them]. Counting in our own writer wrapper is simple. If counts turn out to be hard, the rows show only the check.

### Step 3: theme

- **Mode.** `ThemeService::SetBrowserColorScheme(BrowserColorScheme::{kSystem,kLight,kDark})` [V,
  `chrome/browser/themes/theme_service.h`]. Settings already does this through the colour-scheme mojo handler (webui/0013).
- **Window colour.** Use the same path as Settings › Appearance › Colour (docs/M1-IMPLEMENTATION.md, webui/0013):
  - A hue calls `ThemeService::SetUserColorAndBrowserColorVariant(hue, BrowserColorVariant::kTonalSpot)` [V, method
    present], which the ui/0012 colour mixer tints from.
  - Grey calls `UseDefaultTheme()` [V].
  - Copy the `AppearanceHandler` `getOrbverseWindowTint` / `setOrbverseWindowTint` calls into the Welcome handler, or move
    them to a shared helper in `chrome/browser/orbverse/`.
- **Live preview.** The page reads `chrome://theme/colors.css` and reloads it on theme change, as the new tab page does
  (M1 Round 4), so the whole page and the mini window follow without extra code.

### Step 4: privacy rows → prefs

| Row | Pref (default) | Scope | Written by |
|---|---|---|---|
| Block ads and trackers | `orbverse.adblock.enabled` (true) | local state | existing `GetAdblockEnabled` / `SetAdblockEnabled` on the Welcome mojo interface |
| Secure DNS (Quad9) | `prefs::kDnsOverHttpsMode` `automatic` + `kDnsOverHttpsTemplates` Quad9 (docs/SECURITY-SPEED-PLAN.md §SEC DNS) | local state | new `SetSecureDnsEnabled(bool)`: on = `automatic` + Quad9 template; off = `off`. A Strict mode or another provider picked later in Settings is shown as on and left alone. |
| Fingerprinting protection | `orbverse.security.fingerprinting_level` (Standard) | profile | on = Standard, off = Off; Strict is kept if already set |
| Remove tracking from links | `orbverse.security.strip_tracking_params` (true) | profile | direct |
| Ask sites not to sell my data | `universal_optout.enabled` (true, `security/0021`) | profile | direct |

New mojo methods: `GetPrivacyState() => (PrivacyState)` and `SetPrivacySetting(PrivacySetting, bool)`. The page doesn't write
prefs directly. The handler checks the pref service, so a pref controlled by policy shows as locked (switch disabled, with
Chromium's "Controlled by your organisation" line).

### Step 5: default browser and pin

- **Default browser.** Use the existing `GetDefaultBrowserState()` and `MakeDefault()` from defaultbrowser/0002–0006,
  unchanged:
  - Windows Settings opens (with `registeredAUMID` for MSIX, from defaultbrowser/0004).
  - The page checks again when it gets focus back.
  - It uses up the one-time startup bubble.
- **Pin to taskbar.**
  - Chromium 159 has `browser_util::ShouldOfferToPin()` and `browser_util::PinAppToTaskbar()` in
    `chrome/browser/win/taskbar_manager.{h,cc}` [V].
  - These use the Windows `ITaskbarManager` (`RequestPinCurrentAppAsync()`, which shows Windows' own confirmation dialog),
    and there is a `PinAppToTaskbarChannel::kFirstRunExperience` channel [V].
  - The pin infobar calls them with `ShellUtil::GetBrowserModelId(InstallUtil::IsPerUserInstall())` [V,
    `pin_infobar_controller.cc`].
  - The API is a Windows **Limited Access Feature**. `PinLimitedAccessFeatureAvailable()` unlocks
    `com.microsoft.windows.taskbar.pin` with a token, and an attestation built from `kLimitedAccessFeatureIdentity`
    (`base/win/limited_access_features.cc`). Both are hard-coded for Google Chrome or for Chromium [V].
  - Those values belong to Google's and Chromium's publisher identities. **Orbverse must request its own LAF token from
    Microsoft for its package or publisher identity** and patch both constants (a small `branding/` patch). [U: Microsoft's
    approval process and time; whether the unlock works for the MSIX package family and for the unpackaged installer build
    alike.]
  - Pinning also needs a Start-menu shortcut with the same AppUserModelID. MSIX provides its own Start entry
    (`<PackageFamilyName>!Orbverse`) [U: check that `get_IsPinningAllowed()` is true for it]. The installer build creates
    one. The portable build has none, so the row hides there.
  - Until the token exists, `ShouldOfferToPin()` returns false and the **row is hidden**. The step then shows only Default
    browser. Nothing in the design depends on Pin being there.
  - docs/M1-IMPLEMENTATION.md notes that the taskbar-pin step Chromium bundles with "Make default" is turned off. That stays
    off. Pin is only ever its own button here.
  - New mojo methods: `GetPinState() => (bool can_offer, bool pinned)` (`ShouldOfferToPin` plus
    `shell_integration::win::GetIsPinnedToTaskbarState` [V]) and `PinToTaskbar() => (bool pinned)`.

### Step 6

- Static content. `StartBrowsing()` exists.
- Shortcut chips are shown only for commands that exist in the build. The handler returns the list; the page doesn't hard-code
  which features shipped.

## Strings

All new strings go in `orbverse_default_browser_strings.grdp`, next to the current Welcome strings, or in a new
`orbverse_welcome_strings.grdp` included from the same place. Use British spelling and short sentences. Kept as they are:
`IDS_ORB_WELCOME_TITLE`, `_DEFAULT_BROWSER`, `_IS_DEFAULT`, `_SETTINGS_OPENED`, `_ADBLOCK`, `_START_BROWSING`,
`IDS_ORB_DEFAULT_BROWSER_MAKE_DEFAULT`, `IDS_ORB_SETTINGS_DEFAULT_BROWSER_SUBLABEL`. Superseded:
`IDS_ORB_WELCOME_MAKE_IT_YOURS` (now a step title), `_ADBLOCK_SUBLABEL` (now "Pages load faster and use less data"). The
copy in the tables above is the source text.

## Implementation notes for the build

1. **One WebUI.** Keep chrome://welcome and its handler. Add the step router, step elements and the mojo methods above.
   There are no new grit ids; the existing 5420 (+10) range is enough.
2. **Completion state.** A local-state pref `orbverse.welcome.completed_step` (int) and `orbverse.welcome.done` (bool).
   - If Orbverse closes during onboarding, the next start does **not** show it again. First run is first run. The steps
     stay available at `chrome://welcome` (in orbverse://pages under "Welcome to Orbverse").
   - Settings › "Import bookmarks and settings" opens Chromium's dialog, as now.
3. **Importer.**
   - First reuse `ImporterList` and `ExternalProcessImporterHost` for Firefox and the bookmarks file (about 1 day).
   - Then add the Chromium-family importer (about 4–6 days), behind a build flag so it can ship later.
   - The Welcome step shows only the sources the build can actually import.
4. **Theme and privacy.** Move the window-tint helpers out of `AppearanceHandler` (webui/0013) into
   `chrome/browser/orbverse/appearance/` so that Settings and Welcome share them.
5. **Pin.**
   - A `branding/` patch for the LAF token and identity, once Microsoft issues them.
   - The handler uses `kFirstRunExperience` as the channel.
6. **Tests.**
   - Browser test: first run opens chrome://welcome/; Skip setup lands on the new tab page with every privacy pref at its
     default.
   - Each `Set*` call changes the right pref.
   - Back and Forward walk the steps.
   - Reduced motion: there are no animations (`getAnimations()` is empty).
   - An importer unit test on a Chrome profile fixture (Bookmarks JSON, History copy).
7. **Size.** UI and handler 3–4 days. Firefox import wiring 1 day. Chromium-family importer 4–6 days. Pin 0.5 day plus the
   wait for Microsoft. Strings and tests 1–2 days.

## Open questions for the owner (answered)

Owner-approved answers, built as listed: (1) the CSV route for Chrome/Edge passwords that can't be read directly;
(2) the Pin row hidden until Orbverse has its own token (build-time switch, off); (3) "Skip setup" goes to step 6;
(4) Continue allowed while the import runs (it finishes in the background, with a notice on a later step);
(5) shortcut chips: Ctrl+L and Alt+Shift+N always, Ctrl+K and Ctrl+Shift+S when their commands are in the build;
(6) no search-engine step.

Original questions:

1. **Chrome and Edge passwords.** If App-Bound Encryption blocks reading them, is the CSV route acceptable (export from
   Chrome, then pick the file in Orbverse)? The alternative is to leave passwords out for Chrome and Edge.
2. **The Pin row before Microsoft's token.** Hide the row (the recommendation, so the step shows only Default browser), or
   drop Pin from v1 and add it later?
3. **"Skip setup" on Hello** ends the whole flow (defaults kept). Should it go to step 6 instead, so people still see the
   shortcuts?
4. **Import while you carry on.** Continue is allowed during an import (it finishes in the background). Is that fine, or
   should Continue wait until the import is done?
5. **Shortcut chips before the command bar and screenshot ship.** Leave those chips out (recommended), or show them as
   "Coming soon"?
6. **Search engine.** Google is the decided default and the flow doesn't ask. Confirm that no search-engine step is wanted
   (the EU choice screen rules don't apply to a browser without Google's distribution deal [U]).

## Build status

Built in src-overlay (owned files only; `patches/series` unchanged, so no onboarding patch block exists):

| Part | Where |
|---|---|
| Mojo interface (`Page` added for theme and import events) | `chrome/browser/ui/webui/orbverse/welcome/welcome.mojom` |
| Handler, WebUI (ThemeSource, CSP for chrome://theme) | `welcome_handler.{h,cc}`, `welcome_ui.{h,cc}` |
| Import job, source detection, counting `ProfileWriter` | `welcome_import.{h,cc}` |
| Chrome / Edge reader and its unit test | `chrome/browser/orbverse/importer/` |
| Window colours shared helper | `chrome/browser/orbverse/appearance/window_tint.{h,cc}` |
| Page (router, six steps, icons, CSS) | `chrome/browser/resources/orbverse/welcome/` |
| Strings (`IDS_ORB_ONBOARD_*`) | `chrome/app/orbverse_default_browser_strings.grdp` |

Checked locally: tsc and the 159 ESLint rules (type-aware, Lit template rules) clean against a hand-written stub of the
generated mojom; Stylelint (159 config) clean; a headless run of the page with a fake browser proxy walked all six
steps, Back / Forward / Alt+Left / Esc, the import progress states, reduced motion (`getAnimations()` empty) and light
mode with no console errors. The C++ was not compiled.

Differences from the plan, on purpose:

- **Completion prefs** `orbverse.welcome.completed_step` / `orbverse.welcome.done` are not added: nothing reads them
  (first run is decided by `first_run::IsChromeFirstRun()`, the steps stay at `chrome://welcome`), and registering them
  needs a `browser_prefs.cc` patch in a hotspot other lanes edit.
- **Settings › Colour** still has its own tint table (webui/0013); `orbverse/appearance/window_tint` holds the same
  values for Welcome. Moving AppearanceHandler onto it is a later clean-up.
- **The Chromium-family importer runs on the thread pool in the browser process**, not in the importer utility process:
  it only reads JSON and SQLite copies and needs DPAPI as the same user. Same read-only, no-network rules.
- **Passwords route**: "Import file" opens `chrome://password-manager/settings?import=true`, which starts Chromium's own
  CSV import (`PasswordImporter`, with its conflict handling and "delete the file" offer) in a new tab.
- **History visits** are written with `history::SOURCE_IE_IMPORTED` (the generic imported-from-another-browser source
  the legacy Edge importer uses); 20,000 most recent pages, 10,000 autofill entries at most.
- **App-Bound Encryption** [U]: decided per value at run time. "v10"/"v11" values (key in Local State, DPAPI, same user,
  no elevation) are imported; "v20" values (App-Bound, Chrome 127+ for cookies, and in newer Chrome versions possibly
  passwords) and any value that fails to decrypt are counted as locked, and the row offers "Import file". Edge 159-era
  profiles are expected to be "v10" for passwords, but this was not checked on real profiles.
- **The Pin row's code** (`ShouldOfferToPin`, `PinAppToTaskbar`, `GetIsPinnedToTaskbarState`) is compiled only with the
  GN arg `orbverse_taskbar_pin_laf = true`; its extra deps (`//chrome/browser/win:taskbar_manager`,
  `//chrome/installer/util:with_no_strings`) are unchecked [U].

Compile risks (C++ not compiled):

- `sql::Database(DatabaseOptions(), "FirefoxImporter")`: the tag must be a `DatabaseTag` variant in
  `tools/metrics/histograms/metadata/sql/histograms.xml` (consteval check); "FirefoxImporter" is one at 159 [V].
- `CountingProfileWriter` overrides `ProfileWriter`'s virtual `AddPasswordForm`, `AddHistoryPage`, `AddBookmarks`,
  `AddAutocompleteFormDataEntries` and relies on `RefCountedThreadSafe<ProfileWriter>` deleting through the virtual
  protected destructor [V signatures at 159].
- GN: Welcome now depends on `//chrome/browser/importer` (header target; `:impl` is linked by `//chrome/browser`),
  `//chrome/browser/themes`, `//chrome/browser/ui/webui:theme_source`, `//chrome/app:command_ids`,
  `//components/universal_optout`, `//components/autofill/core/browser`, `//sql`, `//crypto`. A dependency cycle
  through `//chrome/browser/ui/webui` (which depends on Welcome) is the main `gn gen` risk [U].
- `crypt32.lib` for `CryptUnprotectData`; `UNSAFE_BUFFERS` around the DPAPI output span.
- `base::DictValue` / `base::ListValue` iteration and `FindDictByDottedPath`, `base::JSONReader::ReadDict`,
  `base::CopyFileContents(File&, File&)`, `base::File::FLAG_WIN_SHARE_DELETE`, `crypto::aead::Open` [V at 159].
- `content::PageNavigator::OpenURL(params, navigation_handle_callback)` two-argument form [V].
- `ExternalProcessImporterHost` headless + Firefox lock calls `ImportEnded()` synchronously inside
  `StartImportSettings()`; the job only posts `Finish()` from there.
- The page's mojom TypeScript was checked against a hand-written stub; a name mismatch with the generated
  `welcome.mojom-webui.ts` (enum or struct field names) would show as a tsc error at build time.
