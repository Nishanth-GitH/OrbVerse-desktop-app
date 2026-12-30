// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/tab_archive/tab_archive_policy.h"

#include "testing/gtest/include/gtest/gtest.h"
#include "url/gurl.h"

namespace orbverse::tab_archive {
namespace {

base::Time Now() {
  return base::Time::FromSecondsSinceUnixEpoch(1'800'000'000);
}

TabFacts IdleTab(const char* url, base::TimeDelta idle) {
  TabFacts facts;
  facts.url = GURL(url);
  facts.last_active = Now() - idle;
  return facts;
}

PolicySettings OneDay() {
  PolicySettings settings;
  settings.idle_after = base::Days(1);
  return settings;
}

TEST(TabArchivePolicyTest, ClassifiesUrls) {
  EXPECT_EQ(UrlKind::kArchivable, ClassifyUrl(GURL("https://example.com/")));
  EXPECT_EQ(UrlKind::kArchivable, ClassifyUrl(GURL("file:///C:/a.txt")));
  EXPECT_EQ(UrlKind::kArchivable, ClassifyUrl(GURL("chrome://settings/")));
  EXPECT_EQ(UrlKind::kNewTabLike, ClassifyUrl(GURL("chrome://newtab/")));
  EXPECT_EQ(UrlKind::kNewTabLike, ClassifyUrl(GURL("chrome://new-tab-page/")));
  EXPECT_EQ(UrlKind::kNewTabLike, ClassifyUrl(GURL("about:blank")));
  EXPECT_EQ(UrlKind::kNewTabLike, ClassifyUrl(GURL()));
  EXPECT_EQ(UrlKind::kOther, ClassifyUrl(GURL("data:text/plain,hi")));
}

TEST(TabArchivePolicyTest, ArchivesIdleWebTabs) {
  EXPECT_EQ(Decision::kArchive,
            Decide(IdleTab("https://example.com/", base::Days(2)), OneDay(),
                   Now()));
  EXPECT_EQ(Decision::kKeep,
            Decide(IdleTab("https://example.com/", base::Hours(23)), OneDay(),
                   Now()));
}

TEST(TabArchivePolicyTest, DropsIdleNewTabPages) {
  EXPECT_EQ(Decision::kDrop,
            Decide(IdleTab("chrome://newtab/", base::Days(2)), OneDay(),
                   Now()));
}

TEST(TabArchivePolicyTest, NeverWhenOff) {
  PolicySettings never;
  EXPECT_EQ(Decision::kKeep,
            Decide(IdleTab("https://example.com/", base::Days(30)), never,
                   Now()));
}

TEST(TabArchivePolicyTest, KeepsProtectedTabs) {
  for (int i = 0; i < 5; ++i) {
    TabFacts facts = IdleTab("https://example.com/", base::Days(3));
    switch (i) {
      case 0:
        facts.active = true;
        break;
      case 1:
        facts.pinned = true;
        break;
      case 2:
        facts.loading = true;
        break;
      case 3:
        facts.in_use = true;
        break;
      case 4:
        facts.last_active = base::Time();
        break;
    }
    EXPECT_EQ(Decision::kKeep, Decide(facts, OneDay(), Now())) << i;
  }
}

TEST(TabArchivePolicyTest, GroupsOnlyWhenIncluded) {
  TabFacts facts = IdleTab("https://example.com/", base::Days(3));
  facts.in_group = true;
  PolicySettings settings = OneDay();
  EXPECT_EQ(Decision::kKeep, Decide(facts, settings, Now()));
  settings.include_groups = true;
  EXPECT_EQ(Decision::kArchive, Decide(facts, settings, Now()));
}

TEST(TabArchivePolicyTest, FutureTimesAreNotIdle) {
  TabFacts facts = IdleTab("https://example.com/", -base::Days(1));
  EXPECT_EQ(Decision::kKeep, Decide(facts, OneDay(), Now()));
}

}  // namespace
}  // namespace orbverse::tab_archive
