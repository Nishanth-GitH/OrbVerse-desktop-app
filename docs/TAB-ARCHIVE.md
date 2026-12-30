# Tab archive

Owner-approved feature (2026-12-30), inspired by the "Idle tabs are archived" idea in Perplexity Comet. Only the idea is reused: the art, words and code are Orbverse's own.

Tabs that have not been used for a while close by themselves and move to an archive. One click on the archive button at the start of the tab strip shows them again, grouped by day, and one click reopens a tab where it was.

**Status:** implemented as patches and src-overlay code; not compiled yet (the next CI build is the compile check, see "Compile risks").

## Behaviour

### Rules

A check looks at every tab of a window. A tab moves to the archive when all of these hold:

- it has not been the active tab for at least the time picked in Settings (12 hours, 1 day (default), 3 days, 1 week; "Never" turns the feature off). The time is `tabs::TabInterface::GetLastActiveTime()`. A tab that came into the window after the window's first check (workspace switch, tab dragged in from another window, a reopened tab) counts as used when it arrived, so opening a workspace that was closed for a week does not send its tabs straight to the archive;
- it is not the active tab, and not visible (both sides of a split view stay);
- it is not pinned;
- it is not in a tab group, unless "Include tabs in groups" is on (off by default);
- it is not loading (this also covers a page that is starting a download);
- closing it would not stop or lose anything. Orbverse asks Chromium's Memory Saver rules (`DiscardEligibilityPolicy::CanDiscardWithCustomRecentVisibilityWindow`, the same "cannot discard" reasons Memory Saver uses) and keeps the tab for any of: playing or recently played sound, picture in picture, camera, microphone, screen or window capture, tab mirroring, Bluetooth or USB device connected, DevTools open, the site is on Memory Saver's "Always keep these sites active" list, an extension keeps the tab, typed form input or other unsaved edits, background activity, web app windows. On top of that: `WebContents::IsBeingCaptured()`, `IsCurrentlyAudible()`, `HasPictureInPictureVideo()` and a beforeunload handler (`NeedToFireBeforeUnload()`, a page that would ask "Leave site?") keep a tab even when the performance manager is not available. Reasons that are only about discarding (already discarded, a PDF, notifications allowed) do not keep a tab: a sleeping tab is archived like any other;
- the window is a normal window of a regular profile. **Private (Incognito) windows and Guest never archive**: they have no archive service at all.

What happens to a tab that matches depends on its address:

| Address | Result |
|---|---|
| `http(s)`, `file`, `chrome://` pages (Settings, History...), extension pages | Closed and added to the archive |
| New tab page (`chrome://newtab`, the WebUI new tab page), `about:blank`, empty | Closed, **not** archived (nothing to come back to) |
| Anything else (`data:`, `blob:`, `view-source:`...) | Left alone |

Archived tabs are closed without "Recently closed" entries (the archive is where they went). The active tab always stays, so a window never ends up empty. At most 50 tabs move per check.

The rules are pure functions in `src-overlay/chrome/browser/orbverse/tab_archive/tab_archive_policy.{h,cc}` (`Decide()`, `ClassifyUrl()`), unit tested in `tab_archive_policy_unittest.cc`.

### When checks run

30 seconds after a window opens, then every 10 minutes, and when the window becomes active (at most once a minute). A check reads a few fields per tab and asks the performance manager only about tabs that are already idle long enough; it does no page work. No check runs while the window switches workspaces.

### Workspaces

Every archived tab remembers the workspace it was in (`WorkspaceWindowController::bound_id()`, or "" for a window that is not saved to a workspace). The button and the panel of a window show only the archive of the window's workspace; switching the window to another workspace switches the archive with it. Reopening puts the tab into the current window.

### Reopening

Clicking a row (or Enter on the highlighted row) opens the tab at the end of the strip, makes it active, removes it from the archive and closes the panel. A tab that was in a group goes back into the window's group with the same name and colour, or into a new group like it. The reopened tab starts at the archived address (the back/forward list is not kept). "Reopen all" opens every tab of this workspace's archive, oldest first, so the newest ends up active.

## Design

Orbverse style per `docs/DESIGN.md`: monochrome tokens (`pop`, `sel`, `ink`, `dim`) through the Material system colour ids the Orbverse mixer maps, Lucide icons at stroke 1.5, 13 px text, 18 px card corners. The only colour is the archive dot, in the Orbverse ring blue `#0E7AFF`. Pictures: `design/pictures-new/TabArchive*.png` (Button, Teaching, Panel, PanelLight, Search, Empty, Vertical, VerticalPanel, Settings), rendered from an HTML mock of these specs with Playwright; they are not screenshots of a build.

### Button

- Horizontal tabs: the first item of the tab strip, left of the first tab; 32 × 32, fully round, 4 px from the top like the tab pills and 4 px gaps.
- Vertical tabs: in the strip header, right of the collapse button when the strip is expanded, under it when collapsed.
- Lucide `archive` 16 px in `dim` (`ink` on hover), `sel` circle on hover and press, keyboard focus ring.
- A 6 px `#0E7AFF` dot at the icon's top-right corner while something was archived since the panel was last opened in this workspace. It fades in and out over 150 ms; no fade under reduced motion (`gfx::Animation::ShouldRenderRichAnimation()`).
- Hidden while the window's archive is empty.
- Tooltip "Archived tabs"; accessible name "Tab archive" or "Tab archive, new tabs archived".

### Teaching card

The first time tabs are archived (and the window is active), a card opens under the button: Lucide `archive` 18 px, title "Idle tabs are archived" (13 px, weight 500), an x, and the body "Tabs you haven't used for a while move here. Reopen them anytime." in `dim`. Prompt-card shape: `pop`, radius 18, padding 18, 320 wide, the bubble shadow without an outline. It never takes focus (the page keeps the keyboard) and stays until the x, the button or the panel closes it. Shown once per profile (`orbverse.tab_archive.teaching_shown`).

### Panel

A bubble under the button (under the menu button while the archive is empty and the button is hidden): `pop` card, radius 18, padding 8, 360 wide.

- Search field: 34 high, fully round, `sel`, Lucide `search` 16 px, placeholder "Search archived tabs". Every word must appear in the title or address.
- List: sections "Today", "Yesterday", "Earlier" (12 px, weight 500, `dim`), by the local day the tab was archived. Rows 36 high, radius 10: favicon 16 (stored with the entry; Lucide `globe` when there is none), title in `ink`, the site (no `www.`) in `dim`, and the time on the right in `dim` (time of day for Today and Yesterday, short date for Earlier). The list scrolls after 420 px.
- One highlight at a time: hover or Up/Down moves it; the highlighted row gets the `sel` fill and shows an x (14 px) in place of the time that removes the entry.
- Footer: "12 tabs" in `dim` on the left, "Clear archive" (tonal pill) and "Reopen all" (main pill, `ink` on `base`) on the right, 32 high.
- Empty: "No archived tabs. Tabs you haven't used for a while move here."; no matches: "No matches".
- Opening the panel clears the dot.

Keyboard: the search field keeps focus; Up/Down move the highlight (wrapping), Enter reopens, Delete removes the highlighted entry (when the caret is at the end of the text), Esc clears the text and then closes, Tab reaches the footer buttons. Screen readers: the list is a listbox, rows are options named "Title, site, archived 3:42 PM", the field points at the highlighted option (active descendant), the result count is announced after typing and "Removed from archive" after a removal.

Show and hide motion comes from ui/0007 and ui/0010 (150 ms fade and 6 px slide for every bubble, none under reduced motion). Closing a tab into the archive uses the tab strip's own close animation, which follows the Windows animation setting.

## Settings

Settings > Performance, under Memory saver:

| Row | Pref | Default |
|---|---|---|
| "Archive idle tabs": 12 hours / 1 day / 3 days / 1 week / Never, as one row of 28 px pills ("How soon" style) | `orbverse.tab_archive.idle_hours` (int, hours; 0 = Never; any other value counts as 24) | 24 |
| "Include tabs in groups" switch (hidden while Never) | `orbverse.tab_archive.include_groups` (bool) | off |

Both are profile prefs, registered by `TabArchiveServiceFactory::RegisterProfilePrefs` without the syncable flag (never synced), and allowlisted for `settingsPrivate`.

## Commands

- `IDC_ORB_TAB_ARCHIVE` (55700; 55700-55719 reserved for the archive): "Open tab archive". Toggles the panel. Enabled in normal windows of regular profiles. It has no ActionItem, so under Chromium 159's `CommandActionUpdater` it runs through `OrbverseCommandUpdater` (fixes/0004) like every `IDC_ORB_*` command.
- App menu: "Tab archive" with the Lucide `archive` icon, right under History (regular profiles only).
- Command bar: "Open tab archive" (keywords: archived, idle, closed, tabs, restore, reopen).

## Storage and privacy

- Per profile, local only: `<profile>/Orbverse/tab_archive.json`, written atomically (`ImportantFileWriter`) on a background sequence. Format: `{"version": 1, "tabs": [{"id", "url", "title", "favicon" (base64 PNG, at most 8 KB), "last_active", "archived", "workspace", "group_title", "group_color"}], "seen": {"<workspace id>": time}}`. A damaged file is renamed `tab_archive.json.bad`, a file from a newer Orbverse `tab_archive.json.newer`; the archive then starts empty.
- At most 500 entries per profile (all workspaces together); the oldest go first.
- Never synced, never uploaded, no telemetry or metrics.
- **Delete browsing data > Browsing history** clears it: the service observes `history::HistoryService` deletions. "All time" empties the archive; a time range removes entries used or archived inside it; deleting single pages from History removes entries with those addresses. History expiry (90 days) does not touch it. Deletions are written to disk at once.
- "Clear archive" in the panel empties the archive of the window's workspace and writes the file at once.

## Code

| Path | What |
|---|---|
| `src-overlay/chrome/browser/orbverse/tab_archive/` | `tab_archive_entry` (model, JSON, day buckets, search), `tab_archive_policy` (rules), `tab_archive_prefs`, `tab_archive_store` (file), `tab_archive_service` (+ factory; history deletions), `tab_archive_window_controller` (checks, close, reopen), `tab_archive_commands.h` (command id, panel entry points), unit tests |
| `src-overlay/chrome/browser/ui/views/orbverse/tab_archive/` | `tab_archive_button`, `tab_archive_panel_view`, `tab_archive_row_view`, `tab_archive_bubbles.cc` (panel and teaching card, `ShowTabArchivePanel()`), `tab_archive_view_hooks.h` (`CreateTabArchiveButton()`, dependency-free header for the tab strip views), `tab_archive_style.h` |
| `src-overlay/chrome/app/orbverse_tab_archive_strings.grdp` | Strings |
| `src-overlay/components/vector_icons/orbverse/orbverse_archive.icon` | Lucide `archive` |
| `patches/orbverse/archive/0001-ids-strings-icon.patch` | Command id, grdp include (+ .gritdeps), icon in `components/vector_icons` |
| `patches/orbverse/archive/0002-build-service-window.patch` | Link the targets, build the factory, `BrowserWindowFeatures` owns the window controller, unit tests |
| `patches/orbverse/archive/0003-command-and-menu.patch` | `BrowserCommandController`, app menu row |
| `patches/orbverse/archive/0004-tab-strip-button.patch` | Button in `HorizontalTabStripRegionView{Old,New}` and `VerticalTabStripTopContainer` |
| `patches/orbverse/archive/0005-performance-settings.patch` | Settings rows, strings, `settingsPrivate` allowlist |
| `scripts/test_tab_archive.py` | Offline checks: series order, context from earlier patches, ids, strings, prefs, build files |

The archive patches are the last block of `patches/series` and only add hunks after lines that earlier patches (workspaces/*, extras/0041, branding2/0001, fixes/0001, ui/0004, ui/0009, speed/0009) added. `python3 scripts/check_patches.py` applies the whole series on the pinned sources.

## Compile risks

Every Chromium API used was checked against the 159.0.8154.112 sources. Points to watch in the first build:

- `DiscardEligibilityPolicy` from UI code: `PerformanceManager::IsAvailable()`, `GetPrimaryPageNodeForWebContents()`, `DiscardEligibilityPolicy::GetFromGraph()`; `//chrome/browser/performance_manager` is a header target whose implementation is in `//chrome/browser`.
- Two `CheckedObserver` bases in `TabArchiveButton` (archive and workspace observers).
- `HorizontalTabStripRegionViewNew` is only used with `tabs::kTabStripUnification` (off by default); its hunks are untested at runtime.
- The vertical header layout gives the button no size (rather than hiding it) while the strip is too narrow during the collapse animation.

## Manual test

1. Settings > Performance: "Archive idle tabs" shows five pills, "1 day" picked; pick "Never": the groups switch hides.
2. For a quick test set `orbverse.tab_archive.idle_hours` to 12 and give tabs an old last-active time (restore a session from a day ago), or wait. Within 10 minutes (or on switching back to the window) idle tabs close; the archive button appears at the start of the strip with a blue dot; the teaching card opens once.
3. A tab playing a video, a pinned tab, a tab with a half-filled form, a tab in a group (switch off) and a private window's tabs stay.
4. Open the panel: rows under Today; the dot disappears; type to filter; Up/Down/Enter/Delete/Esc; hover shows the x.
5. Reopen a grouped tab: it goes back into its group. "Reopen all" and "Clear archive" work and the button hides when the archive is empty.
6. Switch workspaces: each shows its own archive.
7. Delete browsing data > Browsing history (All time): the archive empties.
8. Vertical tabs (Menu > More > Tabs on the side): the button is next to the collapse button; collapsed, under it.
9. Windows "Show animations" off: the dot appears without a fade.
