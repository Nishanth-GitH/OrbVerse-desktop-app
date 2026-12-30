// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/tab_archive/tab_archive_entry.h"

#include <algorithm>
#include <set>
#include <utility>

#include "base/base64.h"
#include "base/i18n/case_conversion.h"
#include "base/json/values_util.h"
#include "base/strings/string_split.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "chrome/browser/orbverse/workspaces/workspace.h"
#include "url/url_constants.h"

namespace orbverse::tab_archive {

namespace {

constexpr char kVersionKey[] = "version";
constexpr char kTabsKey[] = "tabs";
constexpr char kSeenKey[] = "seen";
constexpr char kIdKey[] = "id";
constexpr char kUrlKey[] = "url";
constexpr char kTitleKey[] = "title";
constexpr char kFaviconKey[] = "favicon";
constexpr char kLastActiveKey[] = "last_active";
constexpr char kArchivedKey[] = "archived";
constexpr char kWorkspaceKey[] = "workspace";
constexpr char kGroupTitleKey[] = "group_title";
constexpr char kGroupColorKey[] = "group_color";

// Ids are UUIDs (36 characters); anything much longer is not ours.
constexpr size_t kMaxIdLength = 64;

std::u16string CleanTitle(std::u16string_view title) {
  std::u16string clean;
  base::TrimWhitespace(std::u16string(title), base::TRIM_ALL, &clean);
  if (clean.size() > kMaxTitleLength) {
    clean.resize(kMaxTitleLength);
  }
  return clean;
}

}  // namespace

ArchivedTab::ArchivedTab() = default;
ArchivedTab::ArchivedTab(const ArchivedTab&) = default;
ArchivedTab::ArchivedTab(ArchivedTab&&) = default;
ArchivedTab& ArchivedTab::operator=(const ArchivedTab&) = default;
ArchivedTab& ArchivedTab::operator=(ArchivedTab&&) = default;
ArchivedTab::~ArchivedTab() = default;

ArchiveData::ArchiveData() = default;
ArchiveData::ArchiveData(ArchiveData&&) = default;
ArchiveData& ArchiveData::operator=(ArchiveData&&) = default;
ArchiveData::~ArchiveData() = default;

base::DictValue TabToValue(const ArchivedTab& tab) {
  base::DictValue dict;
  dict.Set(kIdKey, tab.id);
  dict.Set(kUrlKey, tab.url.spec());
  dict.Set(kTitleKey, tab.title);
  if (!tab.favicon_png.empty() && tab.favicon_png.size() <= kMaxFaviconBytes) {
    dict.Set(kFaviconKey, base::Base64Encode(tab.favicon_png));
  }
  dict.Set(kLastActiveKey, base::TimeToValue(tab.last_active));
  dict.Set(kArchivedKey, base::TimeToValue(tab.archived));
  if (!tab.workspace_id.empty()) {
    dict.Set(kWorkspaceKey, tab.workspace_id);
  }
  if (tab.group_color) {
    dict.Set(kGroupTitleKey, tab.group_title);
    dict.Set(kGroupColorKey,
             std::string(workspaces::ColorToString(*tab.group_color)));
  }
  return dict;
}

std::optional<ArchivedTab> TabFromValue(const base::DictValue& dict) {
  const std::string* id = dict.FindString(kIdKey);
  const std::string* url = dict.FindString(kUrlKey);
  if (!id || id->empty() || id->size() > kMaxIdLength || !url ||
      url->size() > kMaxUrlLength) {
    return std::nullopt;
  }
  ArchivedTab tab;
  tab.id = *id;
  tab.url = GURL(*url);
  if (!tab.url.is_valid()) {
    return std::nullopt;
  }
  if (const std::string* title = dict.FindString(kTitleKey)) {
    tab.title = CleanTitle(base::UTF8ToUTF16(*title));
  }
  if (const std::string* favicon = dict.FindString(kFaviconKey)) {
    std::string png;
    if (base::Base64Decode(*favicon, &png) && png.size() <= kMaxFaviconBytes) {
      tab.favicon_png = std::move(png);
    }
  }
  tab.last_active =
      base::ValueToTime(dict.Find(kLastActiveKey)).value_or(base::Time());
  tab.archived = base::ValueToTime(dict.Find(kArchivedKey)).value_or(base::Time());
  if (const std::string* workspace = dict.FindString(kWorkspaceKey)) {
    if (workspace->size() <= kMaxIdLength) {
      tab.workspace_id = *workspace;
    }
  }
  if (const std::string* color = dict.FindString(kGroupColorKey)) {
    tab.group_color = workspaces::ColorFromString(*color);
    if (tab.group_color) {
      if (const std::string* title = dict.FindString(kGroupTitleKey)) {
        tab.group_title = CleanTitle(base::UTF8ToUTF16(*title));
      }
    }
  }
  return tab;
}

base::DictValue ArchiveToValue(const ArchiveData& data) {
  base::DictValue root;
  root.Set(kVersionKey, kStoreVersion);
  base::ListValue tabs;
  for (const ArchivedTab& tab : data.tabs) {
    tabs.Append(TabToValue(tab));
  }
  root.Set(kTabsKey, std::move(tabs));
  base::DictValue seen;
  for (const auto& [workspace, time] : data.seen) {
    // "" (windows without a workspace) is a valid key.
    seen.Set(workspace, base::TimeToValue(time));
  }
  root.Set(kSeenKey, std::move(seen));
  return root;
}

std::optional<ArchiveData> ArchiveFromValue(const base::Value& value) {
  const base::DictValue* root = value.GetIfDict();
  if (!root) {
    return std::nullopt;
  }
  const std::optional<int> version = root->FindInt(kVersionKey);
  if (!version || *version < 1 || *version > kStoreVersion) {
    return std::nullopt;
  }
  ArchiveData data;
  if (const base::ListValue* tabs = root->FindList(kTabsKey)) {
    for (const base::Value& item : *tabs) {
      const base::DictValue* dict = item.GetIfDict();
      if (!dict) {
        continue;
      }
      if (std::optional<ArchivedTab> tab = TabFromValue(*dict)) {
        data.tabs.push_back(std::move(*tab));
      }
    }
  }
  if (const base::DictValue* seen = root->FindDict(kSeenKey)) {
    for (const auto [workspace, time] : *seen) {
      if (std::optional<base::Time> parsed = base::ValueToTime(time)) {
        data.seen[workspace] = *parsed;
      }
    }
  }
  Normalize(data.tabs);
  return data;
}

void Normalize(std::vector<ArchivedTab>& tabs) {
  std::stable_sort(tabs.begin(), tabs.end(),
                   [](const ArchivedTab& a, const ArchivedTab& b) {
                     return a.archived > b.archived;
                   });
  std::set<std::string> ids;
  std::vector<ArchivedTab> kept;
  kept.reserve(std::min(tabs.size(), kMaxEntries));
  for (ArchivedTab& tab : tabs) {
    if (kept.size() >= kMaxEntries) {
      break;
    }
    if (!ids.insert(tab.id).second) {
      continue;
    }
    kept.push_back(std::move(tab));
  }
  tabs = std::move(kept);
}

DayBucket GetDayBucket(base::Time archived, base::Time now) {
  const base::Time today = now.LocalMidnight();
  if (archived >= today) {
    return DayBucket::kToday;
  }
  // Midnight of the previous local day. Going back 12 hours from midnight
  // stays on the previous day also across a daylight saving change.
  const base::Time yesterday = (today - base::Hours(12)).LocalMidnight();
  if (archived >= yesterday) {
    return DayBucket::kYesterday;
  }
  return DayBucket::kEarlier;
}

std::u16string GetDisplayHost(const GURL& url) {
  if (url.SchemeIsFile()) {
    const std::string path = url.ExtractFileName();
    return base::UTF8ToUTF16(path.empty() ? url.path() : path);
  }
  std::string host(url.host());
  if (base::StartsWith(host, "www.")) {
    host = host.substr(4);
  }
  if (host.empty()) {
    return base::UTF8ToUTF16(url.possibly_invalid_spec());
  }
  return base::UTF8ToUTF16(host);
}

bool MatchesQuery(const ArchivedTab& tab, std::u16string_view query) {
  const std::u16string folded_query = base::i18n::FoldCase(query);
  const std::vector<std::u16string_view> words = base::SplitStringPiece(
      folded_query, base::kWhitespaceUTF16, base::TRIM_WHITESPACE,
      base::SPLIT_WANT_NONEMPTY);
  if (words.empty()) {
    return true;
  }
  const std::u16string haystack =
      base::i18n::FoldCase(tab.title) + u" " +
      base::i18n::FoldCase(base::UTF8ToUTF16(tab.url.possibly_invalid_spec()));
  for (std::u16string_view word : words) {
    if (haystack.find(word) == std::u16string::npos) {
      return false;
    }
  }
  return true;
}

}  // namespace orbverse::tab_archive
