// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_MATCHER_H_
#define CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_MATCHER_H_

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// Text matching for the command bar's local sources (open tabs, actions,
// settings; docs/FEATURES-EXTRAS-PLAN.md 1.2 "Ranking"). Case-insensitive.
// A match at the start of the text beats a match at the start of a word,
// which beats every query word at a word start, then a plain substring, then
// a subsequence ("fuzzy", queries of 3+ characters only). Pure functions, no
// browser dependency, unit tested (command_bar_matcher_unittest.cc).
namespace orbverse::command_bar {

// Score bands. A higher score sorts first; 0 means no match.
inline constexpr int kScoreNone = 0;
inline constexpr int kScoreFuzzy = 100;
inline constexpr int kScoreSubstring = 200;
inline constexpr int kScoreAllWords = 250;
inline constexpr int kScoreWordPrefix = 300;
inline constexpr int kScoreTextPrefix = 400;

// A run of matched characters in the original text (UTF-16 offsets).
struct MatchRange {
  size_t start = 0;
  size_t length = 0;

  bool operator==(const MatchRange&) const = default;
};

struct TextMatch {
  // kScoreNone when the query does not match.
  int score = kScoreNone;
  // Sorted, non-overlapping; drawn at weight 600 in the row title.
  std::vector<MatchRange> ranges;

  bool matched() const { return score > kScoreNone; }
};

// Trims and lower-cases `query` for MatchText(). An empty result matches
// nothing.
std::u16string NormalizeQuery(std::u16string_view query);

// Matches `normalized_query` (from NormalizeQuery()) against `text`. Within a
// band, shorter texts score slightly higher (at most 19 points), so bands
// never overlap.
TextMatch MatchText(std::u16string_view normalized_query,
                    std::u16string_view text);

// Matches `normalized_query` against `keywords`, a space-separated list of
// extra words (synonyms) that are not shown. Only word-prefix matches count,
// scored 50 below kScoreWordPrefix so a hit in the visible title wins.
int MatchKeywords(std::u16string_view normalized_query,
                  std::u16string_view keywords);

}  // namespace orbverse::command_bar

#endif  // CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_MATCHER_H_
