# Orbverse — Workspaces and local Profiles: implementation plan

> Status: plan, v1 (2026-12-27). Nothing here is built. This document is the detailed plan that `docs/PLAN.md` §6.5 / D7 / M2 point to, and it supersedes §6.5 where they differ.
> Base: ungoogled-chromium `159.0.8154.112-1` on Chromium `159.0.8154.112`, Windows x64, built only in GitHub Actions.
> Notation: **[V]** = checked against the real Chromium 159.0.8154.112 source (file fetched from the `chromium/chromium` mirror at that tag, or path present in the tag's tree listing) or against the pinned ungoogled patch set. **[U]** = unverified; check it in the patch that first touches it.
> Design inputs (treated as data): `design/pictures-new/Workspaces.png`, `WorkspaceSwitch.png`, `WorkspaceNew.png`, `ProfilePicker.png`, `ProfileSwitch.png`, `Profiles.png`; `design/pictures/Menu.png`, `SavedGroups.png`, `GroupEdit.png`; copy text from `design/source/src/extra.js` and `boards-new.mjs`; tokens from `docs/DESIGN.md`.

---

## Contents

1. Summary and decisions
2. What the design asks for
3. Workspace model: options compared, recommendation
4. Architecture and data model
5. Chromium files and classes (workspaces)
6. Switching algorithm, lazy loading, session restore
7. `orbverse://workspaces` WebUI page
8. App-menu submenu, create/rename card, keyboard shortcuts
9. Export / import: file format, versioning, validation
10. Migration and edge cases
11. Local profiles
12. Animations (D5)
13. Accessibility
14. Prerequisite: tooling for new files
15. Patch breakdown (ordered, effort, risk)
16. Test plan
17. Risks
18. Unverified items checklist
19. Open questions for the owner

---

## 1. Summary and decisions

| # | Decision |
|---|---|
| W-1 | **A workspace is a named, saved set of tabs owned by Orbverse's own `WorkspaceService`** (per profile), not a saved tab group. It keeps tab order, pinned tabs, tab groups (title/colour/collapsed), the active tab, per-tab back/forward history including form state (Chromium `PageState`), a name, a colour and a few per-workspace settings. |
| W-2 | **Isolation is honest:** all workspaces in a profile share cookies, logins, history, passwords and extensions. The page says so (copy from the design). For separation the user uses another local **profile**. |
| W-3 | **One window shows one workspace.** A workspace is open in at most one window at a time. Windows can also be "unsaved" (not bound to a workspace). |
| W-4 | **Switching in place**: snapshot the current window's tabs into workspace A, insert B's tabs as *unloaded* restored tabs (only B's active tab loads), then close A's tabs without adding them to "Recently closed". Order chosen so the window never becomes empty (ungoogled's close-window-with-last-tab flag and Chromium's empty-strip close both stay harmless). |
| W-5 | **Storage**: one JSON file per profile, `<profile dir>/Orbverse/workspaces.json`, written atomically with `base::ImportantFileWriter` on a background sequence. Small settings live in profile prefs. The workspace bound to each window is stored in Chromium's own session file as window *extra data* (`SessionService::AddWindowExtraData`, already used by vertical tabs) [V]. |
| W-6 | **UI** per design and D7: an app-menu "Workspaces" submenu, a "New workspace" prompt card anchored under the menu button, and an `orbverse://workspaces` page (served as `chrome://workspaces`; the `orbverse://` alias is a separate, planned patch). No side panel. |
| W-7 | **Export/import** is a versioned, portable JSON file (`"format": "orbverse.workspaces", "version": 1`) chosen with the native file dialog. Exports contain URLs, titles, pinned/group structure — never page state or form data. |
| P-1 | **Profiles**: keep Chromium's local profile system (ungoogled already disables Google sign-in). Force the picker into local-only mode, restyle it, make the app-menu "Profiles" submenu match `ProfileSwitch.png`, and add an `orbverse://profiles` page. No accounts, no sync. |
| Count | **15 Chromium changes** (11 workspaces, 4 profiles; 13 `.patch` files + 2 changes only to new files in `src/`) + **1 repo tooling change** (new-file support), all in M2. |

---

## 2. What the design asks for

| Picture | Surface | Behaviour to implement |
|---|---|---|
| `WorkspaceSwitch.png` | App-menu submenu, 288 wide | Title "Workspaces"; two-line rows (icon `layers`, name, "N tabs"); check on the current one; then "New workspace" (`plus`) and "Manage workspaces" (`settings`). |
| `WorkspaceNew.png` | Prompt card under the menu button | Title "New workspace"; text "Starts with a new tab. Your other tabs stay in Home." (current workspace name substituted); one focused field; Cancel / **Create**. |
| `Workspaces.png` | `orbverse://workspaces` page | Header actions "New workspace", "Import", "Export". Rows: name, "5 tabs, open in this window" / "8 tabs, 1 group" / "3 tabs"; trailing action "Current" (label) or "Open" (button); `x` delete. Toggles "Load tabs only when you open them" (sub: "Switching stays quick with many tabs"), "Ask before closing a workspace". Footnote: "A workspace is a named set of tabs. Sign-ins and cookies are shared with the rest of this profile. For a separate set, use another profile." |
| `ProfilePicker.png` | Picker window, 400 wide card | "Who's browsing?" / "Each profile keeps its own history, passwords and extensions."; avatar rows with "Last used today"; "Add profile"; "Private window"; toggle "Show this when Orbverse starts". |
| `ProfileSwitch.png` | App-menu submenu | Title "Profiles"; rows "Personal — This window" (checked), "Work — Opens in a new window"; "Add profile", "Private window", "Manage profiles". Row shown in the app menu only when there is more than one profile (DESIGN.md §5). |
| `Profiles.png` | `orbverse://profiles` page | "Add profile"; rows with "Current"/"Open" and `x`; toggle "Show the profile picker when Orbverse starts"; footnote "Profiles stay on this device. There's no account and nothing syncs." |
| `SavedGroups.png`, `GroupEdit.png`, `Groups.png` | Tab groups, saved groups | Unchanged by this plan. Workspaces must keep groups inside a workspace ("8 tabs, 1 group"). Saved tab groups keep working independently. |
| `Menu.png` | App menu | Workspaces/Profiles rows are added per DESIGN.md §5 ("Workspaces" and "Profiles" rows). Placement: §8.1. |

Interpretations (flagged for the owner in §19):
- "Ask before closing a workspace" = confirm before **deleting** a workspace (closing its window never deletes it).
- The `x` on the "Current" row is allowed: it deletes the workspace and switches the window to another one (§10).

---

## 3. Workspace model: options compared, recommendation

| Option | How it works | Keeps pinned tabs | Keeps groups inside a workspace | Form/back-forward state | Memory with many workspaces | Rebase risk | Effort |
|---|---|---|---|---|---|---|---|
| **A. Saved tab groups** (`TabGroupSyncService`, local-only) | Workspace = one saved group; switch = close group / `OpenTabGroup` | **No** (pinned tabs can't be grouped) | **No** (no nested groups) | URL only | Low | High: sync-coupled code that changes every release; collaboration/shared-group code paths | M |
| **B. Own `WorkspaceService`, per-window snapshots** (recommended) | Snapshot a window's tabs to JSON; switch = restore other set as unloaded tabs | Yes | Yes | Yes (serialized navigations incl. `PageState`) | Low (inactive workspaces are data on disk) | Low: new files + small hooks in stable APIs (`TabStripModel`, `chrome::AddRestoredTab`, session extra data) | L |
| C. One hidden window per workspace | Switch = hide/show windows | Yes | Yes | Full, incl. JS state | **High**: every workspace keeps renderers alive; Windows taskbar/Alt-Tab oddities; session restore reopens all | Medium (window management) | M |
| D. One profile per workspace | Switch = open other profile's window | Yes | Yes | Yes | Very high (separate profile = separate services, extensions, processes) | Low | S (UI only) |
| E. In-memory tab parking (detach `tabs::TabModel` objects and keep them off-strip) | Switch = detach all tabs, re-insert other set | Yes | Yes | Full, instant | High unless combined with discarding | **Very high**: tab features assume a tab is in a strip; lifetime bugs | XL |

**Recommendation: B.** It is the only option that meets the stated requirements (own tabs, order, pinned tabs, groups, saved state, restore) with low memory and low rebase cost. Option A was PLAN's "cheaper v1"; it is rejected because it cannot hold pinned tabs or the groups the design shows inside a workspace, and it ties Orbverse to sync-era code. Option D is offered as guidance in the UI copy ("For a separate set, use another profile"), not as a mode. Option E is a possible v2 optimisation ("keep the last workspace warm"), not v1.

---

## 4. Architecture and data model

### 4.1 Components

```
Profile (regular only)
 └─ WorkspaceService (KeyedService)         chrome/browser/orbverse/workspaces/
     ├─ WorkspaceStore      — loads/saves <profile>/Orbverse/workspaces.json (ImportantFileWriter)
     ├─ std::vector<Workspace>               — in-memory model, ordered as shown in UI
     ├─ observers (WorkspaceServiceObserver) — menu, WebUI page
     └─ codec / validator  (workspace_json.{h,cc}) — internal format + export format
Browser window (TYPE_NORMAL, regular profile)
 └─ WorkspaceWindowController (BrowserWindowFeatures member, UnownedUserData lookup)
     ├─ bound workspace id (or none = "unsaved window")
     ├─ TabStripModelObserver → debounced snapshot into the service (2 s)
     ├─ Switch / NewWorkspace / BindToNew / Unbind
     └─ writes window extra data "orbverse_workspace_id" to SessionService
Views
 ├─ WorkspacesSubMenuModel (app_menu_model.cc)
 ├─ WorkspaceNameBubbleView (create / rename card)
 └─ switch animation helper (tab strip region fade/glide)
WebUI chrome://workspaces  (shown as orbverse://workspaces)
 ├─ WorkspacesUI (MojoWebUIController) + WorkspacesPageHandler (mojo)
 └─ resources: Lit + cr_elements page
```

### 4.2 In-memory model (C++)

```cpp
// chrome/browser/orbverse/workspaces/workspace.h
namespace orbverse::workspaces {

inline constexpr size_t kMaxNameLength = 64;
inline constexpr size_t kMaxWorkspaces = 100;
inline constexpr size_t kMaxTabsPerWorkspace = 500;

struct WorkspaceGroup {
  std::string local_key;                       // "g0", "g1"… stable inside one workspace
  std::u16string title;
  tab_groups::TabGroupColorId color = tab_groups::TabGroupColorId::kGrey;
  bool collapsed = false;
};

struct WorkspaceTab {
  // Serialized back/forward list; carries encoded PageState (form state,
  // scroll position) exactly like session restore does.
  std::vector<sessions::SerializedNavigationEntry> navigations;
  int current_navigation_index = 0;
  bool pinned = false;
  std::optional<std::string> group_key;        // WorkspaceGroup::local_key
  std::map<std::string, std::string> extra_data;  // reserved
  base::Time last_active;
};

struct WorkspaceSettings {
  enum class LazyLoad { kInherit, kOn, kOff };
  LazyLoad lazy_load = LazyLoad::kInherit;     // overrides the global pref
};

struct Workspace {
  base::Uuid id;
  std::u16string name;
  tab_groups::TabGroupColorId color = tab_groups::TabGroupColorId::kGrey;
  std::vector<WorkspaceTab> tabs;              // strip order; pinned first
  std::vector<WorkspaceGroup> groups;
  int active_tab_index = 0;
  WorkspaceSettings settings;
  base::Time created;
  base::Time modified;
  base::Time last_opened;
};

}  // namespace orbverse::workspaces
```

Notes:
- `tab_groups::TabGroupColorId` gives the nine design hues (grey, blue, red, yellow, green, pink, purple, cyan, orange — DESIGN.md group palette) [V: Chromium's group colour enum is used by `TabGroupVisualData`; exact header `components/tab_groups/tab_group_color.h` U].
- Split tabs (Chromium 159 has split view, `TabStripModel::ListSplits()` [V]) are flattened to two normal tabs in v1; restoring the split is a v2 item.
- Navigation count per tab is capped at `sessions::gMaxPersistNavigationCount` entries each way [V: `components/sessions/core/session_constants.h`], the same cap session restore uses.

### 4.3 Internal file `<profile>/Orbverse/workspaces.json`

Internal format, version 1. Readable JSON so recovery is possible by hand; navigation entries are stored as base64 of `SerializedNavigationEntry::WriteToPickle` [V: method exists] so `PageState` round-trips without inventing a schema for it.

```json
{
  "format": "orbverse.workspaces.store",
  "version": 1,
  "order": ["3f6c…", "a1b2…"],
  "pending_switch": null,
  "workspaces": {
    "3f6c…": {
      "name": "Home",
      "color": "grey",
      "created": "13383000000000000",
      "modified": "13383000500000000",
      "last_opened": "13383000500000000",
      "active_tab_index": 1,
      "settings": { "lazy_load": "inherit" },
      "groups": [ { "key": "g0", "title": "Trip", "color": "blue", "collapsed": false } ],
      "tabs": [
        { "pinned": true,  "group": null, "nav_index": 0,
          "url": "https://mail.example/", "title": "Mail",
          "navs": "BASE64(pickle…)" },
        { "pinned": false, "group": "g0", "nav_index": 2,
          "url": "https://tidelines.example/harbour-time", "title": "How a harbour keeps time",
          "navs": "BASE64(pickle…)" }
      ]
    }
  }
}
```

- Times use `base::TimeToValue` (int64 microseconds as string) [U: helper name in `base/json/values_util.h`].
- `url` and `title` are duplicated outside `navs` so (a) the menu/page can count and show tabs without unpickling, and (b) if a future Chromium can't read an old pickle, the tab is still restored from `url` (fallback documented in §10).
- `pending_switch` is the crash journal (§10.1).
- Size budget: soft limit 32 MB; above it, `navs` for tabs not opened in 30 days are dropped (URL kept). Writes use `ImportantFileWriter::ScheduleWriteWithBackgroundDataSerializer` [V: method exists in `base/files/important_file_writer.h`] so JSON serialization of big stores does not run on the UI thread.
- Commit interval: `ImportantFileWriter` default (10 s) for routine snapshots; `DoScheduledWrite()` immediately at the start of a switch and on shutdown.

### 4.4 Prefs

| Pref | Scope | Type / default | Used by |
|---|---|---|---|
| `orbverse.workspaces.lazy_load` | profile | bool, `true` | Toggle "Load tabs only when you open them" |
| `orbverse.workspaces.confirm_delete` | profile | bool, `false` (design shows it off) | Toggle "Ask before closing a workspace" |
| `orbverse.workspaces.migrated` | profile | int, `0` | One-time migration (§10.6) |
| `orbverse.workspaces.last_window_workspace` | profile | string (uuid), `""` | Bind the first window when the session is not restored (§6.5) |
| existing `prefs::kBrowserShowProfilePickerOnStartup` | local state | bool [V] | Profiles toggle |

Registered in `chrome/browser/prefs/browser_prefs.cc` → `RegisterProfilePrefs()` via `orbverse::workspaces::RegisterProfilePrefs(registry)` [V: function and file exist; ungoogled edits other lines of this file].

### 4.5 Window ↔ workspace binding in the session file

- Key: `"orbverse_workspace_id"` → lowercase UUID.
- Written with `SessionService::AddWindowExtraData(window_id, key, value)` [V] when the binding changes, and re-emitted on session rebuild by adding three lines to `SessionServiceBase::BuildCommandsForBrowser()` next to the existing `VerticalTabStripStateController::kCollapsedKey` block [V: `session_service_base.cc` ~line 780 uses `sessions::CreateAddWindowExtraDataCommand`].
- Read back in `session_restore.cc` `CreateRestoredBrowser(...)` which already receives `extra_data` and copies keys into `BrowserWindowCreateParams` [V: `vertical_tab_strip_collapsed` precedent]. We add `std::optional<std::string> orbverse_workspace_id;` to `BrowserWindowCreateParams` (`chrome/browser/ui/browser_window/public/create_browser_window.h` [V: struct at line 36]) and `WorkspaceWindowController` reads it during `BrowserWindowFeatures::Init` [U: access to create params from a feature; `BrowserInitState::From(browser)->create_params()` is used in `session_service_base.cc` [V], so it is reachable].

Why not key by `SessionID`: window session ids are not stable across restarts; extra data is restored with the window.

---

## 5. Chromium files and classes (workspaces)

New files (copied into the tree by the tooling in §14; they must not already exist upstream — checked in CI):

| New path | Content |
|---|---|
| `chrome/browser/orbverse/workspaces/BUILD.gn` | `source_set("workspaces")`, `source_set("unit_tests")` |
| `chrome/browser/orbverse/workspaces/workspace.{h,cc}` | model (§4.2) |
| `chrome/browser/orbverse/workspaces/workspace_json.{h,cc}` | internal + export codec, validator |
| `chrome/browser/orbverse/workspaces/workspace_store.{h,cc}` | file I/O, `ImportantFileWriter`, `ImportantFileWriter::BackgroundDataSerializer` |
| `chrome/browser/orbverse/workspaces/workspace_service.{h,cc}` | `KeyedService`, CRUD, observers, undo-delete buffer |
| `chrome/browser/orbverse/workspaces/workspace_service_factory.{h,cc}` | `ProfileKeyedServiceFactory`, `ProfileSelections::BuildForRegularProfile()` [V] (no service for Incognito/Guest) |
| `chrome/browser/orbverse/workspaces/workspace_prefs.{h,cc}` | pref names + `RegisterProfilePrefs` |
| `chrome/browser/orbverse/workspaces/workspace_window_controller.{h,cc}` | per-window controller (§6) |
| `chrome/browser/orbverse/workspaces/workspace_json_unittest.cc`, `workspace_service_unittest.cc` | tests (§16) |
| `chrome/browser/ui/views/orbverse/workspace_name_bubble_view.{h,cc}` | create/rename prompt card |
| `chrome/browser/ui/views/orbverse/workspace_switch_animation.{h,cc}` | tab-strip fade/glide helper |
| `chrome/browser/ui/webui/orbverse/workspaces/{BUILD.gn,workspaces.mojom,workspaces_ui.{h,cc},workspaces_page_handler.{h,cc}}` | WebUI controller + handler |
| `chrome/browser/resources/orbverse/workspaces/{BUILD.gn,workspaces.html,workspaces_app.ts,workspaces_app.html.ts,workspaces_app.css,browser_proxy.ts}` | page frontend |
| `chrome/app/orbverse_strings.grdp` | all Orbverse workspace/profile strings |

Existing files modified (all paths [V] present in 159 unless marked):

| File | Change | Also touched by |
|---|---|---|
| `chrome/app/chrome_command_ids.h` | IDC range 55100–55199 (§8.3) | ungoogled-windows `windows-fix-command-ids.patch` edits `#if` lines near 34050–34081 and 51208+; our block goes after `IDC_ASK_GOOGLE_ABOUT_THIS_PAGE 54035` [V], no overlap |
| `chrome/app/generated_resources.grd` | one `<part file="orbverse_strings.grdp" />` line | — |
| `chrome/browser/prefs/browser_prefs.cc` | register prefs | ungoogled `disable-ai.patch`, `remove-unused-preferences-fields.patch` (different hunks) |
| `chrome/browser/profiles/chrome_browser_main_extra_parts_profiles.cc` | `WorkspaceServiceFactory::GetInstance();` in `EnsureBrowserContextKeyedServiceFactoriesBuilt()` [U: function name] | ungoogled `disable-ai.patch`, `fix-building-without-safebrowsing.patch` |
| `chrome/browser/ui/browser_window/public/browser_window_features.h` + `chrome/browser/ui/browser_window/browser_window_features.cc` [U: .cc path] | own `std::unique_ptr<orbverse::workspaces::WorkspaceWindowController>`; create in `Init()` for normal, regular-profile windows | — |
| `chrome/browser/ui/browser_window/public/create_browser_window.h` | `orbverse_workspace_id` field | — |
| `chrome/browser/sessions/session_service_base.cc` | re-emit extra data in `BuildCommandsForBrowser()` | — |
| `chrome/browser/sessions/session_restore.cc` | copy extra data key into create params in `CreateRestoredBrowser()` | — |
| `chrome/browser/ui/browser_command_controller.cc` | enable + execute workspace commands | — |
| `chrome/browser/ui/accelerator_table.cc` | optional shortcuts (§8.4) | ungoogled `remove-f1-shortcut.patch` (different hunk) |
| `chrome/browser/ui/toolbar/app_menu_model.{h,cc}` | `WorkspacesSubMenuModel`, element id `kWorkspacesMenuItem` | ungoogled `remove-uneeded-ui.patch`, `remove-unused-preferences-fields.patch`; Orbverse menu-order patch (M1, pending) |
| `chrome/common/webui_url_constants.{h,cc}` | `kChromeUIWorkspacesHost = "workspaces"`, `kChromeUIWorkspacesURL`; add to `ChromeURLHosts()` [V: list at line 83] | ungoogled `first-run-page.patch`, `fix-building-without-safebrowsing.patch` (other lines) |
| `chrome/browser/ui/webui/chrome_web_ui_configs.cc` | `map.AddWebUIConfig(std::make_unique<WorkspacesUIConfig>());` | ungoogled `first-run-page.patch`, `disable-ai.patch` |
| `chrome/browser/chrome_browser_interface_binders_webui_parts_desktop.cc` | `RegisterWebUIControllerInterfaceBinder<orbverse::workspaces::mojom::PageHandlerFactory, WorkspacesUI>(map);` [V: same pattern as `downloads::mojom::PageHandlerFactory`] | — |
| `chrome/browser/resources/BUILD.gn` | `"orbverse/workspaces:resources"` in the non-Android `public_deps` list [V: list near line 60] | — |
| `chrome/chrome_paks.gni` | `"$root_gen_dir/chrome/orbverse_workspaces_resources.pak"` next to `downloads_resources.pak` [V: line 252] | — |
| `tools/gritsettings/resource_ids.spec` | new entry before `# END chrome/ WebUI resources section` [V: section exists; last entries 5350, 5370, next section aligns to 100] — use `5430` (workspaces) and `5450` (profiles), size 20 each [U: final numbers; regenerate with `tools/grit/grit/tool/update_resource_ids` on the tarball] | — |
| `chrome/browser/BUILD.gn` | deps `//chrome/browser/orbverse/workspaces`, `//chrome/browser/ui/webui/orbverse/workspaces` [V: precedent deps block for `tab_strip_internals` at lines 2067/4156] | — |
| `chrome/browser/ui/BUILD.gn` | views sources for the bubble + animation | — |
| `chrome/test/BUILD.gn` [U] | add `//chrome/browser/orbverse/workspaces:unit_tests` to `unit_tests` | — |

ungoogled check (cloned `ungoogled-software/ungoogled-chromium` at `159.0.8154.112-1` and `ungoogled-chromium-windows`) [V]: no ungoogled patch touches `session_service*.cc`, `session_restore.cc`, `browser_tabrestore.cc`, `tab_strip_model.h`, saved-tab-group files, `chrome_browser_interface_binders_webui_parts_desktop.cc`, `resource_ids.spec` or `chrome_paks.gni`. Files we share with ungoogled are listed in the table; all overlaps are different hunks, so the risk is context drift, caught by `scripts/check_patches.py`.

---

## 6. Switching algorithm, lazy loading, session restore

### 6.1 Snapshot (window → workspace)

```cpp
// workspace_window_controller.cc (sketch)
Workspace WorkspaceWindowController::Snapshot() const {
  Workspace ws = *service_->Get(*bound_id_);  // keeps id, name, settings
  ws.tabs.clear();
  ws.groups.clear();
  TabStripModel* model = browser_->GetTabStripModel();
  std::map<tab_groups::TabGroupId, std::string> keys;
  for (int i = 0; i < model->count(); ++i) {
    content::WebContents* contents = model->GetWebContentsAt(i);
    content::NavigationController& nav = contents->GetController();
    WorkspaceTab tab;
    const int count = nav.GetEntryCount();
    const int current = nav.GetCurrentEntryIndex();
    const int lo = std::max(0, current - sessions::gMaxPersistNavigationCount);
    const int hi = std::min(count, current + sessions::gMaxPersistNavigationCount + 1);
    for (int j = lo; j < hi; ++j) {
      tab.navigations.push_back(
          sessions::ContentSerializedNavigationBuilder::FromNavigationEntry(
              j, nav.GetEntryAtIndex(j)));
    }
    tab.current_navigation_index = current - lo;
    tab.pinned = model->IsTabPinned(i);
    if (std::optional<tab_groups::TabGroupId> group = model->GetTabGroupForTab(i)) {
      auto [it, inserted] = keys.try_emplace(*group, base::StringPrintf("g%zu", keys.size()));
      if (inserted) {
        const tab_groups::TabGroupVisualData* visual =
            model->group_model()->GetTabGroup(*group)->visual_data();
        ws.groups.push_back({it->second, visual->title(), visual->color(),
                             visual->is_collapsed()});
      }
      tab.group_key = it->second;
    }
    ws.tabs.push_back(std::move(tab));
  }
  ws.active_tab_index = model->active_index();
  ws.modified = base::Time::Now();
  return ws;
}
```

APIs used: `TabStripModel::count/IsTabPinned/GetTabGroupForTab/group_model/active_index` [V], `ContentSerializedNavigationBuilder::FromNavigationEntry` [V], `gMaxPersistNavigationCount` [V], `TabGroupVisualData` accessors [U: exact getters]. Entries with `PageType` error or `chrome://` debug URLs (`chrome://kill`, `chrome://crash`…) are skipped [U: use `blink::IsRendererDebugURL`].

Snapshots run (a) debounced 2 s after any `TabStripModelObserver::OnTabStripModelChanged` / `TabChangedAt` / navigation commit in a bound window, (b) synchronously at the start of a switch, (c) on `BrowserCollectionObserver` window close and at shutdown [U: observer names in 159 — `browser_collection_observer.h` exists [V]]. So `workspaces.json` always holds every workspace, including the ones currently open.

### 6.2 Switch (window bound to A → B)

1. Guard: if B is open in another window, focus that window and stop (W-3). If a switch is already running in this window, ignore.
2. `Snapshot()` A → `service_->Update(A)`; write `pending_switch = {window_key, from: A, to: B, started}`; `store->CommitNow()`.
3. Start the fade-out (§12) — input is not blocked.
4. Insert B's tabs **after** A's existing tabs using `chrome::AddRestoredTab(browser, navs, index, nav_index, /*extension_app_id=*/"", group, /*select=*/i == B.active, pin, last_active_ticks, last_active, /*storage_namespace=*/nullptr, ua_override, extra_data, /*from_session_restore=*/false, /*is_active_browser=*/std::nullopt)` [V: signature in `chrome/browser/ui/browser_tabrestore.h`]. Non-selected restored tabs are created hidden (`WasHidden()`) and are not loaded until activated (they get `LoadIfNecessary()` on activation) [V: `browser_tabrestore.cc` lines 136, 222]. Pinned tabs must be inserted in the pinned region: insert pinned ones at `IndexOfFirstNonPinnedTab()` [U: helper name]. Groups: after inserting, `TabStripModel::AddToNewGroup(indices)` [V] then `ChangeTabGroupVisuals(group, visual_data)` [V].
5. Close A's tabs with `TabStripModel::CloseTabs`-path calls using **`TabCloseTypes::CLOSE_NONE`** (no `CLOSE_CREATE_HISTORICAL_TAB`, so A's tabs do not flood "Recently closed" / Ctrl+Shift+T [V: enum in `chrome/browser/ui/tabs/tab_enums.h`]). Closing goes through `RunUnloadListenerBeforeClosing` [V: `tab_strip_model.cc` 4080/4497], so pages with `beforeunload` still get their prompt.
6. When the last of A's tabs is gone (observer), bind window to B (`AddWindowExtraData`), clear `pending_switch`, commit, fade in, announce (§13).
7. If any A tab survives because the user cancelled its `beforeunload` dialog: **roll back** — close the B tabs just inserted (they are unloaded, no unload handlers), keep binding A, clear the journal, show nothing else (the cancelled dialog is the user's answer). The already-closed A tabs are re-created from the snapshot taken in step 2 at their original indices.

Why insert-then-close: the strip never reaches zero tabs, so Chromium's "close window when the last tab closes" path and ungoogled's `add-flag-to-close-window-with-last-tab.patch` (touches `tab_strip_model.cc` and `browser_tab_strip_model_delegate.cc`) never trigger [V: patch exists]. Cost: for ~100–300 ms both sets exist; they are under the fade so the user doesn't see the mix.

### 6.3 Lazy loading and memory

- Pref on (default): only B's active tab loads; others load on first activation — native behaviour of restored background tabs (6.2 step 4).
- Pref off: after the switch, call `controller.LoadIfNecessary()` on the other B tabs in order, throttled 3 at a time [U: reuse `TabLoader` from session restore if exposed; otherwise a simple queue].
- Unloaded restored tabs cost a `WebContents` without a renderer (no process), so 300 unloaded tabs are cheap [U: measure in smoke test: memory with 200 tabs].
- Form state: a tab restored from a navigation entry with `PageState` restores form fields and scroll the same way session restore does, when the page permits it (`autocomplete=off` fields and pages built entirely by script will not restore). In-memory JS state (an unsaved editor document) is not preserved — that is why `beforeunload` is honoured in 6.2.
- Workspaces never touch tabs in other windows.

### 6.4 Create

"New workspace" (menu, card or page) → `WorkspaceService::Create(name)` → in the current window: snapshot the current workspace; switch to the new empty workspace whose single tab is the NTP (`chrome::AddTabAt(..., GURL(chrome::kChromeUINewTabURL), ...)` [U]). Matches the card copy "Starts with a new tab. Your other tabs stay in Home." If the window is unsaved, "New workspace" instead offers **"Save this window as a workspace"** semantics: the existing tabs become the new workspace (card text: "Keeps the N tabs in this window.").

### 6.5 Session restore interaction

| Situation | Result |
|---|---|
| Normal restart, "Continue where you left off" (Orbverse default, PLAN §6.1) | Chromium restores each window and its tabs; window extra data rebinds it to its workspace. `WorkspaceService` sees the window already holds the workspace's tabs and does nothing else. |
| Restart with "Open the New Tab page" | Windows are not restored. First new window binds to `orbverse.workspaces.last_window_workspace`? **No** — it stays unsaved, so the user isn't surprised by a reopened set; the workspace list (menu/page) shows all workspaces as "Open"-able. |
| `--restore-last-session` / crash restore bubble | Same as normal restart. |
| Ctrl+Shift+T reopens a closed **window** bound to W | If W is not open anywhere, window rebinds to W and its tabs are the restored ones (snapshot already identical). If W is open in another window, the reopened window becomes unsaved. |
| Workspace's window closed (not at shutdown) | Final snapshot; W stays in the list as "Open". It is not added to "Recently closed windows"? Chromium still records the closed window in TabRestoreService; that is fine — reopening it rebinds per the row above. |
| Startup profile picker shown | Workspaces are per profile; nothing special. |

`SessionRestore` itself is not changed except the one extra-data line (§4.5). `SessionService` command volume during a switch is the same as closing N tabs and opening M tabs.

---

## 7. `orbverse://workspaces` WebUI page

### 7.1 URL and registration

- Host `workspaces` on `chrome://`; the `orbverse://` alias is a separate patch (M1-IMPLEMENTATION "orbverse:// alias", 5–8 files). Until it lands, the page shows as `chrome://workspaces`. No collision: no existing `workspaces`/`profiles` host in `webui_url_constants.h` [V].
- `WorkspacesUIConfig : content::DefaultWebUIConfig<WorkspacesUI>` (normal, not internal-debug) with `IsWebUIEnabled()` returning false for Incognito/Guest profiles → those see a "not available in private windows" error page [U: override signature].

### 7.2 Mojo interface

```mojom
// chrome/browser/ui/webui/orbverse/workspaces/workspaces.mojom
module orbverse.workspaces.mojom;

import "mojo/public/mojom/base/time.mojom";

enum WorkspaceState { kCurrent, kOpenInOtherWindow, kNotOpen };

struct WorkspaceSummary {
  string id;                 // lowercase uuid
  string name;
  string color;              // "grey" | "blue" | …
  uint32 tab_count;
  uint32 group_count;
  WorkspaceState state;
  mojo_base.mojom.Time modified;
};

struct Settings {
  bool lazy_load;
  bool confirm_delete;
};

enum ImportStatus {
  kOk, kCancelled, kTooLarge, kNotJson, kWrongFormat,
  kNewerVersion, kInvalid, kNothingToImport
};

struct ImportResult {
  ImportStatus status;
  uint32 imported_count;
  uint32 skipped_tabs;       // invalid/blocked URLs dropped
};

interface PageHandlerFactory {
  CreatePageHandler(pending_remote<Page> page,
                    pending_receiver<PageHandler> handler);
};

interface PageHandler {
  GetWorkspaces() => (array<WorkspaceSummary> workspaces);
  GetSettings() => (Settings settings);
  CreateWorkspace(string name) => (string id);   // opens it in this window
  RenameWorkspace(string id, string name) => (bool ok);
  OpenWorkspace(string id);                      // switch this window / focus other
  DeleteWorkspace(string id) => (bool ok);       // soft delete, undo for 8 s
  UndoDelete(string id) => (bool ok);
  MoveWorkspace(string id, uint32 new_index);    // drag reorder (v1: keyboard + drag)
  SetLazyLoad(bool enabled);
  SetConfirmDelete(bool enabled);
  ExportWorkspaces(array<string> ids) => (bool written);  // native Save dialog
  ImportWorkspaces() => (ImportResult result);            // native Open dialog
};

interface Page {
  OnWorkspacesChanged(array<WorkspaceSummary> workspaces);
  OnSettingsChanged(Settings settings);
};
```

"Current" = the window that hosts the page's tab. The handler finds it with `webui::GetBrowserWindowInterface(web_contents)` / `tabs::TabInterface::GetFromContents(contents)->GetBrowserWindowInterface()` [U: exact helper in 159].

### 7.3 Controller (C++ sketch, mirrors `TabStripInternalsUI` [V])

```cpp
// workspaces_ui.cc
WorkspacesUI::WorkspacesUI(content::WebUI* web_ui)
    : ui::MojoWebUIController(web_ui, /*enable_chrome_send=*/false) {
  content::WebUIDataSource* source = content::WebUIDataSource::CreateAndAdd(
      web_ui->GetWebContents()->GetBrowserContext(),
      chrome::kChromeUIWorkspacesHost);
  webui::SetupWebUIDataSource(source, kOrbverseWorkspacesResources,
                              IDR_ORBVERSE_WORKSPACES_WORKSPACES_HTML);
  static constexpr webui::LocalizedString kStrings[] = {
      {"title", IDS_ORB_WORKSPACES_TITLE},
      {"newWorkspace", IDS_ORB_WORKSPACES_NEW},
      {"import", IDS_ORB_WORKSPACES_IMPORT},
      {"export", IDS_ORB_WORKSPACES_EXPORT},
      {"current", IDS_ORB_WORKSPACES_CURRENT},
      {"open", IDS_ORB_WORKSPACES_OPEN},
      {"lazyLoad", IDS_ORB_WORKSPACES_LAZY_LOAD},
      {"lazyLoadSub", IDS_ORB_WORKSPACES_LAZY_LOAD_SUB},
      {"confirmDelete", IDS_ORB_WORKSPACES_CONFIRM_DELETE},
      {"isolationNote", IDS_ORB_WORKSPACES_ISOLATION_NOTE},
  };
  source->AddLocalizedStrings(kStrings);
  source->AddString("tabCount", …);  // plural via PluralStringProxy instead [U]
}
WEB_UI_CONTROLLER_TYPE_IMPL(WorkspacesUI)
```

### 7.4 Frontend

- Lit + `cr_elements` like `chrome/browser/resources/downloads/` [V: BUILD.gn pattern with `build_webui`, `mojo_files`, `ts_deps` on `//third_party/lit/v3_0:build_ts`, `//ui/webui/resources/cr_elements:build_ts`].
- `chrome/browser/resources/orbverse/workspaces/BUILD.gn`:

```gn
import("//ui/webui/resources/tools/build_webui.gni")
assert(!is_android)
build_webui("build") {
  grd_prefix = "orbverse_workspaces"
  static_files = [ "workspaces.html" ]
  ts_files = [ "browser_proxy.ts", "workspaces_app.html.ts", "workspaces_app.ts" ]
  css_files = [ "workspaces_app.css" ]
  mojo_files_deps = [ "//chrome/browser/ui/webui/orbverse/workspaces:mojo_bindings_ts__generator" ]
  mojo_files = [ "$root_gen_dir/chrome/browser/ui/webui/orbverse/workspaces/workspaces.mojom-webui.ts" ]
  ts_composite = true
  ts_deps = [
    "//third_party/lit/v3_0:build_ts",
    "//ui/webui/resources/cr_elements:build_ts",
    "//ui/webui/resources/js:build_ts",
    "//ui/webui/resources/mojo:build_ts",
  ]
}
```

- Layout per DESIGN.md: page 704 wide, rows 44 (two-line rows 48), radius 12, `layers` icon, header actions as text buttons, `cr-toggle` switches 36×22, footnote in `dim`. The shared WebUI styling patch (`patches/orbverse/webui/0001-shared-styles.patch`) already sets row/colour variables.
- Rename: click the name (or Enter/F2 on a focused row) → inline `cr-input`; Enter saves, Esc cancels.
- Delete: row collapses (§12) and becomes "Work deleted. **Undo**" for 8 s; if `confirm_delete` is on, a `cr-dialog` prompt card first. The service keeps deleted workspaces in memory for 8 s before committing removal.
- Empty state (only possible if all workspaces deleted in an unsaved window): "No workspaces yet" + "New workspace".
- Export button exports **all** workspaces; per-row export lives in a row overflow menu (v1.1).

---

## 8. App-menu submenu, create/rename card, keyboard shortcuts

### 8.1 Placement

In `AppMenuModel::Build()` [V: `app_menu_model.cc` line 2136], after the New tab / New window / Private window set and its separator, before passwords/history: "Workspaces ›" (icon `layers`), then "Profiles ›" (only when >1 profile, §11.3). Not shown in Incognito/Guest windows or app windows. If the M1 menu-order patch rewrites `Build()`, this patch is rebased on top of it (series order §15).

### 8.2 `WorkspacesSubMenuModel`

```cpp
// app_menu_model.cc (inside the patch; sketch)
class WorkspacesSubMenuModel : public ui::SimpleMenuModel,
                               public ui::SimpleMenuModel::Delegate {
 public:
  WorkspacesSubMenuModel(ui::SimpleMenuModel::Delegate* app_menu_delegate,
                         BrowserWindowInterface* browser)
      : SimpleMenuModel(this), app_menu_delegate_(app_menu_delegate), browser_(browser) {
    auto* service = orbverse::workspaces::WorkspaceServiceFactory::GetForProfile(
        browser->GetProfile());
    auto* controller = orbverse::workspaces::WorkspaceWindowController::From(browser);
    AddTitle(l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_TITLE));
    size_t i = 0;
    for (const auto* ws : service->GetAll()) {
      if (i == kMaxMenuWorkspaces) break;                      // 30
      const int command_id = IDC_ORB_WORKSPACE_FIRST + i;
      AddCheckItem(command_id, ws->name);
      SetSecondaryLabel(GetIndexOfCommandId(command_id).value(),
          l10n_util::GetPluralStringFUTF16(IDS_ORB_WORKSPACES_TAB_COUNT, ws->tabs.size()));
      SetIcon(GetIndexOfCommandId(command_id).value(),
              ui::ImageModel::FromVectorIcon(kOrbLayersIcon, ui::kColorMenuIcon, 16));
      ids_[command_id] = ws->id;
      current_ = (controller && controller->bound_id() == ws->id) ? command_id : current_;
      ++i;
    }
    AddSeparator(ui::NORMAL_SEPARATOR);  // rendered as an 8 px gap by the menus patch
    AddItemWithStringIdAndVectorIcon(this, IDC_ORB_WORKSPACE_NEW,
                                     IDS_ORB_WORKSPACES_NEW, kOrbPlusIcon);
    AddItemWithStringIdAndVectorIcon(this, IDC_ORB_WORKSPACES_MANAGE,
                                     IDS_ORB_WORKSPACES_MANAGE, kOrbSettingsIcon);
  }
  bool IsCommandIdChecked(int id) const override { return id == current_; }
  void ExecuteCommand(int id, int flags) override;  // switch or forward to app menu
  …
};
```

- `SimpleMenuModel::SetSecondaryLabel` gives the two-line row [V: declared in `ui/menus/simple_menu_model.h`; rendering as a second line in Views menus U].
- A bounded IDC range is used instead of the "unbounded menu" id scheme (`kNumUnboundedMenuTypes = 5`, staggered ids [V]) so the existing staggering of bookmarks/recent tabs/profiles/tab-groups ids is not changed. Cap: 30 rows; more workspaces → last row "More workspaces…" opens the page.
- Icons: `kOrbLayersIcon` etc. come from the Lucide icon work (PLAN §5.4) [U: icon names; fall back to existing Chromium icons such as `kTabGroupIcon` until then].
- In an unsaved window: no row is checked; a first row "Save this window as a workspace" (`IDC_ORB_WORKSPACE_SAVE_WINDOW`).

### 8.3 Command ids

`chrome/app/chrome_command_ids.h`, free range verified (no defines between 54035 and 57307) [V]. Reserve 55000–55999 for Orbverse; workspaces/profiles use 55100–55199:

```cpp
// Orbverse workspaces and profiles (55100-55199). Orbverse owns 55000-55999.
#define IDC_ORB_WORKSPACES_MENU          55100  // submenu placeholder
#define IDC_ORB_WORKSPACE_NEW            55101
#define IDC_ORB_WORKSPACES_MANAGE        55102
#define IDC_ORB_WORKSPACE_SAVE_WINDOW    55103
#define IDC_ORB_WORKSPACE_RENAME         55104
#define IDC_ORB_WORKSPACE_NEXT           55105
#define IDC_ORB_WORKSPACE_PREVIOUS       55106
#define IDC_ORB_PROFILES_MANAGE          55107
#define IDC_ORB_WORKSPACE_FIRST          55110  // 55110-55139: switch to workspace N
#define IDC_ORB_WORKSPACE_LAST           55139
```

Coordinate with other Orbverse patches (e.g. Ctrl+B sidebar command) so they take ids from 55000–55099.

### 8.4 Keyboard shortcuts

- **Ctrl+Alt+digits from PLAN are not possible on Windows**: Chromium DCHECKs that no accelerator uses Ctrl+Alt ("Accelerators with Ctrl+Alt are reserved by Windows", AltGr) [V: `accelerator_table.cc` ~line 414].
- Proposal (all optional, off-by-default decision for the owner):
  - **Alt+Shift+1…9** → switch to workspace 1…9 (`IDC_ORB_WORKSPACE_FIRST+n`). Free in Chromium's table [V: no `VKEY_1…9` with Shift+Alt]. Windows uses a bare Alt+Shift tap to switch input language; a digit pressed while held does not trigger it [U: test on a machine with two keyboard layouts].
  - **Alt+Shift+PageDown / PageUp** → next / previous workspace [V: not in table].
  - No shortcut for "New workspace" (Ctrl+Shift+N is Private window; avoid clutter).
- Not reserved (`IsReservedCommandOrKey` false), so pages see the keys first [U: behaviour of non-reserved accelerators].
- Shortcuts are listed on the read-only Shortcuts page (PLAN §6.10).

### 8.5 Create / rename card (`WorkspaceNameBubbleView`)

- `views::BubbleDialogDelegateView` anchored to the app-menu button (`BrowserView::toolbar_button_provider()->GetAppMenuButton()` [U]); arrow none, top-right, 320 wide, radius 18, padding 18 (DESIGN.md §2.2 prompt card).
- Title "New workspace" / "Rename workspace"; body text with the current workspace name; one `views::Textfield`, focused, pre-filled with a suggestion ("Workspace 4") selected; buttons Cancel / **Create** (default, `ink`).
- Validation: trimmed length 1–64; Create disabled when empty; duplicate names allowed (ids are unique) but the field shows a `dim` hint "You already have Work".
- Enter = Create, Esc = Cancel. Opened by `IDC_ORB_WORKSPACE_NEW` from the menu; the page uses its own inline field instead.

---

## 9. Export / import: file format, versioning, validation

### 9.1 Export format v1

```json
{
  "format": "orbverse.workspaces",
  "version": 1,
  "exported_at": "2026-12-27T10:15:00Z",
  "app": "Orbverse 159.0.8154.112-orb1",
  "workspaces": [
    {
      "id": "3f6c2a8e-…",
      "name": "Trip",
      "color": "blue",
      "created_at": "2026-11-02T08:00:00Z",
      "modified_at": "2026-12-27T10:14:00Z",
      "active_tab": 1,
      "settings": { "lazy_load": "inherit" },
      "groups": [ { "key": "g0", "title": "Ferries", "color": "cyan", "collapsed": false } ],
      "tabs": [
        { "url": "https://maps.example/", "title": "Map", "pinned": true },
        { "url": "https://ferry.example/timetable", "title": "Timetable", "group": "g0" }
      ]
    }
  ]
}
```

- No back/forward history, no `PageState`, no form data, no cookies — an export is safe to share. Documented on the page ("Exports contain addresses and titles only").
- Default filename `Orbverse workspaces YYYY-MM-DD.json`; `ui::SelectFileDialog::Create(...)` + `SelectFile(SELECT_SAVEAS_FILE, …)` [V: API] with `ChromeSelectFilePolicy` [U]; file written with `base::WriteFile` on `base::ThreadPool` (`MayBlock`).

### 9.2 Versioning rules

- `format` must equal `"orbverse.workspaces"`; otherwise `kWrongFormat`.
- `version` integer. `1` = this spec. Importer accepts `1 … kCurrentVersion`; higher → `kNewerVersion` ("This file comes from a newer Orbverse"). Older versions go through explicit upgrade functions `UpgradeV1ToV2(...)` in `workspace_json.cc`.
- Unknown keys are ignored (forward-compatible additions within a version are allowed only if optional).
- Same rules for the internal store (`"orbverse.workspaces.store"`); on a store from a newer version the file is renamed `workspaces.json.newer` and a fresh store is started (no data destroyed).

### 9.3 Validation on import

| Check | Rule | On failure |
|---|---|---|
| File size | ≤ 10 MB (read via `base::ReadFileToStringWithMaxSize`) | `kTooLarge` |
| Parse | `base::JSONReader::Read(text, base::JSON_PARSE_RFC)`. In 159 `JSONReader` uses the Rust (memory-safe) parser and `data_decoder` no longer exposes a JSON parse method [V: `services/data_decoder/public/cpp/data_decoder.h` has only structured-header/XML parsers], so in-process parsing meets the "rule of 2" [U: confirm `JSONReader` Rust backend is on in this build] | `kNotJson` |
| Structure | top-level dict; `workspaces` list; each item dict | `kInvalid` |
| Counts | ≤ 100 workspaces per file, ≤ 500 tabs per workspace, total store ≤ `kMaxWorkspaces` after import | extra items skipped, counted |
| Name | string, trimmed, 1–64 UTF-16 units, control chars stripped; empty → "Imported workspace" | fixed up |
| Colour | one of the nine names; else `grey` | fixed up |
| URL | `GURL` valid; scheme in `{http, https, file, chrome, orbverse, about}`; `about:` only `about:blank`; reject `javascript:`, `data:`, `blob:`, `filesystem:`, `view-source:`, `chrome-extension:` (an extension may not be installed), and renderer debug URLs (`chrome://kill`, `chrome://crash`, …) [U: `blink::IsRendererDebugURL`]; length ≤ 2 MB (`url::kMaxURLChars` [U]) | tab skipped (`skipped_tabs++`) |
| Title | string ≤ 1024 chars; else URL host | fixed up |
| Groups | `key` unique per workspace; tabs referencing unknown keys become ungrouped; pinned tabs can't be grouped → group dropped for pinned tab | fixed up |
| `active_tab` | clamp to range | fixed up |
| Ids | new UUID if missing, malformed or colliding with an existing workspace | regenerated |
| Name collision | append " (2)", " (3)"… | renamed |
| Empty workspace after filtering | skipped | `kNothingToImport` if all skipped |

Imported workspaces are added as "not open"; nothing opens automatically. Result shown on the page ("Imported 3 workspaces. 2 tabs were skipped.") in a polite live region.

---

## 10. Migration and edge cases

### 10.1 Crash mid-switch

- Step 2 of §6.2 commits A's snapshot and `pending_switch` **before** any tab changes. B's data on disk is untouched until B is next snapshotted after the switch completes.
- On next start, if `pending_switch` is set: session restore brings back whatever the window held (A tabs, A+B tabs, or B tabs). The controller compares the restored window's tab URLs with A's and B's snapshots and binds to the one with the larger overlap; tabs belonging to neither stay. Duplicates are not deleted automatically (data-loss risk). A browser message under the menu button (DESIGN.md "browser messages" anchor) says: "Orbverse closed while switching workspaces. Home and Work are saved." `pending_switch` is cleared.
- Store write failure (disk full): keep the in-memory model, retry with backoff, and block switches (menu rows disabled with secondary label "Can't save right now") so no tabs are closed without a saved snapshot.

### 10.2 Deleting the active workspace

- From the page or menu: if confirm is on, prompt. Then switch this window to the most recently opened other workspace that is not open elsewhere; if none, the window becomes **unsaved** and keeps its tabs (they are not closed). Then soft-delete with 8 s undo. Undo restores the workspace record; it does not re-switch the window.
- The last remaining workspace can be deleted; the window becomes unsaved.

### 10.3 Deleting a workspace open in another window

The other window becomes unsaved; its tabs stay. No tabs are closed by a delete, ever.

### 10.4 Pinned tabs

Pinned tabs belong to the workspace (requirement: "each workspace keeps its own … pinned tabs"). A later per-profile option "Pinned tabs stay in every workspace" is listed in §19 but not built in v1.

### 10.5 Private / Guest / app windows

- No `WorkspaceService` for off-the-record or Guest profiles (`ProfileSelections::BuildForRegularProfile()` [V]). No controller for Incognito windows, app/PWA windows, popups, DevTools (`BrowserWindowInterface::Type` must be `TYPE_NORMAL` [V: enum used in `session_restore.cc`]).
- Menu row hidden; `chrome://workspaces` disabled in those profiles.
- Tabs dragged from a bound window into an Incognito window are simply moved out of the workspace (next snapshot).

### 10.6 First run and upgrade

- `orbverse.workspaces.migrated == 0`: create "Home" with the tabs of the first restored (or first opened) normal window and bind it; other existing windows stay unsaved. Set `migrated = 1`.
- A profile created later gets the same treatment at its first window.

### 10.7 Many tabs / many workspaces

- Insertion of 300 unloaded tabs: each `AddRestoredTab` creates a `WebContents` (no renderer). Expected well under a second [U: measure]; the strip is hidden under the fade during insertion. If B has > 100 tabs, insert in batches of 50 per task (`base::SequencedTaskRunner::GetCurrentDefault()->PostTask`) to keep the UI responsive; the switch is "running" until done.
- Snapshot cost: proportional to tabs × ≤13 navigations; done on UI thread for the current window only (≤ a few ms for 100 tabs [U]); serialization to JSON in the background serializer.
- Memory: inactive workspaces cost only their JSON in memory (kilobytes to a few MB).

### 10.8 Other cases

| Case | Behaviour |
|---|---|
| Tab dragged from window bound to A into window bound to B | Moves from A to B at next snapshots of both windows. |
| Tab group saved to bookmarks bar (saved tab group) inside a workspace | Group stays saved; switching away closes the group's tabs (`CLOSE_NONE`); `SavedTabGroupOnCloseHelper` may react to the last tab of a saved group closing [U: check that it does not prompt or delete the saved group]. On switching back, the group is recreated locally and re-linked by Chromium's saved-group matching? Not guaranteed [U] — v1 recreates a plain group with the same title/colour; the saved copy on the bar remains. |
| Window minimized while switching | Allowed; restored tabs created hidden. |
| Profile deleted | Its directory, including `Orbverse/workspaces.json`, is deleted with it. |
| Two windows, same workspace requested | Second request focuses the first window (W-3). |
| User closes the window during a switch | Switch aborted; controller destructor writes the latest snapshot of whatever remains; journal handles the rest on next start. |
| Clear browsing data → history | Workspaces are not history; they are kept. Documented on the page footnote? (§19 question). |
| Policy/kiosk | Not supported; no special handling. |

---

## 11. Local profiles

### 11.1 What exists (and what ungoogled removed)

- Chromium's profile system (`ProfileManager`, `ProfileAttributesStorage`, `profiles::SwitchToProfile`, `ProfilePicker`) works without sign-in [V: `chrome/browser/profiles/profile_window.h` (`SwitchToProfile`, `CloseProfileWindows`), `chrome/browser/ui/profiles/profile_picker.h` (`Show`, entry points incl. `kAppMenuProfileSubMenuAddNewProfile`, `kAppMenuProfileSubMenuManageProfiles`)].
- ungoogled `remove-unused-preferences-fields.patch` strips the sign-in checks in `profile_picker.cc`, `profile_menu_view.cc`, `app_menu_model.cc` (`ComputeSigninSectionInfo` returns an empty section) and many `components/signin/` files [V]. `disable-profile-avatar-downloading.patch` stops avatar downloads [V]. `add-flag-to-show-avatar-button.patch` adds `--show-avatar-button` [V].
- Gap found: `IsBrowserSigninAllowed()` in `chrome/browser/ui/webui/signin/profile_picker_ui.cc` still returns `true` unless the `BrowserSignin` policy is set [V: lines 61–80]. The picker would therefore offer a Google sign-in path that cannot work in ungoogled. Orbverse forces it to `false`.
- `prefs::kBrowserShowProfilePickerOnStartup` (local state) drives "Show this when Orbverse starts" [V: read in `profile_picker.cc`; handler `HandleAskOnStartupChanged` exists in `profile_picker_handler.h` [V]].

### 11.2 Picker (`ProfilePicker.png`)

Patch P01, files [V] under `chrome/browser/ui/webui/signin/` and `chrome/browser/resources/signin/profile_picker/`:
- `profile_picker_ui.cc`: `IsBrowserSigninAllowed()` → `return false;`, `isGuestModeEnabled` → `false` (design has no Guest), strings: title "Who's browsing?", subtitle "Each profile keeps its own history, passwords and extensions.", "Add profile", "Private window", "Show this when Orbverse starts" (new strings in `orbverse_strings.grdp`).
- With sign-in disallowed, "Add profile" goes to the local customization step (name + colour) through `HandleContinueWithoutAccount` [V: handler exists]; whether `profile_type_choice` is skipped entirely when `isBrowserSigninAllowed` is false must be confirmed [U]; if not, patch `profile_picker_app.ts` to route straight to local creation.
- New "Private window" row: add `HandleLaunchPrivateWindow` in `profile_picker_handler.{h,cc}` → opens an Incognito window of the last-used profile (`profiles::` helpers + `chrome::NewIncognitoWindow` [U]) and closes the picker.
- Restyle: `profile_picker_main_view.css`, `profile_card.css`, `profile_picker_shared.css` → 400-wide card, `pop` background, radius 18, 44 px avatars with initials (CSS: first grapheme of the name on the group hue at 20 %/15 %), two-line rows "Last used today" (from `ProfileAttributesEntry::GetActiveTime()` [V]).
- The picker remains its own small window (`ProfilePickerView`), as DESIGN.md notes.

### 11.3 App-menu "Profiles" submenu (`ProfileSwitch.png`)

Patch P02, `chrome/browser/ui/toolbar/app_menu_model.cc` `ProfileSubMenuModel` [V: class at line 434]:
- Row in the main menu labelled "Profiles" (icon `users`) instead of the profile name; shown only when `ProfileAttributesStorage::GetNumberOfProfiles() > 1` [U: method name]. With one profile the menu has no profile row; "Add profile" is reachable from `orbverse://profiles` and Settings.
- Contents: title "Profiles"; current profile first as a checked row with secondary label "This window"; other profiles with "Opens in a new window" (existing loop with `GetAndIncrementNextMenuID()` [V]); gap; "Add profile" (`IDC_ADD_NEW_PROFILE` [V]); "Private window" (`IDC_NEW_INCOGNITO_WINDOW`); "Manage profiles" → `IDC_ORB_PROFILES_MANAGE` opening `chrome://profiles` (instead of the picker's manage view).
- Remove rows: Customize profile, Close profile, Guest, Manage Google Account (already dead in ungoogled).
- `IsCommandIdChecked` currently returns `false` for all [V]; return true for the current-profile row.
- Same file as W06: keep as separate patches applied in order W06 → P02.

### 11.4 `orbverse://profiles` page (`Profiles.png`)

Patch P03. New WebUI with the same structure as §7 (`chrome/browser/ui/webui/orbverse/profiles/`, `chrome/browser/resources/orbverse/profiles/`, host `profiles`):

```mojom
module orbverse.profiles.mojom;
struct ProfileSummary {
  string path_key;           // opaque id (hash of base name), never a full path
  string name;
  string hue;                // design group hue for the initials avatar
  bool is_current;
  mojo_base.mojom.Time last_used;
};
interface PageHandler {
  GetProfiles() => (array<ProfileSummary> profiles);
  OpenProfile(string path_key);          // profiles::SwitchToProfile
  AddProfile();                          // ProfilePicker::Show(kAppMenuProfileSubMenuAddNewProfile)
  RenameProfile(string path_key, string name) => (bool ok);
  DeleteProfile(string path_key);        // after page-side confirm card
  GetShowPickerOnStartup() => (bool on);
  SetShowPickerOnStartup(bool on);       // prefs::kBrowserShowProfilePickerOnStartup
};
interface Page { OnProfilesChanged(array<ProfileSummary> profiles); };
```

- Delete uses `webui::DeleteProfileAtPath(path, ProfileMetrics::DELETE_PROFILE_SETTINGS)` [V: signature in `chrome/browser/ui/webui/profile_helper.h`; enum value in `profile_metrics.h`]. Confirm card text: "Delete Work? Its history, passwords, bookmarks and extensions are removed from this device." Deleting the current profile closes its windows (Chromium behaviour).
- Rename uses `ProfileAttributesEntry::SetLocalProfileName` [U].
- Observes `ProfileAttributesStorage::Observer` for live updates [U: observer method names].
- Settings "People/You and Google" page: keep Chromium's `manage_profile` sub-page [V: `chrome/browser/resources/settings/people_page/manage_profile.ts`] reachable but rename strings to "Profiles" (PLAN §6.10). Settings work is outside this plan except a link to `orbverse://profiles`.

### 11.5 Toolbar avatar button

Hidden unless more than one profile (PLAN §6.2). Change `ToolbarView::Init()` default where ungoogled's flag logic sits [V: `add-flag-to-show-avatar-button.patch` hunk in `toolbar_view.cc`]; the omnibox patch also edits `toolbar_view.cc`. Patch P04 is small and optional; it can move to the M1 toolbar work.

---

## 12. Animations (D5)

Rules: 100–220 ms, ease-out, never block input (a click during an animation acts at once; the animation jumps to its end), and none under reduced motion. Views: check `gfx::Animation::ShouldRenderRichAnimation()` and `gfx::Animation::PrefersReducedMotion()` [V: both in `ui/gfx/animation/animation.h`]. WebUI: `@media (prefers-reduced-motion: reduce)`; the shared-styles patch already uses this [V in repo].

| Where | Motion | Implementation |
|---|---|---|
| Workspace switch, tab strip | Old tabs fade out 100 ms; new tabs fade in 180 ms with a 8 px horizontal glide (from the right when moving down the list, from the left when moving up) | `views::AnimationBuilder` [V: `ui/views/animation/animation_builder.h`] on the tab strip region view's layer (`TabStripRegionView` [V] or the vertical region when vertical tabs are on — use the `BaseTabStripRegionView` [V] owned by `BrowserView`). Call `SetPaintToLayer()` only for the animation and `DestroyLayer()` after, because text on a non-opaque layer loses subpixel AA. Hold an `AnimationAbortHandle` [V]; any input or a second switch calls `abort` → final state. |
| Workspace switch, page area | Contents crossfade 140 ms (opacity 1 → 0.85 → 1) — subtle, avoids a flash of the old page | layer opacity on the contents container [U: `BrowserView::contents_container()` name]; skipped if the active tab is fullscreen |
| Tab insert/remove during switch | Chromium's per-tab insert animations are suppressed during bulk insertion (they would ripple 300 times) | insert while the strip layer is at opacity 0 and call the tab strip's "stop animating / snap to ideal bounds" [U: `TabStrip::StopAnimating(true)` or equivalent] before fading in |
| Create/rename card | Fade in 150 ms + 4 px glide down; fade out 100 ms | `views::WidgetFadeAnimator` [V: `ui/views/animation/widget_fade_animator.h`] + bubble offset via `AnimationBuilder` |
| Menu submenu | Native menu open (no custom animation); row hover 100 ms is owned by the menus patch | — |
| `orbverse://workspaces` rows | Enter: opacity 0→1 + translateY(4 px→0), 160 ms. Delete: height and opacity collapse 180 ms, then the Undo row fades in 120 ms. "Current"↔"Open" label crossfade 120 ms. Drag reorder: other rows glide 160 ms (FLIP). | CSS transitions; FLIP with `element.animate()` |
| Toggles | Knob glide 150 ms | `cr-toggle` native transition (honours `--cr-animations-disabled` [V: set under reduced motion in `cr_shared_vars.css`]) |
| Import/export result | Message slides up 8 px + fades in 180 ms, auto-hides after 6 s | CSS |
| Profile picker | Card fades in 180 ms; rows hover 100 ms | CSS in picker files |
| `orbverse://profiles` | Same row rules as workspaces | CSS |

```css
/* workspaces_app.css (excerpt) */
.row { transition: background-color 100ms ease-out, opacity 160ms ease-out,
                   transform 160ms ease-out; }
.row.entering { opacity: 0; transform: translateY(4px); }
.row.removing { opacity: 0; height: 0; transition: opacity 180ms ease-out, height 180ms ease-out; }
@media (prefers-reduced-motion: reduce) {
  .row, .row.removing { transition: none; }
}
```

```cpp
// workspace_switch_animation.cc (sketch)
void WorkspaceSwitchAnimation::FadeOut(base::OnceClosure done) {
  if (!gfx::Animation::ShouldRenderRichAnimation()) {
    std::move(done).Run();
    return;
  }
  region_->SetPaintToLayer();
  region_->layer()->SetFillsBoundsOpaquely(false);
  abort_ = views::AnimationBuilder()
      .OnEnded(std::move(done))
      .OnAborted(base::BindOnce(&WorkspaceSwitchAnimation::Reset, weak_factory_.GetWeakPtr()))
      .Once()
      .SetDuration(base::Milliseconds(100))
      .SetOpacity(region_, 0.f, gfx::Tween::EASE_OUT)
      .GetAbortHandle();
}
```

Windows "Show animations in Windows" off maps to reduced motion in Views via `ShouldRenderRichAnimation()` [V-ish: Windows implementation reads `SPI_GETCLIENTAREAANIMATION`] and to `prefers-reduced-motion` in Blink [U: confirm on Windows 11].

---

## 13. Accessibility

- **Menu**: each workspace row is a check item; accessible name "Home, 5 tabs" (`SetAccessibleNameAt`), checked state announced. "New workspace"/"Manage workspaces" are normal items. Keyboard: arrow keys, Enter (native menus).
- **Switch announcement**: after a switch, announce "Switched to Work, 8 tabs" via `BrowserView::GetViewAccessibility().AnnounceText(...)` [U: 159 name `AnnouncePolitely`/`AnnounceText`]; focus goes to the active tab's contents (normal tab activation). On rollback (cancelled `beforeunload`), announce "Stayed in Home".
- **Card**: dialog role with title; textfield labelled by the title; Create is the default button; Esc closes; focus returns to the app-menu button.
- **Page**: list semantics (`role="list"`, rows `role="listitem"`); "Open" buttons have `aria-label="Open Work"`; delete buttons `aria-label="Delete Work"`; the "Current" label is text with `aria-current="true"` on the row; toggles are `cr-toggle` with labels and descriptions (`aria-describedby` for sub-lines); Undo/import messages in `role="status"` (`aria-live="polite"`). Reorder by keyboard: Alt+Shift+Up/Down on a focused row (documented in a visually-hidden hint).
- **Focus ring**: 2 px `dim`, offset 1, `:focus-visible` only (DESIGN.md).
- **Contrast**: `dim` text on `base` must meet 4.5:1 for secondary lines (checked in M1 colour work).
- **Forced colours / high contrast**: CSS uses system colours under `@media (forced-colors: active)`; Views uses colour ids, not hex.
- **Hit targets**: rows ≥ 44 px, icon buttons 32×32.
- Profiles picker/page: same rules; avatar initials are decorative (`aria-hidden`), the name is the label.

---

## 14. Prerequisite: tooling for new files

Today `scripts/apply_orbverse.py` only **replaces** files that exist in the tree, and `scripts/check_patches.py` fetches every touched path from upstream, failing on `/dev/null` new-file patches (`docs/M1-IMPLEMENTATION.md`, "No new source files"). Workspaces need ~30 new files. Change (repo tooling, not a Chromium patch; patch T0):

- New folder `src/` mirrors the Chromium tree and holds **new** files only (e.g. `src/chrome/browser/orbverse/workspaces/workspace_service.cc`). PLAN §2.2 already prescribes "new files are copied by `apply_orbverse.py`; patches only wire them in".
- `apply_orbverse.py`: copy `src/**` into the tree **only if the target does not exist**; fail with a clear message if it does (an upstream file appeared with the same name).
- `check_patches.py`: for every `src/` path, check that upstream returns 404 at the pinned tag; allow patches to reference those paths (wire-in diffs touch only existing files, so no `/dev/null` patches are needed).
- Licence header for new files: the project's BSD-style header (as in `scripts/*.py`).
- Effort S, risk L. Must land before W02.

---

## 15. Patch breakdown

Series location: `patches/orbverse/workspaces/` and `patches/orbverse/profiles/`, appended to `patches/series` after the existing M1 UI patches (and after the M1 app-menu reorder patch when it exists). New files live in `src/` (§14). Effort: S < 2 days, M ≤ 1 week, L ≤ 3 weeks (patch-writing time; each CI compile cycle adds calendar time).

| # | Patch | Files (existing ones modified) | New files (`src/`) | Effort | Risk | Depends |
|---|---|---|---|---|---|---|
| T0 | tooling: new-file overlay | `scripts/apply_orbverse.py`, `scripts/check_patches.py` | — | S | L | — |
| W01 | `0001-ids-strings-prefs.patch` | `chrome_command_ids.h`, `generated_resources.grd` | `chrome/app/orbverse_strings.grdp`, `workspace_prefs.{h,cc}` | S | L | T0 |
| W02 | `0002-model-store-codec.patch` | `chrome/browser/BUILD.gn` (dep) | `workspace.{h,cc}`, `workspace_json.{h,cc}`, `workspace_store.{h,cc}`, `BUILD.gn`, `workspace_json_unittest.cc` | M | L | W01 |
| W03 | `0003-workspace-service.patch` | `chrome_browser_main_extra_parts_profiles.cc`, `browser_prefs.cc` | `workspace_service{,_factory}.{h,cc}`, `workspace_service_unittest.cc` | M | M (factory list churn) | W02 |
| W04 | `0004-window-controller-session.patch` | `browser_window_features.{h,cc}`, `create_browser_window.h`, `session_service_base.cc`, `session_restore.cc` | `workspace_window_controller.{h,cc}` | L | M (session code) | W03 |
| W05 | `0005-commands-shortcuts.patch` | `browser_command_controller.cc`, `accelerator_table.cc` | — | S | L | W04 |
| W06 | `0006-app-menu-submenu.patch` | `app_menu_model.{h,cc}` | — | M | M (file patched by ungoogled + M1) | W05, M1 menu patch |
| W07 | `0007-name-bubble.patch` | `chrome/browser/ui/BUILD.gn` | `workspace_name_bubble_view.{h,cc}` | M | L | W05 |
| W08 | `0008-switch-animation.patch` | `chrome/browser/ui/BUILD.gn` (+ maybe one accessor in `browser_view.h`) | `workspace_switch_animation.{h,cc}` | M | M (layers/visual) | W04 |
| W09 | `0009-webui-page.patch` | `webui_url_constants.{h,cc}`, `chrome_web_ui_configs.cc`, `chrome_browser_interface_binders_webui_parts_desktop.cc`, `chrome/browser/resources/BUILD.gn`, `chrome/chrome_paks.gni`, `tools/gritsettings/resource_ids.spec`, `chrome/browser/BUILD.gn` | `ui/webui/orbverse/workspaces/*`, `resources/orbverse/workspaces/*` | L | M (GN/grit plumbing) | W04 |
| W10 | export/import (no `.patch` file: changes only `src/` files, one separate commit) | — | handler export/import methods, export codec + validator in `workspace_json.cc` | M | L | W09 |
| W11 | recovery + migration (no `.patch` file: `src/` only, separate commit) | — | `pending_switch` journal + first-run migration in controller/service | S | M | W04 |
| P01 | `profiles/0001-local-only-picker.patch` | `profile_picker_ui.cc`, `profile_picker_handler.{h,cc}`, picker `*.css`, `profile_picker_main_view.html.ts`, `profile_picker_app.ts` [U] | — | M | M (WebUI churn) | W01 (strings) |
| P02 | `profiles/0002-app-menu-profiles.patch` | `app_menu_model.cc` | — | S | M | W06 |
| P03 | `profiles/0003-profiles-page.patch` | same registration files as W09 | `ui/webui/orbverse/profiles/*`, `resources/orbverse/profiles/*` | M | M | W09 |
| P04 | `profiles/0004-avatar-button-default.patch` (optional) | `toolbar_view.cc` | — | S | M (3 patches in file) | — |

Totals: 15 Chromium changes (W01–W11, P01–P04: 13 `.patch` files plus 2 `src/`-only changes) + tooling change T0. Calendar estimate: 5–7 weeks of patch work plus 3–5 CI build cycles (~1–2 days each per PLAN §3.9).

Suggested CI cadence: one build after W01–W05 (compile risk of service + session hooks), one after W06–W09 (UI), one after W10–W11 + P01–P04.

---

## 16. Test plan

### 16.1 Unit tests (C++)

Written now, built when CI allows. `chrome/browser/orbverse/workspaces:unit_tests` (gtest, `//base/test`, `//components/sessions`), linked into `unit_tests` [U: `chrome/test/BUILD.gn` hook].
- `workspace_json_unittest.cc`: round-trip internal format; round-trip export (no `navs`); every validation row in §9.3 (oversize, bad JSON, wrong format, newer version, 501 tabs, `javascript:` URL, unknown group key, pinned+grouped, duplicate ids/names, empty names, control chars); upgrade path stub v1→v1.
- `workspace_service_unittest.cc` (with `TestingProfile`): create/rename/delete/undo, ordering, soft-delete expiry, observer calls, cap at 100, store load with missing/corrupt/newer file (renamed aside, no crash).
- Browser tests (later, `browser_tests` is too costly in v1 CI): switch with 3 workspaces; rollback on `beforeunload` cancel; session restore rebind; Incognito excluded.

Running in CI: PLAN §9.1 says full `unit_tests` is too expensive. Feasible variant [U: measure]: at the end of the last relay stage the `out/` dir already has `//base` and `//components/sessions` objects, so `ninja -C out\Default orbverse_workspaces_unittests` (a small standalone `test()` target with only base/sessions/url deps) is mostly incremental. Add as an optional job step behind a workflow input.

### 16.2 Cheap checks on every PR (Linux, no compile)

- `scripts/check_patches.py`: all series apply; every `src/` path absent upstream (§14).
- JSON fixtures: `tests/workspaces/*.json` (valid, invalid, newer-version) validated by a small Python mirror of §9.3 (`scripts/validate_workspaces_json.py`) so the spec and fixtures stay consistent; the same fixtures are used by the C++ tests.
- `mojom`/TS syntax: not checkable without the tree; rely on CI compile.

### 16.3 Smoke test additions (Windows runner, CDP; PLAN §9.2)

1. Launch with a temp `--user-data-dir`; open `chrome://workspaces` (CDP can attach to WebUI targets).
2. Via page DOM: create "A" and "B"; open 5 test pages (`data:`-free local `file://` fixtures or `https://example.com`) in each; switch A→B→A; assert `/json/list` page targets match expected URLs and order.
3. Restart with session restore; assert window rebound (page shows "Current" on the right row) and inactive workspace still listed with right tab count.
4. Export to a path (test-only switch `--orbverse-workspaces-export-path` to bypass the dialog [U: acceptable test hook]); delete; import; assert counts.
5. Memory sample with a 200-tab workspace switched in lazily (Task Manager / `Performance.getMetrics`), record in artifact.

### 16.4 Manual checklist (`docs/TESTING.md`, M2 section)

- [ ] Menu → Workspaces shows Home with a check and tab count; rows are two-line.
- [ ] New workspace card: Enter creates; Esc cancels; empty name disabled.
- [ ] Switch with 20 tabs: only the active tab loads (others show as not loaded until clicked); pinned tabs and groups come back in order with titles/colours.
- [ ] Type into a form, switch away and back: field text restored (on a simple test form).
- [ ] Page with `beforeunload` (test page) blocks switch when "Stay" is chosen; nothing lost.
- [ ] Ctrl+Shift+T after a switch does **not** reopen the previous workspace's tabs.
- [ ] Restart (continue where you left off): each window back in its workspace.
- [ ] Kill the process during a switch (Task Manager) and restart: both workspaces still listed; message shown.
- [ ] Delete current workspace: window switches; Undo works for 8 s; with "Ask before closing" on, a prompt appears.
- [ ] Export, delete all, import: names, tabs, pinned, groups restored; exported file contains no form data.
- [ ] Import a broken file: clear message, nothing changed.
- [ ] Private window: no Workspaces row; `chrome://workspaces` not available.
- [ ] Alt+Shift+1…9 (if enabled) with two keyboard layouts installed: no layout switch.
- [ ] Windows "Show animations" off: no fades; switch is instant.
- [ ] Narrator: menu rows read name + tab count; switch announced.
- [ ] Profiles: picker shows no Google sign-in; Add profile creates a local profile; Private window row opens Incognito; toggle persists; app-menu Profiles row only with 2+ profiles; `chrome://profiles` open/rename/delete with confirm.

---

## 17. Risks

| Risk | Impact | Likelihood | Mitigation |
|---|---|---|---|
| Session code hooks (`session_service_base.cc`, `session_restore.cc`, create params) break silently on rebase | Windows lose their workspace binding after restart | M | Minimal 3–5-line hunks next to the vertical-tabs precedent; smoke test step 3 |
| `beforeunload` / unload handling during switch leaves the strip in a mixed state | Confusing UI, duplicate tabs | M | Insert-then-close + rollback (§6.2); observer-based completion; manual test |
| Saved tab groups inside a workspace interact badly with `SavedTabGroupOnCloseHelper` or saved-group re-linking | Saved group deleted or duplicated | M | [U] item; v1 recreates plain groups; test explicitly; if bad, exclude saved groups from close (leave them open) |
| `SerializedNavigationEntry` pickle format changes across Chromium versions | Old `navs` unreadable after upgrade | L | `url`/`title` fallback; pickle is versioned by the session-restore code which already handles old data |
| App-menu file patched by ungoogled + M1 + W06 + P02 | Frequent rejects | H | Small, separate patches; strict series order; `check_patches.py` on every PR |
| GN/grit wiring (resource ids, paks, binders) wrong | Compile or runtime "page not found" | M | Mirror the `downloads` page wiring exactly; first CI build after W09 dedicated to it |
| Bulk insertion of hundreds of tabs janks the UI | Slow switch | M | Batching (§10.7); lazy loading default |
| Layer-based tab strip fade degrades text rendering | Blurry tab titles | M | Layer only during animation; reduced-motion path; screenshot check |
| Users expect isolation | Privacy surprise | M | Footnote on the page and card; profiles offered as the isolation tool |
| Data loss via disk errors | Workspaces lost | L | Atomic writes; switch blocked if store can't write; `.bak` of last good store kept on load |
| Tooling change (T0) not landed | No way to add new files | M | Do T0 first; small |
| No compile in this environment | Many [U] API details | H | Batch patches; keep the [U] checklist (§18); first CI build early |

---

## 18. Unverified items checklist

Check each in the patch named.

1. [U] `BrowserWindowFeatures` `.cc` path and how a feature reads `BrowserInitState::From(browser)->create_params()` (W04).
2. [U] `EnsureBrowserContextKeyedServiceFactoriesBuilt()` name/location in `chrome_browser_main_extra_parts_profiles.cc` (W03).
3. [U] `TabGroupVisualData` getter names; `components/tab_groups/tab_group_color.h` path (W02/W04).
4. [U] Helper for first non-pinned index in `TabStripModel` (W04).
5. [U] `SavedTabGroupOnCloseHelper` behaviour when a saved group's tabs are closed with `CLOSE_NONE` (W04).
6. [U] Exact `BrowserCollectionObserver` callbacks for window close / shutdown snapshot (W04).
7. [U] `SimpleMenuModel::SetSecondaryLabel` renders as a second line in Views menus on Windows (W06, P02).
8. [U] Lucide icon identifiers (`kOrbLayersIcon` …) from the icon work; fallbacks (W06).
9. [U] `resource_ids.spec` numbers 5430/5450 — regenerate on the tarball (W09, P03).
10. [U] `content::DefaultWebUIConfig::IsWebUIEnabled` override signature; helper to get the window from a WebUI's `WebContents` (W09).
11. [U] `ChromeSelectFilePolicy` path; test hook for export path (W10).
12. [U] `base::JSONReader` Rust backend enabled in this build (W10).
13. [U] `blink::IsRendererDebugURL` (or chrome equivalent) for URL filtering (W02/W10).
14. [U] `base::TimeToValue` helper name (W02).
15. [U] Announcement API name on `ViewAccessibility` in 159 (W08).
16. [V] `TabStrip::StopAnimating()` (public, no argument) and `BrowserView::contents_container()`; `TabStripRegionView` is in `chrome/browser/ui/views/frame/` (W08, checked in round 2).
17. [V] Picker skips profile-type choice when `signInProfileCreationFlowSupported` (or `isBrowserSigninAllowed`) is false (`navigation_mixin.ts`); `chrome::NewIncognitoWindow(Profile*)` in `browser_commands.h` (P01, checked in round 2).
18. [U] `ProfileAttributesStorage` count method and observer names; `SetLocalProfileName` (P02, P03).
19. [U] Alt+Shift+digit vs. Windows input-language hotkey (W05).
20. [U] `prefers-reduced-motion` follows Windows "Show animations" in Blink on Windows 11 (W09).
21. [U] Cost of building a small standalone test target from the relay `out/` dir (§16.1).
22. [U] `chrome/test/BUILD.gn` hook for `unit_tests` deps (W02).

Verified during planning [V] (Chromium 159.0.8154.112 unless stated): `AppMenuModel::Build`, `ProfileSubMenuModel`, `kNumUnboundedMenuTypes`, `IDC_*` free range 54036–57306, Ctrl+Alt DCHECK, `chrome::AddRestoredTab` signature and lazy hidden restore, `SessionService::AddWindowExtraData`, `BuildCommandsForBrowser` extra-data precedent, `CreateRestoredBrowser` extra-data precedent, `BrowserWindowCreateParams` location, `TabCloseTypes` flags, unload-listener path in `TabStripModel::CloseTabs`, `ContentSerializedNavigationBuilder::FromNavigationEntry`, `SerializedNavigationEntry::WriteToPickle`, `gMaxPersistNavigationCount`, `ImportantFileWriter::ScheduleWriteWithBackgroundDataSerializer`, `DataDecoder` has no JSON parser, `gfx::Animation::{ShouldRenderRichAnimation,PrefersReducedMotion}`, `views::AnimationBuilder`, `WidgetFadeAnimator`, `TabStripRegionView`/`BaseTabStripRegionView`, `TabStripInternalsUI` and `downloads` WebUI wiring files, `ChromeURLHosts()`, `ProfilePicker` entry points, `IsBrowserSigninAllowed()` in `profile_picker_ui.cc`, `HandleContinueWithoutAccount`, `kBrowserShowProfilePickerOnStartup`, `webui::DeleteProfileAtPath`, `ProfileSelections::BuildForRegularProfile`; ungoogled patch overlap list (§5).

---

## 19. Open questions for the owner

1. ~~Pinned tabs: per workspace (planned) or shared by all workspaces in a window?~~ **Decided (owner, 2026-12-27): per workspace.** The "Pinned tabs stay in every workspace" option is dropped from v1.
2. Shortcuts: enable Alt+Shift+1…9 and Alt+Shift+PageUp/PageDown by default, or leave unassigned?
3. "Ask before closing a workspace": confirm before **delete** (planned)? Closing a workspace's window never deletes it.
4. New windows (Ctrl+N): start unsaved (planned) or as a new auto-named workspace?
5. Should "Clear browsing data → history" also clear workspaces? Planned: no, and the page footnote could say so.
6. Profiles: OK to remove Guest mode from the picker and menu, and to show initials avatars (design) instead of Chromium's avatar icons?

---

## Implementation status (M2, first pass 2026-12-27, round 2 2026-12-28)

Written against Chromium 159.0.8154.112 sources (headers fetched from the mirror) but **not compiled yet** (CI does that). `scripts/check_patches.py` applies the whole series cleanly; `python3 -m unittest discover -s scripts -p 'test_*.py'` passes (includes the workspaces validator mirror). Pinned tabs are per workspace (owner decision 19.1).

### Patches (`patches/series`, after the adblock block)

| Patch | Plan items | Files changed |
|---|---|---|
| `workspaces/0001-ids-strings.patch` | W01 | `chrome_command_ids.h` (55100–55199), `generated_resources.grd` (`orbverse_workspaces_strings.grdp`) |
| `workspaces/0002-build-and-service.patch` | W02, W03 | `chrome/browser/BUILD.gn` (links the workspaces + views targets), `profiles/BUILD.gn`, `chrome_browser_main_extra_parts_profiles.cc` (factory), `chrome/test/BUILD.gn` (unit tests) |
| `workspaces/0003-commands-shortcuts.patch` | W05 | `browser_command_controller.cc`, `accelerator_table.cc`, `chrome/browser/ui/BUILD.gn` |
| `workspaces/0004-window-controller-session.patch` | W04 | `browser_window_features.{h,cc}`, `browser_window/internal/BUILD.gn`, `session_service_base.cc`, `session_restore.cc`, `sessions/BUILD.gn` |
| `workspaces/0005-webui-page.patch` | W09 (+W10 in `src-overlay`) | `webui_url_constants.{h,cc}`, `chrome_web_ui_configs.cc`, `ui/webui/BUILD.gn`, `chrome_browser_interface_binders_webui_parts_desktop.cc`, `chrome/browser/BUILD.gn`, `resources/BUILD.gn`, `chrome_paks.gni`, `resource_ids.spec` (5430, +20) |
| `profiles/0001-local-only-picker.patch` | P01 (part) | `profile_picker_ui.cc` |
| `workspaces/0006-tab-restore-rebind.patch` | 6.5 (round 2) | `browser_live_tab_context.cc` (window extra data out on close, back to the controller on reopen), `chrome/browser/ui/BUILD.gn` |
| `profiles/0002-profiles-page.patch` | P03 | same registration files as workspaces/0005, grit ids 5450 (+20) |
| `profiles/0003-picker-restyle-private-window.patch` | P01 rest (round 2) | `profile_picker_handler.{h,cc}` ("orbverseLaunchPrivateWindow", "orbLastUsed"), `profile_picker_ui.cc` (string), `webui/signin/BUILD.gn`, picker `profile_picker_main_view.{ts,html.ts,css}`, `profile_card.{html.ts,css}`, `manage_profiles_browser_proxy.ts` |
| `profiles/0004-avatar-button-default.patch` | P04 (round 2) | `toolbar_view.cc` |

New files (`src-overlay/`): `chrome/app/orbverse_workspaces_strings.grdp`; `chrome/browser/orbverse/workspaces/` (`:core` = model, JSON codec, store, service, factory, prefs; `:workspaces` = window controller, commands, UI hooks; `:unit_tests`); `chrome/browser/ui/views/orbverse/workspaces/` (switch animation, name card, crash-recovery message, Workspaces/Profiles submenus); `chrome/browser/ui/webui/orbverse/{workspaces,profiles}/` and `chrome/browser/resources/orbverse/{workspaces,profiles}/`.

### Deviations from the plan

- **Prefs** are registered by `WorkspaceServiceFactory::RegisterProfilePrefs`, not in `browser_prefs.cc` (one shared file fewer). New pref `orbverse.workspaces.shortcuts_enabled` (default **off**); `last_window_workspace` is not registered (the plan does not use it).
- **Session binding:** instead of a new `BrowserWindowCreateParams` field, `session_restore.cc` calls `WorkspaceWindowController::OnWindowRestoredFromSession()` right after it creates the window; the controller applies it in a posted startup task.
- **App menu:** no edit to `app_menu_model.cc`. The views target registers `AddWorkspacesAndProfilesRows` with `AppMenuModel::SetOrbverseWorkspacesProfilesHook()` (ui/0005) from `UpdateWorkspaceCommands()`, which runs for every new window; submenus are handed to `OrbverseAdoptSubMenu()`. Icons `vector_icons::kOrbverseLayersIcon` / `kOrbverseUsersIcon` (ui/0004). Profiles row only with 2+ profiles. **No wiring lines are needed in `app_menu_model.cc`.**
- **Strings file** is `orbverse_workspaces_strings.grdp` (not `orbverse_strings.grdp`) to avoid clashing with other Orbverse string files.
- **Deleting** a workspace never closes or switches tabs: windows showing it become unsaved; Undo rebinds them (plan 10.2 wanted the current window to switch to another workspace).
- **Opening a workspace from an unsaved window** that holds more than a lone new tab opens it in a **new window**, so unsaved tabs are never closed.
- **Create/rename card** uses `ui::DialogModel` + `BubbleDialogModelHost` (subclassing `BubbleDialogDelegateView` is restricted to a friend list in 159), anchored with `ToolbarButtonProvider::GetBubbleAnchor()`. Empty names keep the card open; the live "You already have …" hint and the 150 ms custom fade are not done (default bubble animation).
- **Pickles:** a tab's back/forward list is stored as base64 of a `base::Pickle` (count + `SerializedNavigationEntry::WriteToPickle`, 256 KB per entry).

### Done

W01–W10, P01 (sign-in off, Guest off, strings), P02 (submenu model in the views target), P03. Crash journal written before every switch and cleared at the next start (W11 part); first-run "Home" from the first window (W11). Lazy loading (restored unloaded tabs; when off, 3 tabs every 300 ms). Animations: tab-strip fade 100 ms / fade-in + 8 px glide 180 ms on a temporary layer, skipped when `ShouldRenderRichAnimation()` is false or reduced motion is on; page rows/messages with CSS transitions and `prefers-reduced-motion`. Accessibility: menu accessible names "Home, 5 tabs", polite announcements after switch/rollback, list semantics, `aria-current`, labelled toggles, `role=status` messages, Alt+Shift+Up/Down reorder, F2 rename.

Round 2 (2026-12-28):
- **P01 rest** (`profiles/0003`): picker restyled to `ProfilePicker.png` (400-wide card, `pop`, radius 18, initials avatars on the nine group hues, two-line rows with "Last used today / yesterday / N days ago / date", Lucide icons, switch only, 180 ms card fade, reduced-motion and forced-colours rules). "Private window" row → `ProfilePickerHandler::HandleLaunchPrivateWindow` loads the last used (or first unlocked) profile and calls `chrome::NewIncognitoWindow` (`chrome::NewEmptyWindow` when `IncognitoModePrefs::IsIncognitoAllowed` is false), then hides the picker. [V 17]: the profile-type choice step is skipped — `navigation_mixin.ts` goes straight to `LOCAL_PROFILE_CUSTOMIZATION` when `signInProfileCreationFlowSupported` is false (profiles/0001). Renaming and the card menu are hidden in the picker (they live on `orbverse://profiles`).
- **P04** (`profiles/0004`): regular windows hide the toolbar profile button while there is one profile; `--show-avatar-button` still wins.
- **Crash recovery** (10.1): the restored window that may have been switching is held (no snapshots, no switches) until `ResolvePendingSwitch()` runs 1 s after startup, once per profile; it binds the window to the workspace whose saved tabs it overlaps most (URL multiset; ties keep the old binding), clears the journal and shows the browser message under the menu button ("Orbverse closed while switching workspaces" / "Home and Work are saved." / OK) via `ShowWorkspaceRecoveredMessage()` (DialogModel bubble on `AppMenuControl::GetAnchor()`).
- **Rollback re-creates tab groups**: closed tabs go back into their old group id; a group whose tabs were all closed comes back with its title, colour and collapsed state.
- **Batched insertion** (10.7): more than 100 tabs → 50 per task while the strip is faded out; the switch cannot finish before the last batch. A window that starts closing mid-switch abandons the switch (journal kept); if a page cancels the close, the window stays in its old workspace.
- **Animations** (12): page-area crossfade 1 → 0.85 → 1 (70 ms each way, not in fullscreen); `TabStrip::StopAnimating()` before the fade-in so bulk inserts don't ripple. Fixed: `tab_strip_region_view.h` is in `ui/views/frame/` in 159; the abort handle is now taken before the first sequence block.
- **Ctrl+Shift+T on a closed window** (6.5, `workspaces/0006`): the workspace id travels in the closed-window entry's extra data and rebinds the reopened window when no other window shows the workspace.
- **Validator mirror** (16.2): `scripts/validate_workspaces_json.py` + `scripts/test_validate_workspaces_json.py`, fixtures and hand-worked expectations in `scripts/testdata/workspaces/` (16 files). It also fails when the C++ limits, colour names or debug hosts change without the mirror.
- **Normalize() fix**: the active tab now follows its tab when pinned tabs are moved first (imports listing a pinned tab after the active one activated the wrong tab); new C++ unit test.
- **Docs**: `docs/TESTING.md` (cheap checks, smoke-test steps 16.3, manual checklist 16.4 incl. round-2 items).

### Remaining

1. Compile in CI and fix what the compiler finds (see hotspots below).
2. `scripts/smoke_test.py` itself does not exist yet (PLAN 9.2, other lane); the M2 steps are written in `docs/TESTING.md` 2.1. Export/import are manual (no test-only path switch).
3. ~~Opening a workspace in a **new** window inserts all tabs at once~~: batched since round 3 (see below).
4. Tabs whose unload dialog is still open when another page cancels may still close later (rollback only re-creates what is already gone at that moment).
5. ~~The profile button does not appear in already open windows when a second profile is added~~: fixed in round 3 (see below).
6. The C++ unit tests do not read the JSON fixtures (they are outside the Chromium tree); the fixtures are checked by the Python mirror only.
7. Owner questions still open (defaults kept): shortcuts off (19.2), "Ask before closing" = confirm delete (19.3), new windows start unsaved (19.4), Clear browsing data keeps workspaces (19.5), Guest removed from the picker and menu, initials avatars (19.6).

### Round 3 (2026-12-28)

- **Batched open in a new window** (10.7): `LoadIntoEmptyWindow()` inserts a workspace with more than 100 tabs 50 per task (`ContinueLoadIntoEmptyWindow()`), like a switch. The window is bound at once (no second window can open the same workspace); snapshots, switches and the destructor's save wait for the last batch (`load_job_`), so a half-filled window is never saved over the workspace. Closing the window pauses the batches without saving; if a page keeps the window open (`CloseAllTabsStopped`, canceled), they continue.
- **Profile button in open windows** (P04): `orbverse_avatar_button_updater.cc` (views target) observes `ProfileAttributesStorage` (added/removed) and shows or hides the toolbar profile button of every open regular window with the same rule as profiles/0004 (2+ profiles and `AvatarToolbarButtonInterface::CanShowForProfile`); nothing happens when `--show-avatar-button` is given. Started from `RegisterAppMenuSection()`; stops observing on `OnProfileManagerDestroying()`. New deps of the views target: `//chrome/browser/ui/views/toolbar`, `//chrome/browser/ui/views/profiles:avatar_toolbar_button`.
- **Type-aware ESLint on** for orbverse://workspaces and orbverse://profiles (docs/M1-IMPLEMENTATION.md "Round 5 (WebUI)"): icon helpers inlined, `onConfirmCancel_` / `onConfirmCancelClick_` / `onConfirmDeleteClick_`, `onNewBlur_`.
- Still open: 4 (tabs whose unload dialog is still open when another page cancels may close later), 6 (C++ unit tests do not read the JSON fixtures; the fixtures stay outside the Chromium tree and are checked by the Python mirror), 7 (owner questions; defaults kept).

### Compile-risk hotspots

- **GN cycles / missing deps:** `//chrome/browser/orbverse/workspaces` is depended on by `browser_window/internal`, `sessions:impl`, `browser_command_controller_impl` and `profiles_extra_parts_impl`, and itself depends only on header targets (`ui:browser_tabrestore`, `ui/tabs:tab_strip`, `ui/browser_window:create_browser_window`, `sessions`, `primitives`). Some includes are `// nogncheck` without a dep (`app_menu_model.h`, `profile_picker.h`, `profile_helper.h`).
- **WebUI/grit:** `build_webui` with `grd_prefix` `orbverse_workspaces`/`orbverse_profiles` must produce `chrome/grit/orbverse_*_resources{,_map}.h`, `kOrbverse*Resources`, `IDR_ORBVERSE_*_*_HTML` and `orbverse_*_resources.pak`; resource ids 5430/5450 assume nothing else was added after 5370 (re-run `tools/grit/grit/tool/update_resource_ids` if grit complains). The TS assumes the classic mojo bindings (`PageCallbackRouter`, `PageHandlerRemote`, `PageHandlerFactory.getRemote()`) and `accessor` Lit properties.
- **APIs:** `chrome::AddRestoredTab` (15 args), `TabStripModel::CloseWebContents/ChangeTabGroupVisuals/GetIndexOfTab`, `WebContentsObserver::BeforeUnloadFired`, `CreateBrowserWindow(params, callback)`, `ToolbarButtonProvider::From/GetBubbleAnchor`, `BubbleDialogModelHost`, `views::AnimationBuilder` with layer targets, `SelectFileDialog` + `ChromeSelectFilePolicy` (`chrome/browser/ui/select_file_policy/`), `base::DictValue/ListValue` (no `Value::Dict` in 159), `ProfileAttributesStorageObserver`, `webui::DeleteProfileAtPath`.
- **Round 2:** `browser_live_tab_context_impl` now depends on `//chrome/browser/orbverse/workspaces`; `webui/signin:profile_impl` on `//chrome/browser/prefs`, `//chrome/browser/ui:browser_commands`, `//base:i18n`; the views target on `//chrome/browser/ui/views/frame`, `ui/views/tabs:tab_strip`, `ui/views/toolbar:app_menu_control` (check for cycles first if GN complains). APIs: `ProfileManager::LoadProfileByPath`, `GetLastUsedProfileDir`, `IncognitoModePrefs::IsIncognitoAllowed`, `chrome::NewIncognitoWindow/NewEmptyWindow`, `ProfilePicker::Hide`, `base::TimeFormatShortDate`, `AppMenuControl::GetAnchor`, `views::AsViewClass<TabStripRegionView/TabStrip>`, `TabStrip::StopAnimating`, `BrowserView::contents_container`, `AnimationSequenceBlock::At`. Picker TS: `orbLastUsed?` is optional so test proxies and `createDummyProfileState` still type-check; the new row uses `chrome.send` directly (no proxy interface change).
- **Behaviour to verify on Windows:** Alt+Shift+digit vs. the input-language hotkey [U 19]; disabled accelerators reaching pages; `UnloadWatcher` rollback; bulk restore of hundreds of tabs.

### Merge notes

- Series blocks `# orbverse/workspaces` and `# orbverse/profiles` are appended after `# orbverse/adblock`. Shared files with other lanes: `generated_resources.grd` (security/0006, ui/0005), `chrome/browser/BUILD.gn` (security, adblock), `chrome_command_ids.h`. Hunks are small; re-run `check_patches.py` after merging.
- `workspace_commands.cc` uses `chrome::kChromeUIOrbverseProfilesURL` from profiles/0002, so both blocks must stay together.
- Other Orbverse features should take command ids from 55000–55099 and grit ids outside 5430–5469.
- Round 2: `orbverse/workspaces/0006` follows 0005; `orbverse/profiles/0003` and `0004` follow 0002. `profiles/0004` edits the `toolbar_view.cc` hunk of ungoogled's `add-flag-to-show-avatar-button.patch` (context also overlaps `omnibox/0001`, which comes earlier in the series). `profiles/0003` is the only Orbverse patch on the picker files. New strings are in `src-overlay/chrome/app/orbverse_workspaces_strings.grdp` (this lane's file). `docs/TESTING.md` is new; other areas should add their own sections.
