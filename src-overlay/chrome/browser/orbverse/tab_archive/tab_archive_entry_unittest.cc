// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/tab_archive/tab_archive_entry.h"

#include <string>

#include "base/strings/string_number_conversions.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "url/gurl.h"

namespace orbverse::tab_archive {
namespace {

ArchivedTab MakeTab(int n, base::Time archived) {
  ArchivedTab tab;
  tab.id = "id-" + base::NumberToString(n);
  tab.url = GURL("https://www.example.com/" + base::NumberToString(n));
  tab.title = u"Page";
  tab.archived = archived;
  tab.last_active = archived - base::Days(1);
  return tab;
}

TEST(TabArchiveEntryTest, RoundTrip) {
  ArchiveData data;
  ArchivedTab tab = MakeTab(1, base::Time::Now());
  tab.favicon_png = std::string("\x89PNG\r\n", 6);
  tab.workspace_id = "0f6a1d7e-0000-4000-8000-000000000001";
  tab.group_title = u"Work";
  tab.group_color = tab_groups::TabGroupColorId::kBlue;
  data.tabs.push_back(tab);
  data.seen[""] = base::Time::Now();

  std::optional<ArchiveData> back =
      ArchiveFromValue(base::Value(ArchiveToValue(data)));
  ASSERT_TRUE(back);
  ASSERT_EQ(1u, back->tabs.size());
  EXPECT_EQ(tab.id, back->tabs[0].id);
  EXPECT_EQ(tab.url, back->tabs[0].url);
  EXPECT_EQ(tab.favicon_png, back->tabs[0].favicon_png);
  EXPECT_EQ(tab.workspace_id, back->tabs[0].workspace_id);
  EXPECT_EQ(u"Work", back->tabs[0].group_title);
  EXPECT_EQ(tab_groups::TabGroupColorId::kBlue, back->tabs[0].group_color);
  EXPECT_EQ(1u, back->seen.size());
}

TEST(TabArchiveEntryTest, RejectsNewerVersion) {
  base::DictValue root;
  root.Set("version", kStoreVersion + 1);
  EXPECT_FALSE(ArchiveFromValue(base::Value(std::move(root))));
}

TEST(TabArchiveEntryTest, NormalizeCapsAndSorts) {
  std::vector<ArchivedTab> tabs;
  const base::Time now = base::Time::Now();
  for (size_t i = 0; i < kMaxEntries + 20; ++i) {
    tabs.push_back(MakeTab(static_cast<int>(i), now - base::Minutes(i)));
  }
  tabs.push_back(MakeTab(0, now));  // duplicate id
  Normalize(tabs);
  ASSERT_EQ(kMaxEntries, tabs.size());
  EXPECT_EQ("id-0", tabs[0].id);
  EXPECT_NE("id-0", tabs[1].id);
}

TEST(TabArchiveEntryTest, DayBuckets) {
  const base::Time now = base::Time::Now();
  EXPECT_EQ(DayBucket::kToday, GetDayBucket(now, now));
  EXPECT_EQ(DayBucket::kYesterday,
            GetDayBucket(now.LocalMidnight() - base::Hours(1), now));
  EXPECT_EQ(DayBucket::kEarlier, GetDayBucket(now - base::Days(3), now));
}

TEST(TabArchiveEntryTest, Query) {
  ArchivedTab tab = MakeTab(7, base::Time::Now());
  tab.title = u"Quarterly Report";
  EXPECT_TRUE(MatchesQuery(tab, u""));
  EXPECT_TRUE(MatchesQuery(tab, u"report"));
  EXPECT_TRUE(MatchesQuery(tab, u"quart example"));
  EXPECT_FALSE(MatchesQuery(tab, u"invoice"));
  EXPECT_EQ(u"example.com", GetDisplayHost(tab.url));
}

}  // namespace
}  // namespace orbverse::tab_archive
