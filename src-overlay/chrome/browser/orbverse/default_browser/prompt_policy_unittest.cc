// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/default_browser/prompt_policy.h"

#include "components/prefs/testing_pref_service.h"
#include "testing/gtest/include/gtest/gtest.h"

namespace orbverse::default_browser {
namespace {

class OrbverseDefaultBrowserPromptPolicyTest : public testing::Test {
 protected:
  void SetUp() override { RegisterLocalStatePrefs(prefs_.registry()); }

  TestingPrefServiceSimple prefs_;
  const base::Time start_ = base::Time::UnixEpoch() + base::Days(20000);
};

TEST_F(OrbverseDefaultBrowserPromptPolicyTest, FirstCheckOnlyRecords) {
  EXPECT_FALSE(ShouldShowStartupPromptAndConsume(&prefs_, start_));
  EXPECT_EQ(start_, prefs_.GetTime(kFirstCheckTimePref));
}

TEST_F(OrbverseDefaultBrowserPromptPolicyTest, ShowsOnceAfterDelay) {
  RecordFirstCheck(&prefs_, start_);
  EXPECT_FALSE(
      ShouldShowStartupPromptAndConsume(&prefs_, start_ + base::Days(1)));
  EXPECT_TRUE(ShouldShowStartupPromptAndConsume(&prefs_, start_ + kMinDelay));
  EXPECT_FALSE(
      ShouldShowStartupPromptAndConsume(&prefs_, start_ + base::Days(90)));
}

TEST_F(OrbverseDefaultBrowserPromptPolicyTest, WelcomeActionUsesOffer) {
  RecordFirstCheck(&prefs_, start_);
  MarkPromptDone(&prefs_);
  EXPECT_FALSE(
      ShouldShowStartupPromptAndConsume(&prefs_, start_ + base::Days(9)));
}

TEST_F(OrbverseDefaultBrowserPromptPolicyTest, SeenAsDefaultUsesOffer) {
  OnSeenAsDefault(&prefs_, start_);
  EXPECT_FALSE(
      ShouldShowStartupPromptAndConsume(&prefs_, start_ + base::Days(9)));
}

TEST_F(OrbverseDefaultBrowserPromptPolicyTest, ClockBackwardsWaits) {
  RecordFirstCheck(&prefs_, start_);
  EXPECT_FALSE(
      ShouldShowStartupPromptAndConsume(&prefs_, start_ - base::Days(5)));
  EXPECT_FALSE(prefs_.GetBoolean(kPromptDonePref));
}

}  // namespace
}  // namespace orbverse::default_browser
