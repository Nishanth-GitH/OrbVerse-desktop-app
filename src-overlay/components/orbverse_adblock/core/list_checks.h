// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COMPONENTS_ORBVERSE_ADBLOCK_CORE_LIST_CHECKS_H_
#define COMPONENTS_ORBVERSE_ADBLOCK_CORE_LIST_CHECKS_H_

#include <cstdint>
#include <string_view>

#include "base/containers/span.h"
#include "base/time/time.h"

namespace orbverse_adblock {

// Largest list Orbverse accepts (docs/ADBLOCK-PLAN.md 3.3).
inline constexpr size_t kMaxListBytes = 10 * 1024 * 1024;

enum class ListCheck {
  kOk,
  kEmpty,
  kTooLarge,
  // NUL bytes or an HTML page instead of a list.
  kNotAList,
  // Fewer rule lines than the catalog's floor for this list.
  kTooSmall,
  // Less than half of the previous copy's rules: probably truncated.
  kShrunk,
};

// Sanity checks for a downloaded list before it replaces the stored copy
// (docs/ADBLOCK-PLAN.md 3.3). `previous_rule_lines` is 0 if there is no
// previous copy.
ListCheck CheckDownloadedList(std::string_view text,
                              uint32_t min_rule_lines,
                              uint32_t previous_rule_lines);

// Counts non-empty, non-comment lines (same rule as the Rust bridge).
uint32_t CountRuleLines(std::string_view text);

// When to refresh a list next: its `! Expires:` header (or 24 h if none)
// clamped to [min_hours, max_hours], with +-15 % jitter from `jitter`
// (a value in [0, 1)).
base::TimeDelta RefreshInterval(int expires_hours,
                                int min_hours,
                                int max_hours,
                                double jitter);

// Back-off after a failed update: 15 min, 30 min, 1 h ... capped at 6 h.
base::TimeDelta RetryDelay(int failures);

// Verifies an Ed25519 signature (64 raw bytes) over `message` with a 32-byte
// public key. Used for the Orbverse resources, catalog and unbreak list
// (docs/ADBLOCK-PLAN.md 3.3, 3.4).
bool VerifyEd25519(base::span<const uint8_t> message,
                   base::span<const uint8_t> signature,
                   base::span<const uint8_t> public_key);

}  // namespace orbverse_adblock

#endif  // COMPONENTS_ORBVERSE_ADBLOCK_CORE_LIST_CHECKS_H_
