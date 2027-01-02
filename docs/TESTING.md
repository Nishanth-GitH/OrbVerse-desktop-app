# Orbverse — testing

How Orbverse is checked before a release. Chromium is only built in GitHub Actions (docs/BUILD.md), so testing has three layers:

1. **Cheap checks on every PR** (Linux, no compile, a few minutes).
2. **Smoke test** of the built Windows executable (job `smoke` in build-x64, Windows runner; section 3), and **UI screenshots** of the real browser window (job `ui-shots`; section 4) for people to review.
3. **Manual checklist** on a real Windows PC (about 20 minutes per area).

Sections are per milestone area. Each area owns its section; add a new section rather than editing another area's list.

---

## 1. Cheap checks (every PR)

Both run in the `patch-check` job of `.github/workflows/build-x64.yml`:

```sh
python3 -m unittest discover -s scripts -p 'test_*.py'   # tooling + validators
python3 scripts/check_patches.py                          # whole series applies to 159
```

Area-specific checks that run inside the unit tests:

| Check | What it proves |
|---|---|
| `scripts/test_validate_workspaces_json.py` | The Python mirror of the workspaces import validator (`scripts/validate_workspaces_json.py`) gives the hand-worked result for every fixture in `scripts/testdata/workspaces/` (`expected.json`), and its limits, colour names and debug-URL hosts still match the C++ sources in `src-overlay/chrome/browser/orbverse/workspaces/`. Run it alone with `python3 scripts/validate_workspaces_json.py --check`. |

To see what an import would do with a real exported file: `python3 scripts/validate_workspaces_json.py "Orbverse workspaces 2026-12-27.json"`.

---

## 2. M2: Workspaces and profiles

Plan: `docs/WORKSPACES-PROFILES-PLAN.md` (sections 16.3 and 16.4 list what these steps cover). Pictures: `design/pictures-new/Workspace*.png`, `ProfilePicker.png`, `ProfileSwitch.png`, `Profiles.png`.

### 2.1 Smoke test steps (Windows runner, CDP)

For the smoke-test job (to be added to `scripts/smoke_test.py`, section 3; not automated yet, PLAN 9.2). The browser is driven over `--remote-debugging-port=9222`; `chrome://workspaces` is a WebUI page, and CDP can attach to it like any other target. The page is a Lit app: `document.querySelector('workspaces-app').shadowRoot` holds the rows (`.row[data-id]`), the "Open" buttons (`cr-button.open`), the delete buttons (`cr-icon-button[iron-icon="cr:close"]`) and the header buttons (New / Import / Export, in that order).

1. Launch `chrome.exe --user-data-dir=%TEMP%\orbws --no-first-run --remote-debugging-port=9222 --restore-last-session about:blank`.
2. Open five pages in the first window (`Target.createTarget` with `https://example.com/?a1` … `?a5`; no network needed if the runner blocks it, the tab URL is what counts). Wait 3 s (snapshots are debounced by 2 s).
3. Open `chrome://workspaces`. Assert one row, named **Home**, second line "6 tabs, open in this window" (five pages + the workspaces page), trailing label "Current". (First run: the first window becomes "Home", plan 10.6.)
4. Click **New workspace**, type `B`, press Enter. Assert two rows and that `/json/list` now shows only the new tab's page target in that window (the Home tabs were closed without "Recently closed" entries).
5. Open three pages (`?b1` … `?b3`), wait 3 s, then open `chrome://workspaces` again and click **Open** on Home. Assert the page targets are `?a1` … `?a5` in order, plus the workspaces page; `?b*` are gone. Only the active tab has a renderer: `Target.getTargets` lists the others as not attached / not loaded (lazy loading, plan 6.3).
6. Switch back to B and to Home once more; assert the URLs and their order each time.
7. Close the browser with `Browser.close`, relaunch with the same `--user-data-dir` and `--restore-last-session`. Assert the window holds Home's tabs and `chrome://workspaces` shows Home as "Current" and B as "3 tabs" with an **Open** button (session binding, plan 4.5).
8. Delete B with its `x` button; assert the row turns into "B deleted." with Undo; click Undo; assert B is back.
9. Big workspace: create workspace `Big` from a window with 200 tabs (`?n0` … `?n199`, opened by CDP), switch to Home and back to Big; assert 200 page targets come back in order and the browser stayed responsive (each CDP call answers in under 2 s while the switch runs; batches of 50 per task, plan 10.7). Record the browser process private memory before and after (`SystemInfo.getProcessInfo` or Task Manager screenshot) as an artifact.
10. Profiles: launch with a second profile (`--profile-directory="Profile 1"` once to create it), relaunch with `--show-profile-picker` [U: switch name in 159; otherwise set `browser.show_profile_picker_on_startup` in Local State]. Screenshot the picker window (whole-desktop capture) for review against `ProfilePicker.png`.
11. Upload the screenshots and the memory numbers as artifacts.

Export and import open the native file dialog and are not automated (there is no test-only switch for the path); they are in the manual list. The import rules themselves are covered by the cheap checks.

### 2.2 Manual checklist

Use a fresh profile unless a step says otherwise. Dark and light mode where it matters.

**App menu (`WorkspaceSwitch.png`)**
- [ ] Menu → Workspaces shows Home with a check and "N tabs"; rows are two-line; then New workspace and Manage workspaces.
- [ ] In a window that is not part of a workspace, the first row is "Save this window as a workspace".
- [ ] Narrator reads a row as "Home, 5 tabs" and says checked on the current one.

**Create and rename card (`WorkspaceNew.png`)**
- [ ] New workspace opens the card under the toolbar: "Starts with a new tab. Your other tabs stay in Home."; the name field is focused.
- [ ] Enter creates; Esc cancels and focus returns to the window; an empty name keeps the card open.
- [ ] Rename (from the page, click the name or F2) changes the name everywhere.

**Switching**
- [ ] Switch with 20 tabs: only the active tab loads (the others show no favicon spinner until clicked); pinned tabs and tab groups come back in order with their titles, colours and collapsed state.
- [ ] Type into a simple form, switch away and back: the text is still there.
- [ ] Page with a `beforeunload` handler (e.g. `data:`-free test page that sets `onbeforeunload`): choose **Stay** → the switch is rolled back; every tab is back where it was, **including tabs in tab groups** (same group, title and colour); Narrator says "Stayed in Home".
- [ ] Ctrl+Shift+T after a switch does **not** reopen the previous workspace's tabs.
- [ ] Animations: old tabs fade out, new tabs fade in with a small glide; the page area dims very slightly and comes back. No flash, no ripple of tab insert animations.
- [ ] With Windows Settings → Accessibility → Visual effects → Animation effects **off**: no fades at all; the switch is instant.
- [ ] Workspace with 150+ tabs: switching keeps the window responsive (you can move it while tabs go in) and all tabs come back in order.

**Restart and recovery**
- [ ] Restart with "Continue where you left off": each window is back in its workspace (page shows "Current" on the right row).
- [ ] Close a window that shows workspace W (with another window open), then Ctrl+Shift+T: the window comes back and the page shows W as "Current" in it. If W was opened in another window meanwhile, the reopened window is not part of a workspace.
- [ ] Kill the process during a switch (Task Manager → End task right after clicking Open on a big workspace), start again: both workspaces are still listed with their tabs, and a message under the menu button says "Orbverse closed while switching workspaces" / "Home and Work are saved." with OK. The window is in the workspace whose tabs it mostly holds.

**Page (`Workspaces.png`)**
- [ ] Rows: "5 tabs, open in this window" / "8 tabs, 1 group" / "3 tabs"; "Current" label or Open button; `x` deletes.
- [ ] Delete current workspace: the window keeps its tabs and is no longer part of a workspace; Undo works for 8 s and rebinds the window. With "Ask before closing a workspace" on, a confirm card appears first.
- [ ] Alt+Shift+Up/Down moves a focused row; the order shows in the menu too.
- [ ] Toggles persist after restart.
- [ ] Export, delete all, import: names, tabs, pinned tabs and groups come back; the exported file contains addresses and titles only (open it in Notepad: no form data, no history).
- [ ] Import a broken file, a file from a "newer Orbverse" (`"version": 2`) and a non-Orbverse JSON file: a clear message each time and nothing changes. (Ready-made files: `scripts/testdata/workspaces/not_json.json`, `newer_version.json`, `wrong_format.json`.)
- [ ] Import `scripts/testdata/workspaces/bad_urls.json`: "Imported 1 workspace. 19 tabs were skipped."; the workspace has 5 tabs.

**Private windows and other window types**
- [ ] Private window: no Workspaces row in the menu; `chrome://workspaces` is not available.
- [ ] App/PWA windows and pop-ups are never part of a workspace.

**Shortcuts (if turned on on the page)**
- [ ] Alt+Shift+1…9 opens workspace N; Alt+Shift+PageUp/PageDown goes to the previous/next one. With two keyboard layouts installed, the shortcut does not switch the layout.

**Profiles**
- [ ] Profile picker (`ProfilePicker.png`): one card, 400 wide, rounded, on the dark/light background; title "Who's browsing?" and the subtitle; no Google sign-in anywhere; no Guest row.
- [ ] Profile rows are two-line: initials avatar in a colour, name, "Last used today" / "Last used yesterday" / "Last used 3 days ago". Hover and keyboard focus show a soft fill.
- [ ] Add profile goes straight to the name/colour step (no "sign in" choice) and creates a local profile.
- [ ] Private window opens an Incognito window of the last used profile and closes the picker.
- [ ] "Show this when Orbverse starts" switch persists; with only one profile it is hidden (Chromium behaviour).
- [ ] With one profile there is no profile button in the toolbar; after adding a second profile, new windows show it. A Private window always shows its indicator.
- [ ] App menu: the Profiles row appears only with two or more profiles (`ProfileSwitch.png`): "Personal — This window" checked, "Work — Opens in a new window", Add profile, Private window, Manage profiles.
- [ ] `chrome://profiles` (`Profiles.png`): Open, rename (click the name), delete with the confirm card; the switch "Show the profile picker when Orbverse starts" matches the picker's switch.
- [ ] Narrator reads picker rows by name ("Open Work"); avatars are not read.
- [ ] (Round 3) Open a workspace with 150+ tabs from an unsaved window: a new window fills in batches, the UI stays responsive, and the workspace is not saved until the last tab is in (close the window halfway: the workspace still has all its tabs).
- [ ] (Round 3) With one profile and a window open, add a second profile from `chrome://profiles`: the toolbar profile button appears in the open window; delete it again: the button hides.

### 2.3 WebUI round 5 (docs/M1-IMPLEMENTATION.md "Round 5 (WebUI)")

- [ ] Settings shows `orbverse://settings/appearance` in the address bar; editing it to `orbverse://history` + Enter opens History; typing `orbverse://flags` is not sent to the search engine. Copying the whole unedited address gives `chrome://…`.
- [ ] `orbverse://pages` lists "For everyday use" and "For fixing and testing"; "Search pages" filters both; rows open their pages; the bar keeps `orbverse://pages`.
- [ ] Settings > Appearance rows: Mode, Colour, Tabs, Address bar, Bookmarks bar, Home button, New tab page, page previews, …, Text (Font size, Page zoom).
- [ ] Settings > Appearance > New tab page: each switch and the background change an open new tab page at once; the page's Customise panel changes show in Settings. After upgrading from a build with localStorage switches, the old choices are kept (once), and an own picture stays.
- [ ] "Search settings" under a page title: typing moves the text to the toolbar search, results show, and the in-page fields hide until the search is cleared.
- [ ] Welcome (`chrome://welcome`, first run): Make default, the ad blocker switch and Start browsing work as before (now Mojo).

---

## 3. Build smoke test (every finished build)

`scripts/smoke_test.py`, run by the `smoke` job of `.github/workflows/build-x64.yml` after `complete`, on `windows-2022`. It downloads `orbverse-x64`, unzips `orbverse_*_portable_x64.zip` and `orbverse_*_chromedriver_x64.zip`, and starts `chrome.exe` with a fresh temporary profile (`--user-data-dir`, `--no-first-run`, headless). It never passes `--no-sandbox`, `--disable-web-security` or `--disable-encryption`.

**It never blocks a build or a release.** `release` depends on `complete` only, the job and its steps are `continue-on-error`, and the script exits 0 even when checks fail (`--strict` exits 1; for local use only).

| Check | Passes when |
|---|---|
| `launch` | The browser starts (selenium: a chromedriver session opens; cli: a headless run exits 0). |
| `local_page` | A page served by the script on `127.0.0.1` loads and its script ran. |
| `example_com` | `https://example.com` loads ("Example Domain"). Needs the runner's network. |
| `new_tab` | `chrome://new-tab-page-third-party` has the Orbverse page (`#page`) and the prompt box (`#searchBox` filled by script; cli: present in the DOM). |
| `adblock` | On a local test page the control image `/static/orbverse-smoke-control.png` reaches the local server and `/ads/banners/orbverse-smoke.png` never does. The path matches the bundled EasyList rule `/ads/banners/*$image`; `scripts/test_smoke_test.py` fails if a list update drops that rule. Up to 6 tries 5 s apart, because the engine loads its lists in the background after startup. |
| `version` | `chrome://version` contains "Orbverse". |

**Drivers.** Preferred: Selenium 4 (`pip install selenium==4.*` in the job; Apache-2.0, test tooling only, never shipped) with the `chromedriver.exe` built from the same tree. If Selenium or chromedriver is missing or the session fails to start, the script falls back to one `chrome.exe --headless --dump-dom` / `--screenshot` run per check with the same profile; it then checks the DOM after load instead of live script state. The summary names the driver used.

**Output.** One PNG per check (`2-local_page.png` … `6-version.png`), `results.json` and `summary.md` in artifact `orbverse-smoke` (14 days); the summary table is also in the run summary.

**Run it yourself** on Windows, from a downloaded `orbverse-x64`:

```bat
pip install "selenium==4.*"
python scripts\smoke_test.py --artifact-dir path\to\orbverse-x64 --out smoke
python scripts\smoke_test.py --exe path\to\chrome.exe --driver chromedriver.exe --out smoke --headed
```

**Offline checks** (`scripts/test_smoke_test.py`, in the cheap checks): ad blocker verdict logic, the EasyList rule, switches, the local server, unpacking, the whole flow against a fake `chrome.exe`, and that the generated workflow keeps the job non-blocking.

---

## 4. UI screenshots and the Chromium leftover scan (every finished build, or on demand)

`scripts/ui_shots.py`, run by the `ui-shots` job of `.github/workflows/build-x64.yml` after `complete`, on `windows-2022`. It unzips `orbverse_*_portable_x64.zip` from `orbverse-x64`, sets the screen to 1920x1080 (`Set-DisplayResolution`), hides the taskbar and starts `chrome.exe` with fresh temporary profiles, `--window-position=0,0 --window-size=1920,1080` and `--remote-debugging-port=0`. It drives the real UI with keyboard and mouse input (`SendInput` through ctypes; pywinauto, if installed, for focus and to find tabs, toolbar buttons and menu rows through UI Automation), uses the DevTools protocol (a small stdlib WebSocket client; port from the profile's `DevToolsActivePort`) to navigate pages, run the "+" menu of the new tab page and read page text, and captures the screen area of the browser window (Pillow `ImageGrab`, else `mss`), so the toolbar, omnibox dropdown, menus, bubbles and the page are all in the picture. Not headless, no chromedriver, no `--enable-automation` infobar. It never passes the switches the smoke test forbids.

**It never blocks a build or a release.** `release` depends on `complete` only, the job and its steps are `continue-on-error`, the script exits 0. A failure is logged in `results.json`, the contact sheet and the run summary, and the next item runs. A time budget (`--budget-min`, 23 in the job) skips what is left once the run gets long; skipped items are counted in the summary.

**Two kinds of item.**

* **States** (native surfaces and interactive states; own profile and browser each): the new tab page (plain, with the Winter picture background through `orbverse.ntp.background`, the "+" menu open and each of its four modes), the omnibox (focused, typing, typing `chrome://set`, an action suggestion), example.com, the app menu and its More, Bookmarks, History and Workspaces submenus, page, link, image and tab context menus, the tab group editor, tab hover card, find bar, bookmark star bubble (Ctrl+D), zoom bubble (Ctrl+=), page info, downloads bubble, profile and extensions menus, the media panel (a local tone playing), permission prompts (location, notifications, camera with a fake device), a blocked pop-up, the password save prompt (a local sign-in form), command bar, split view, tabs on the side (More > Tabs on the side), reading mode, screenshot bar, tab search, the reading list side panel, print preview, task manager (whole screen) and the first-run welcome.
* **Pages** (in batches of up to 30 per browser, navigated one after the other): every chrome:// page a user can reach on Windows: Settings and its sections (`SETTINGS_SECTIONS`, Settings search `?search=password`, About), the open-source licences (`chrome://credits`), version, history, downloads, bookmarks, extensions, password manager, flags, management, sandbox, apps, the welcome pages, the Orbverse pages (adblock, adblock rules, adblock-internals, workspaces, profiles, speed-report, pages), chrome-urls, dino, error pages (an `.invalid` host and a refused `127.0.0.1` port), interstitials (`chrome://interstitials/ssl`, clock, captive portal, HTTPS-First, insecure form, dangerous site), the PDF viewer (a local PDF), and then the rest of the chrome://chrome-urls list of 159 (`INTERNAL_HOSTS`; `internal_only_uis_enabled` is set in the profile's Local State so they render). The test lists the hosts not shot as a page and why (top-chrome bubbles are states, `print` is print preview...).

Run order: user pages (dark, light), states (dark, then the light pass of the WebUI states), internal pages (dark, light), so the budget cuts the least important ones.

**Themes.** WebUI pages and WebUI states (new tab page, tab search, print preview, reading list, welcome) dark and light; native surfaces dark only. `dark`: Windows app mode dark (registry `AppsUseLightTheme=0`), `--force-dark-mode`, and `browser.theme.color_scheme2 = 2` in the profile's `Preferences`. `light`: app mode light and `color_scheme2 = 1`. `--themes dark` takes only the dark pass.

**Chromium leftovers.** After each screenshot the page's text is read through DevTools: every text node, through open shadow roots, plus `aria-label`, `aria-description`, `title`, `placeholder` and `alt` (for states, the WebUI targets in `scan_targets`, e.g. `chrome://print`), the document and window titles and, for states, the UI Automation names of the browser's windows (menus, bubbles, toolbar). It is searched, ignoring case, for `chromium` and `google chrome`; the body of `chrome://credits` is exempt from `chromium` (the licence notices must keep it). Hits go into `summary.md` ("Chromium leftovers": page, where, term, count, themes, example), `leftovers.json`, the contact sheet and the log (`[ui-shots] LEFTOVER ...`, and `ORBSHOT-TEXT leftover ...` lines from `shots_to_log.py`). The full text of each page is kept in `text/<theme>/<name>.txt`.

**Styling flags.** The same pass records the computed `font-family` and colours of up to 2500 elements per page: pages whose font is not Geist, or that use a Google blue (`#1a73e8`, `#8ab4f8`, `#0b57d0`, `#a8c7fa` and the other Material blues, within a small distance), are listed under "Styling flags" with their main accent colour (most used saturated colour).

Local pages come from a server the script runs on `127.0.0.1` (article, link, image, permission and pop-up pages, sign-in form, tone, PDF, a download). Steps that could not be done as planned (title never appeared, UIA element not found, DevTools not reachable so the address bar was used) are listed as notes under the picture.

**Output.** Artifact `orbverse-ui-shots` (14 days): `dark/NNN-<name>.png`, `light/NNN-<name>.png`, `text/<theme>/<name>.txt`, `index.html` (contact sheet), `results.json`, `leftovers.json`, `summary.md`.

**Pictures in the job log** (`scripts/shots_to_log.py`, for reviewers who cannot reach the artifact host). Each picture is a 1280 px wide JPEG written as `ORBSHOT-INFO <name> bytes=<n> b64=<m> sha256=<hex>`, `ORBSHOT-BEGIN <name>`, the base64 in ASCII lines of exactly 1000 characters (the last one shorter), and `ORBSHOT-END <name>`. GitHub's raw log download adds a timestamp before every line and a byte order mark (U+FEFF) at the start of each stored log block; a decoder that keeps the mark gets "Incorrect padding" for the pictures that span a block start (8 of 347 in run 53213564177). Decode with the script, which strips timestamps, byte order marks, zero-width characters and anything that is not base64, and checks the length and SHA-256 of each picture (logs without `ORBSHOT-INFO` lines still decode):

```
python3 scripts/shots_to_log.py --decode job.log ui-shots-decoded
```

It writes `ui-shots-decoded/<theme>/NNN-<name>.jpg`, prints each picture that fails its check and exits 1 if any did.

**Run only this job** against an existing build: dispatch build-x64 with `ui_shots_from_run=<run id>` (docs/BUILD.md, "How to trigger a build"). The relay does not run; the artifact of that run is used.

**Run it yourself** on Windows (the window must stay in front; do not touch mouse or keyboard while it runs):

```bat
pip install pywinauto pillow mss
python scripts\ui_shots.py --artifact-dir path\to\orbverse-x64 --out ui-shots
python scripts\ui_shots.py --exe path\to\chrome.exe --themes dark --only find-bar,app-menu-more,version
```

It changes the Windows app colour mode while it runs and restores it at the end.

**Offline checks** (`scripts/test_ui_shots.py`, in the cheap checks): every required state and page is there once with valid steps and the documented shortcuts; every chrome://chrome-urls host of 159 is a page or listed with a reason; the run order and themes; key chords, the command line (dark/light, first run, DevTools port, no forbidden switches), the profile preferences and Local State; the local pages, generated PNG, WAV and PDF (valid xref); the WebSocket framing and the DevTools client against a local server (ping, events, fragments); target choice; the leftover scan (terms, case, the credits exemption, snippets), colour parsing, Google-blue and font checks; the step runner and page batches against a fake desktop and DevTools (UIA and keyboard fallbacks, address-bar fallback, relaunch after a dead browser, giving up after repeated launch failures); that a failing item does not stop the others; the time budget; the contact sheet, summary, `leftovers.json` and the `ORBSHOT-TEXT leftover` lines; and the `ui-shots` job wiring (non-blocking, dispatch-only mode, own concurrency group).

---

## 5. Tab archive

Spec: `docs/TAB-ARCHIVE.md`. Cheap check: `scripts/test_tab_archive.py` (series order, hunk context from earlier patches, command id, strings and approved words, prefs agree between C++ and Settings, build files). C++ unit tests (not built in CI): `//chrome/browser/orbverse/tab_archive:unit_tests` (rules, file format, day buckets, search). Manual checklist: "Manual test" in `docs/TAB-ARCHIVE.md`.
