// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_ENTRY_H_
#define CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_ENTRY_H_

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "base/time/time.h"
#include "base/values.h"
#include "components/tab_groups/tab_group_color.h"
#include "url/gurl.h"

// In-memory model and file format of the Orbverse tab archive
// (docs/TAB-ARCHIVE.md "Storage"). An archived tab is what is needed to show
// it in the archive panel and to open it again: address, title, a small
// favicon, when it was last used, when it was archived, the workspace it
// belonged to and its group's name and colour. No back/forward list: a
// reopened tab starts at the archived address.
namespace orbverse::tab_archive {

// The archive keeps the newest kMaxEntries tabs of a profile (all
// workspaces together); older ones are dropped when new tabs come in.
inline constexpr size_t kMaxEntries = 500;
// Favicons bigger than this (PNG bytes) are not stored; the row then shows
// the generic globe.
inline constexpr size_t kMaxFaviconBytes = 8 * 1024;
inline constexpr size_t kMaxTitleLength = 1024;
inline constexpr size_t kMaxUrlLength = 8 * 1024;
inline constexpr int kStoreVersion = 1;

struct ArchivedTab {
  ArchivedTab();
  ArchivedTab(const ArchivedTab&);
  ArchivedTab(ArchivedTab&&);
  ArchivedTab& operator=(const ArchivedTab&);
  ArchivedTab& operator=(ArchivedTab&&);
  ~ArchivedTab();

  // Random UUID, unique in the archive.
  std::string id;
  GURL url;
  std::u16string title;
  // PNG bytes of the 16 px favicon at 1x. May be empty.
  std::string favicon_png;
  base::Time last_active;
  base::Time archived;
  // Lowercase UUID of the workspace the tab was in, or "" for a window that
  // is not saved to a workspace. The panel shows only the entries of the
  // window's workspace.
  std::string workspace_id;
  // Name and colour of the tab's group when it was archived; empty / unset
  // for ungrouped tabs.
  std::u16string group_title;
  std::optional<tab_groups::TabGroupColorId> group_color;
};

struct ArchiveData {
  ArchiveData();
  ArchiveData(ArchiveData&&);
  ArchiveData& operator=(ArchiveData&&);
  ~ArchiveData();

  // Newest first.
  std::vector<ArchivedTab> tabs;
  // Per workspace id: when its archive panel was last opened. Entries
  // archived later make the button show its dot.
  std::map<std::string, base::Time> seen;
};

// {"version": 1, "tabs": [...], "seen": {"<workspace id>": "<time>"}}.
base::DictValue ArchiveToValue(const ArchiveData& data);
// Returns nullopt for a file from a newer Orbverse or one that is not an
// archive at all. Damaged entries are skipped, the rest is kept.
std::optional<ArchiveData> ArchiveFromValue(const base::Value& value);

base::DictValue TabToValue(const ArchivedTab& tab);
// Returns nullopt when the entry has no usable address or id.
std::optional<ArchivedTab> TabFromValue(const base::DictValue& value);

// Sorts newest archived first and keeps at most kMaxEntries, and at most one
// entry per id.
void Normalize(std::vector<ArchivedTab>& tabs);

// Panel sections (docs/TAB-ARCHIVE.md "Panel"): by the local calendar day the
// tab was archived on.
enum class DayBucket { kToday, kYesterday, kEarlier };
DayBucket GetDayBucket(base::Time archived, base::Time now);

// The host as rows show it: "www." stripped; for file: URLs the file name.
std::u16string GetDisplayHost(const GURL& url);

// Case-insensitive match of every word of `query` against the title and the
// address. An empty query matches everything.
bool MatchesQuery(const ArchivedTab& tab, std::u16string_view query);

}  // namespace orbverse::tab_archive

#endif  // CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_ENTRY_H_
