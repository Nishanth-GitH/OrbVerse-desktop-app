// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_H_
#define CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_H_

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "base/time/time.h"
#include "base/uuid.h"
#include "components/sessions/core/serialized_navigation_entry.h"
#include "components/tab_groups/tab_group_color.h"
#include "url/gurl.h"

// In-memory model of Orbverse workspaces (docs/WORKSPACES-PROFILES-PLAN.md
// 4.2). A workspace is a named, saved set of tabs of one profile: tab order,
// pinned tabs, tab groups, the active tab and each tab's back/forward list
// (including PageState, so form fields and scroll come back like after a
// session restore). Pinned tabs belong to the workspace (owner decision,
// plan 19.1).
namespace orbverse::workspaces {

inline constexpr size_t kMaxNameLength = 64;
inline constexpr size_t kMaxWorkspaces = 100;
inline constexpr size_t kMaxTabsPerWorkspace = 500;
inline constexpr size_t kMaxTitleLength = 1024;
inline constexpr size_t kMaxGroupsPerWorkspace = 100;

struct WorkspaceGroup {
  // "g0", "g1"... unique inside one workspace.
  std::string key;
  std::u16string title;
  tab_groups::TabGroupColorId color = tab_groups::TabGroupColorId::kGrey;
  bool collapsed = false;
};

struct WorkspaceTab {
  WorkspaceTab();
  WorkspaceTab(const WorkspaceTab&);
  WorkspaceTab(WorkspaceTab&&);
  WorkspaceTab& operator=(const WorkspaceTab&);
  WorkspaceTab& operator=(WorkspaceTab&&);
  ~WorkspaceTab();

  // URL and title of the current entry. Kept outside `navigations` so lists
  // can be shown without unpickling and so a tab can still be restored if a
  // future Chromium cannot read an old pickle (plan 4.3, 10).
  GURL url;
  std::u16string title;

  // Back/forward list as session restore stores it. May be empty (imported
  // tabs, or a pickle that could not be read): the tab is then restored from
  // `url`.
  std::vector<sessions::SerializedNavigationEntry> navigations;
  int current_navigation_index = 0;

  bool pinned = false;
  // WorkspaceGroup::key. Never set for pinned tabs.
  std::optional<std::string> group_key;
  base::Time last_active;
};

struct Workspace {
  enum class LazyLoad { kInherit, kOn, kOff };

  Workspace();
  Workspace(const Workspace&);
  Workspace(Workspace&&);
  Workspace& operator=(const Workspace&);
  Workspace& operator=(Workspace&&);
  ~Workspace();

  base::Uuid id;
  std::u16string name;
  tab_groups::TabGroupColorId color = tab_groups::TabGroupColorId::kGrey;
  // Strip order; pinned tabs first.
  std::vector<WorkspaceTab> tabs;
  std::vector<WorkspaceGroup> groups;
  int active_tab_index = 0;
  // Overrides the profile pref orbverse.workspaces.lazy_load.
  LazyLoad lazy_load = LazyLoad::kInherit;
  base::Time created;
  base::Time modified;
  base::Time last_opened;
};

// Written before a switch closes any tab and cleared when it ends (crash
// journal, plan 10.1).
struct PendingSwitch {
  base::Uuid from;
  base::Uuid to;
  base::Time started;
};

// "grey", "blue"... (the nine tab-group hues). Unknown names give nullopt.
std::string_view ColorToString(tab_groups::TabGroupColorId color);
std::optional<tab_groups::TabGroupColorId> ColorFromString(
    std::string_view name);

std::string_view LazyLoadToString(Workspace::LazyLoad lazy_load);
Workspace::LazyLoad LazyLoadFromString(std::string_view name);

// Trims white space, removes control characters and cuts the name to
// kMaxNameLength UTF-16 units (without splitting a surrogate pair). May
// return an empty string.
std::u16string SanitizeName(std::u16string_view name);

// Same rules for tab and group titles, with kMaxTitleLength.
std::u16string SanitizeTitle(std::u16string_view title);

// Number of groups that at least one tab of `workspace` refers to.
size_t CountUsedGroups(const Workspace& workspace);

// Makes `workspace` self-consistent: drops tabs over kMaxTabsPerWorkspace,
// pinned tabs first, removes group references from pinned tabs and to
// unknown keys, drops unused or duplicate groups and clamps
// `active_tab_index` and every tab's `current_navigation_index`.
void Normalize(Workspace& workspace);

// A one-entry back/forward list for `url` (imported tabs, unreadable
// pickles).
sessions::SerializedNavigationEntry MakeNavigationEntry(
    const GURL& url,
    const std::u16string& title);

}  // namespace orbverse::workspaces

#endif  // CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_H_
