// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/command_bar/command_bar_matcher.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "base/i18n/case_conversion.h"
#include "base/strings/string_util.h"

namespace orbverse::command_bar {

namespace {

bool IsWordChar(char16_t c) {
  return base::IsAsciiAlphaNumeric(c) || c >= 0x80;
}

bool IsWordStart(std::u16string_view text, size_t pos) {
  return pos == 0 || !IsWordChar(text[pos - 1]);
}

// Lower-cases without changing offsets: ICU lower-casing can change the
// length for a few characters (e.g. U+0130), then ASCII-only is used so the
// highlight ranges still point at the right characters.
std::u16string Lower(std::u16string_view text) {
  std::u16string lower = base::i18n::ToLower(text);
  if (lower.size() != text.size()) {
    return base::ToLowerASCII(text);
  }
  return lower;
}

int LengthPenalty(size_t length) {
  return static_cast<int>(std::min<size_t>(19, length / 8));
}

std::vector<std::u16string_view> SplitWords(std::u16string_view text) {
  std::vector<std::u16string_view> words;
  size_t start = 0;
  while (start < text.size()) {
    size_t end = text.find(u' ', start);
    if (end == std::u16string_view::npos) {
      end = text.size();
    }
    if (end > start) {
      words.push_back(text.substr(start, end - start));
    }
    start = end + 1;
  }
  return words;
}

// First occurrence of `word` in `text` that starts a word, or npos.
size_t FindAtWordStart(std::u16string_view text, std::u16string_view word) {
  for (size_t pos = text.find(word); pos != std::u16string_view::npos;
       pos = text.find(word, pos + 1)) {
    if (IsWordStart(text, pos)) {
      return pos;
    }
  }
  return std::u16string_view::npos;
}

std::vector<MatchRange> Merge(std::vector<MatchRange> ranges) {
  std::sort(ranges.begin(), ranges.end(),
            [](const MatchRange& a, const MatchRange& b) {
              return a.start < b.start;
            });
  std::vector<MatchRange> merged;
  for (const MatchRange& range : ranges) {
    if (!merged.empty() &&
        range.start <= merged.back().start + merged.back().length) {
      const size_t end = std::max(merged.back().start + merged.back().length,
                                  range.start + range.length);
      merged.back().length = end - merged.back().start;
    } else {
      merged.push_back(range);
    }
  }
  return merged;
}

}  // namespace

std::u16string NormalizeQuery(std::u16string_view query) {
  return Lower(base::CollapseWhitespace(
      query, /*trim_sequences_with_line_breaks=*/true));
}

TextMatch MatchText(std::u16string_view normalized_query,
                    std::u16string_view text) {
  const std::u16string_view query = normalized_query;
  if (query.empty() || text.empty()) {
    return {};
  }
  const std::u16string lower = Lower(text);
  const std::u16string_view t = lower;
  const int penalty = LengthPenalty(t.size());

  if (t.starts_with(query)) {
    return {kScoreTextPrefix - penalty, {{0, query.size()}}};
  }

  const size_t word_start = FindAtWordStart(t, query);
  if (word_start != std::u16string_view::npos) {
    return {kScoreWordPrefix - penalty, {{word_start, query.size()}}};
  }

  const std::vector<std::u16string_view> words = SplitWords(query);
  if (words.size() > 1) {
    std::vector<MatchRange> ranges;
    bool all = true;
    for (std::u16string_view word : words) {
      const size_t pos = FindAtWordStart(t, word);
      if (pos == std::u16string_view::npos) {
        all = false;
        break;
      }
      ranges.push_back({pos, word.size()});
    }
    if (all) {
      return {kScoreAllWords - penalty, Merge(std::move(ranges))};
    }
  }

  const size_t any = t.find(query);
  if (any != std::u16string_view::npos) {
    return {kScoreSubstring - penalty, {{any, query.size()}}};
  }

  // Subsequence: every query character in order, spread over at most three
  // times the query length.
  if (query.size() < 3) {
    return {};
  }
  std::vector<MatchRange> ranges;
  size_t from = 0;
  size_t matched = 0;
  size_t first = std::u16string_view::npos;
  size_t last = 0;
  for (char16_t c : query) {
    if (c == u' ') {
      continue;
    }
    const size_t pos = t.find(c, from);
    if (pos == std::u16string_view::npos) {
      return {};
    }
    if (first == std::u16string_view::npos) {
      first = pos;
    }
    last = pos;
    ++matched;
    if (!ranges.empty() &&
        ranges.back().start + ranges.back().length == pos) {
      ++ranges.back().length;
    } else {
      ranges.push_back({pos, 1});
    }
    from = pos + 1;
  }
  const size_t span = last - first + 1;
  if (matched == 0 || span > 3 * query.size()) {
    return {};
  }
  const int gaps = static_cast<int>(std::min<size_t>(15, span - matched));
  return {kScoreFuzzy - penalty - gaps * 4, std::move(ranges)};
}

int MatchKeywords(std::u16string_view normalized_query,
                  std::u16string_view keywords) {
  if (normalized_query.empty() || keywords.empty()) {
    return kScoreNone;
  }
  const std::vector<std::u16string_view> keyword_list = SplitWords(keywords);
  for (std::u16string_view word : SplitWords(normalized_query)) {
    const bool found =
        std::any_of(keyword_list.begin(), keyword_list.end(),
                    [word](std::u16string_view keyword) {
                      return keyword.starts_with(word);
                    });
    if (!found) {
      return kScoreNone;
    }
  }
  return kScoreWordPrefix - 50;
}

}  // namespace orbverse::command_bar
