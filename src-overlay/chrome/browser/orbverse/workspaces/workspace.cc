// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/workspaces/workspace.h"

#include <algorithm>
#include <array>
#include <numeric>
#include <set>
#include <utility>
#include <vector>

#include "base/strings/string_util.h"

namespace orbverse::workspaces {

namespace {

struct ColorName {
  tab_groups::TabGroupColorId color;
  std::string_view name;
};

constexpr std::array<ColorName, 9> kColorNames = {{
    {tab_groups::TabGroupColorId::kGrey, "grey"},
    {tab_groups::TabGroupColorId::kBlue, "blue"},
    {tab_groups::TabGroupColorId::kRed, "red"},
    {tab_groups::TabGroupColorId::kYellow, "yellow"},
    {tab_groups::TabGroupColorId::kGreen, "green"},
    {tab_groups::TabGroupColorId::kPink, "pink"},
    {tab_groups::TabGroupColorId::kPurple, "purple"},
    {tab_groups::TabGroupColorId::kCyan, "cyan"},
    {tab_groups::TabGroupColorId::kOrange, "orange"},
}};

bool IsControlCharacter(char16_t c) {
  return c < 0x20 || (c >= 0x7f && c <= 0x9f) || c == 0x2028 || c == 0x2029;
}

bool IsLeadSurrogate(char16_t c) {
  return c >= 0xd800 && c <= 0xdbff;
}

std::u16string SanitizeText(std::u16string_view text, size_t max_length) {
  std::u16string out;
  out.reserve(std::min(text.size(), max_length));
  for (char16_t c : text) {
    if (!IsControlCharacter(c)) {
      out.push_back(c);
    }
  }
  std::u16string trimmed(base::TrimWhitespace(out, base::TRIM_ALL));
  if (trimmed.size() > max_length) {
    trimmed.resize(max_length);
    if (!trimmed.empty() && IsLeadSurrogate(trimmed.back())) {
      trimmed.pop_back();
    }
    trimmed = std::u16string(base::TrimWhitespace(trimmed, base::TRIM_TRAILING));
  }
  return trimmed;
}

}  // namespace

WorkspaceTab::WorkspaceTab() = default;
WorkspaceTab::WorkspaceTab(const WorkspaceTab&) = default;
WorkspaceTab::WorkspaceTab(WorkspaceTab&&) = default;
WorkspaceTab& WorkspaceTab::operator=(const WorkspaceTab&) = default;
WorkspaceTab& WorkspaceTab::operator=(WorkspaceTab&&) = default;
WorkspaceTab::~WorkspaceTab() = default;

Workspace::Workspace() = default;
Workspace::Workspace(const Workspace&) = default;
Workspace::Workspace(Workspace&&) = default;
Workspace& Workspace::operator=(const Workspace&) = default;
Workspace& Workspace::operator=(Workspace&&) = default;
Workspace::~Workspace() = default;

std::string_view ColorToString(tab_groups::TabGroupColorId color) {
  for (const ColorName& entry : kColorNames) {
    if (entry.color == color) {
      return entry.name;
    }
  }
  return kColorNames[0].name;
}

std::optional<tab_groups::TabGroupColorId> ColorFromString(
    std::string_view name) {
  for (const ColorName& entry : kColorNames) {
    if (entry.name == name) {
      return entry.color;
    }
  }
  return std::nullopt;
}

std::string_view LazyLoadToString(Workspace::LazyLoad lazy_load) {
  switch (lazy_load) {
    case Workspace::LazyLoad::kOn:
      return "on";
    case Workspace::LazyLoad::kOff:
      return "off";
    case Workspace::LazyLoad::kInherit:
      return "inherit";
  }
  return "inherit";
}

Workspace::LazyLoad LazyLoadFromString(std::string_view name) {
  if (name == "on") {
    return Workspace::LazyLoad::kOn;
  }
  if (name == "off") {
    return Workspace::LazyLoad::kOff;
  }
  return Workspace::LazyLoad::kInherit;
}

std::u16string SanitizeName(std::u16string_view name) {
  return SanitizeText(name, kMaxNameLength);
}

std::u16string SanitizeTitle(std::u16string_view title) {
  return SanitizeText(title, kMaxTitleLength);
}

size_t CountUsedGroups(const Workspace& workspace) {
  std::set<std::string> used;
  for (const WorkspaceTab& tab : workspace.tabs) {
    if (tab.group_key) {
      used.insert(*tab.group_key);
    }
  }
  size_t count = 0;
  for (const WorkspaceGroup& group : workspace.groups) {
    if (used.contains(group.key)) {
      ++count;
    }
  }
  return count;
}

void Normalize(Workspace& workspace) {
  // Pinned tabs first, keeping relative order; the active tab stays the
  // same tab.
  if (!workspace.tabs.empty()) {
    const size_t old_active = static_cast<size_t>(
        std::clamp(workspace.active_tab_index, 0,
                   static_cast<int>(workspace.tabs.size()) - 1));
    std::vector<size_t> order(workspace.tabs.size());
    std::iota(order.begin(), order.end(), size_t{0});
    std::stable_partition(order.begin(), order.end(),
                          [&workspace](size_t index) {
                            return workspace.tabs[index].pinned;
                          });
    std::vector<WorkspaceTab> sorted;
    sorted.reserve(order.size());
    for (size_t position = 0; position < order.size(); ++position) {
      if (order[position] == old_active) {
        workspace.active_tab_index = static_cast<int>(position);
      }
      sorted.push_back(std::move(workspace.tabs[order[position]]));
    }
    workspace.tabs = std::move(sorted);
  }
  if (workspace.tabs.size() > kMaxTabsPerWorkspace) {
    workspace.tabs.resize(kMaxTabsPerWorkspace);
  }

  // Unique group keys, capped.
  std::set<std::string> keys;
  std::vector<WorkspaceGroup> groups;
  for (WorkspaceGroup& group : workspace.groups) {
    if (group.key.empty() || keys.contains(group.key) ||
        groups.size() >= kMaxGroupsPerWorkspace) {
      continue;
    }
    keys.insert(group.key);
    group.title = SanitizeTitle(group.title);
    groups.push_back(std::move(group));
  }

  for (WorkspaceTab& tab : workspace.tabs) {
    if (tab.pinned || (tab.group_key && !keys.contains(*tab.group_key))) {
      tab.group_key.reset();
    }
    if (tab.navigations.empty()) {
      tab.current_navigation_index = 0;
    } else {
      tab.current_navigation_index =
          std::clamp(tab.current_navigation_index, 0,
                     static_cast<int>(tab.navigations.size()) - 1);
    }
  }
  // Tabs of one group must be next to each other, as in a tab strip. A tab
  // whose group already ended earlier in the list loses its group.
  std::set<std::string> closed;
  std::optional<std::string> open;
  for (WorkspaceTab& tab : workspace.tabs) {
    if (open && tab.group_key != open) {
      closed.insert(*open);
      open.reset();
    }
    if (tab.group_key) {
      if (closed.contains(*tab.group_key)) {
        tab.group_key.reset();
      } else {
        open = tab.group_key;
      }
    }
  }

  std::set<std::string> used;
  for (const WorkspaceTab& tab : workspace.tabs) {
    if (tab.group_key) {
      used.insert(*tab.group_key);
    }
  }
  std::erase_if(groups, [&used](const WorkspaceGroup& group) {
    return !used.contains(group.key);
  });
  workspace.groups = std::move(groups);

  if (workspace.tabs.empty()) {
    workspace.active_tab_index = 0;
  } else {
    workspace.active_tab_index =
        std::clamp(workspace.active_tab_index, 0,
                   static_cast<int>(workspace.tabs.size()) - 1);
  }
  workspace.name = SanitizeName(workspace.name);
}

sessions::SerializedNavigationEntry MakeNavigationEntry(
    const GURL& url,
    const std::u16string& title) {
  sessions::SerializedNavigationEntry entry;
  entry.set_index(0);
  entry.set_virtual_url(url);
  entry.set_original_request_url(url);
  entry.set_title(title);
  return entry;
}

}  // namespace orbverse::workspaces
