// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/orbverse_adblock/core/list_checks.h"

#include <algorithm>
#include <cmath>

#include "base/strings/string_util.h"
#include "third_party/boringssl/src/include/openssl/curve25519.h"

namespace orbverse_adblock {

uint32_t CountRuleLines(std::string_view text) {
  uint32_t count = 0;
  size_t pos = 0;
  while (pos < text.size()) {
    size_t end = text.find('\n', pos);
    if (end == std::string_view::npos) {
      end = text.size();
    }
    std::string_view line =
        base::TrimWhitespaceASCII(text.substr(pos, end - pos), base::TRIM_ALL);
    if (!line.empty() && line.front() != '!' && line.front() != '[') {
      ++count;
    }
    pos = end + 1;
  }
  return count;
}

ListCheck CheckDownloadedList(std::string_view text,
                              uint32_t min_rule_lines,
                              uint32_t previous_rule_lines) {
  if (text.empty()) {
    return ListCheck::kEmpty;
  }
  if (text.size() > kMaxListBytes) {
    return ListCheck::kTooLarge;
  }
  if (text.find('\0') != std::string_view::npos) {
    return ListCheck::kNotAList;
  }
  std::string_view head = text.substr(0, 512);
  if (base::StartsWith(base::TrimWhitespaceASCII(head, base::TRIM_LEADING),
                       "<", base::CompareCase::SENSITIVE)) {
    return ListCheck::kNotAList;  // An HTML error page.
  }
  const uint32_t rules = CountRuleLines(text);
  if (rules < min_rule_lines) {
    return ListCheck::kTooSmall;
  }
  if (previous_rule_lines > 0 && rules < previous_rule_lines / 2) {
    return ListCheck::kShrunk;
  }
  return ListCheck::kOk;
}

base::TimeDelta RefreshInterval(int expires_hours,
                                int min_hours,
                                int max_hours,
                                double jitter) {
  int hours = expires_hours > 0 ? expires_hours : 24;
  hours = std::clamp(hours, min_hours, std::max(min_hours, max_hours));
  const double factor = 0.85 + 0.30 * std::clamp(jitter, 0.0, 1.0);
  return base::Minutes(std::lround(hours * 60 * factor));
}

base::TimeDelta RetryDelay(int failures) {
  const int steps = std::clamp(failures - 1, 0, 5);
  return std::min(base::Minutes(15) * (1 << steps), base::Hours(6));
}

bool VerifyEd25519(base::span<const uint8_t> message,
                   base::span<const uint8_t> signature,
                   base::span<const uint8_t> public_key) {
  if (signature.size() != 64 || public_key.size() != 32) {
    return false;
  }
  return ED25519_verify(message.data(), message.size(), signature.data(),
                        public_key.data()) == 1;
}

}  // namespace orbverse_adblock
