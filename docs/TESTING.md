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

## 4. UI screenshots (every finished build, or on demand)

`scripts/ui_shots.py`, run by the `ui-shots` job of `.github/workflows/build-x64.yml` after `complete`, on `windows-2022`. It unzips `orbverse_*_portable_x64.zip` from `orbverse-x64`, sets the screen to 1920x1080 (`Set-DisplayResolution`), hides the taskbar, and for every state and theme starts `chrome.exe` with a fresh temporary profile, `--window-position=0,0 --window-size=1920,1080` and the URLs of that state. It drives the real UI with keyboard and mouse input (`SendInput` through ctypes; pywinauto, if installed, for focus and to find tabs and the "More" menu row through UI Automation) and captures the screen area of the browser window (Pillow `ImageGrab`, else `mss`), so the toolbar, omnibox dropdown, menus, bubbles and the page are all in the picture. Not headless, no chromedriver, no `--enable-automation` infobar. It never passes the switches the smoke test forbids.

**It never blocks a build or a release.** `release` depends on `complete` only, the job and its steps are `continue-on-error`, the script exits 0. Each state has its own profile and browser process: a failure is logged in `results.json`, the contact sheet and the run summary, and the next state runs.

**Themes.** `dark`: Windows app mode dark (registry `AppsUseLightTheme=0`), `--force-dark-mode`, and `browser.theme.color_scheme2 = 2` in the profile's `Preferences`. `light`: app mode light and `color_scheme2 = 1`. `--themes dark` takes only the dark pass.

| # | State | How |
|---|---|---|
| 01 | `new-tab` | start without a URL (new tab page) |
| 02 | `omnibox-focused` | new tab page, Ctrl+L, Delete |
| 03 | `omnibox-typing` | new tab page, Ctrl+L, type `hello` (dropdown) |
| 04 | `site-loaded` | `https://example.com` (centred address bar, lock, shield); needs network |
| 05 | `app-menu` | example.com, Alt+F |
| 06 | `app-menu-more` | Alt+F, then the "More" row (UIA; else Up, Up, Up, Right: More is above Settings and Exit) |
| 07 | `find-bar` | local article page, Ctrl+F, type `orbverse` |
| 08-10 | `settings`, `settings-appearance`, `settings-privacy` | `chrome://settings/`, `/appearance`, `/privacy` |
| 11 | `welcome-first-run` | fresh profile WITHOUT `--no-first-run`: the first-run tab |
| 12-16 | `welcome-import` … `welcome-done` | `chrome://welcome/import`, `/look`, `/privacy`, `/default`, `/done` |
| 17 | `command-bar` | example.com, Ctrl+K, type `split` |
| 18 | `split-view` | example.com, Alt+Shift+N |
| 19 | `reading-mode` | local article page, F9 |
| 20 | `screenshot-bar` | example.com, Ctrl+Shift+S |
| 21 | `tab-hover` | two tabs, mouse over the first (UIA tab rect; else a tab-strip guess, noted) |
| 22 | `link-context-menu` | local page that is one big link, right click in the page |
| 23 | `downloads-bubble` | local page, then a URL served as an attachment (download starts, bubble opens) |

Local pages come from a server the script runs on `127.0.0.1`. Steps that could not be done as planned (title never appeared, UIA not available, window not in the foreground) are listed as notes under the picture.

**Output.** Artifact `orbverse-ui-shots` (14 days): `dark/NN-<state>.png`, `light/NN-<state>.png`, `index.html` (contact sheet), `results.json`, `summary.md`.

**Run only this job** against an existing build: dispatch build-x64 with `ui_shots_from_run=<run id>` (docs/BUILD.md, "How to trigger a build"). The relay does not run; the artifact of that run is used.

**Run it yourself** on Windows (the window must stay in front; do not touch mouse or keyboard while it runs):

```bat
pip install pywinauto pillow mss
python scripts\ui_shots.py --artifact-dir path\to\orbverse-x64 --out ui-shots
python scripts\ui_shots.py --exe path\to\chrome.exe --themes dark --only find-bar,app-menu-more
```

It changes the Windows app colour mode while it runs and restores it at the end.

**Offline checks** (`scripts/test_ui_shots.py`, in the cheap checks): the state list covers every state above with valid steps and the documented shortcuts, key chords, the command line (dark/light, first run, no forbidden switches), the profile preferences, the local pages and the download, the step runner against a fake desktop (UIA and keyboard fallback for the More row), that a failing state does not stop the others, the contact sheet and summary, and the `ui-shots` job wiring (non-blocking, dispatch-only mode, own concurrency group).
