// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/command_bar/command_bar_matcher.h"

#include <string>
#include <vector>

#include "testing/gtest/include/gtest/gtest.h"

namespace orbverse::command_bar {
namespace {

TextMatch Match(std::u16string_view query, std::u16string_view text) {
  return MatchText(NormalizeQuery(query), text);
}

TEST(OrbverseCommandBarMatcherTest, EmptyQueryMatchesNothing) {
  EXPECT_FALSE(Match(u"", u"New tab").matched());
  EXPECT_FALSE(Match(u"   ", u"New tab").matched());
  EXPECT_EQ(u"new tab", NormalizeQuery(u"  New   Tab "));
}

TEST(OrbverseCommandBarMatcherTest, TextPrefixBeatsWordPrefix) {
  const TextMatch prefix = Match(u"clear", u"Clear browsing data");
  const TextMatch word = Match(u"clear", u"Delete and clear data");
  ASSERT_TRUE(prefix.matched());
  ASSERT_TRUE(word.matched());
  EXPECT_GT(prefix.score, word.score);
  EXPECT_EQ((std::vector<MatchRange>{{0, 5}}), prefix.ranges);
  EXPECT_EQ((std::vector<MatchRange>{{11, 5}}), word.ranges);
}

TEST(OrbverseCommandBarMatcherTest, WordPrefixBeatsSubstring) {
  const TextMatch word = Match(u"tab", u"New tab");
  const TextMatch sub = Match(u"tab", u"Stable release");
  ASSERT_TRUE(word.matched());
  ASSERT_TRUE(sub.matched());
  EXPECT_GE(word.score, kScoreWordPrefix - 19);
  EXPECT_LT(sub.score, kScoreAllWords);
  EXPECT_EQ((std::vector<MatchRange>{{1, 3}}), sub.ranges);
}

TEST(OrbverseCommandBarMatcherTest, AllWordsInAnyOrder) {
  const TextMatch match = Match(u"data clear", u"Clear browsing data");
  ASSERT_TRUE(match.matched());
  EXPECT_GE(match.score, kScoreAllWords - 19);
  EXPECT_LT(match.score, kScoreWordPrefix - 19);
  EXPECT_EQ((std::vector<MatchRange>{{0, 5}, {15, 4}}), match.ranges);
}

TEST(OrbverseCommandBarMatcherTest, FuzzyNeedsThreeCharacters) {
  EXPECT_FALSE(Match(u"nt", u"New tab").matched());
  const TextMatch fuzzy = Match(u"ntb", u"New tab");
  ASSERT_TRUE(fuzzy.matched());
  EXPECT_LT(fuzzy.score, kScoreSubstring - 19);
  EXPECT_EQ((std::vector<MatchRange>{{0, 1}, {4, 1}, {6, 1}}), fuzzy.ranges);
}

TEST(OrbverseCommandBarMatcherTest, FuzzyRejectsWideSpread) {
  EXPECT_FALSE(
      Match(u"abc", u"a very long title before b and then finally c").matched());
}

TEST(OrbverseCommandBarMatcherTest, CaseInsensitive) {
  EXPECT_TRUE(Match(u"GITHUB", u"github.com").matched());
  EXPECT_TRUE(Match(u"github", u"GitHub").matched());
}

TEST(OrbverseCommandBarMatcherTest, Keywords) {
  const std::u16string query = NormalizeQuery(u"cook");
  EXPECT_EQ(kScoreWordPrefix - 50,
            MatchKeywords(query, u"clear cookies cache exit"));
  EXPECT_EQ(kScoreNone, MatchKeywords(query, u"clear cache exit"));
  EXPECT_EQ(kScoreNone, MatchKeywords(NormalizeQuery(u"ookies"),
                                      u"clear cookies cache exit"));
  EXPECT_EQ(kScoreWordPrefix - 50,
            MatchKeywords(NormalizeQuery(u"exit cook"),
                          u"clear cookies cache exit"));
}

}  // namespace
}  // namespace orbverse::command_bar
