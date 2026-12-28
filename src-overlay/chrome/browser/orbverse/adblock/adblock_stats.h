// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_STATS_H_
#define CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_STATS_H_

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/supports_user_data.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "components/orbverse_adblock/core/adblock_types.h"

class Profile;

namespace orbverse_adblock {

// "Blocked so far" (docs/ADBLOCK-PLAN.md 4.4): local counts per profile,
// daily buckets for 35 days and the top 200 blocked hosts, stored in the
// profile pref orbverse.adblock.stats and written at most every 30 s.
// Never recorded for off-the-record profiles (Get() returns nullptr).
class AdblockStats : public base::SupportsUserData::Data {
 public:
  struct Totals {
    uint64_t ads = 0;
    uint64_t trackers = 0;
    uint64_t cookie_notices = 0;
    uint64_t week = 0;
    base::Time since;
    std::vector<std::pair<std::string, uint64_t>> top_hosts;  // max 5
  };

  // nullptr for off-the-record profiles.
  static AdblockStats* Get(Profile* profile);

  explicit AdblockStats(Profile* profile);
  ~AdblockStats() override;

  void Record(Category category, const std::string& host);
  Totals GetTotals();
  void Reset();

  // "Delete browsing data" with History (patch adblock/0009). Removes the
  // daily counts of the days that overlap [begin, end] (a null `begin` or a
  // range reaching back past the oldest count resets everything). The most
  // blocked hosts carry no dates, so any deletion clears them.
  void ClearRange(base::Time begin, base::Time end);
  // Same, for `profile`; no-op for off-the-record profiles.
  static void OnHistoryDeleted(Profile* profile,
                               base::Time begin,
                               base::Time end);

 private:
  void ScheduleFlush();
  void Flush();

  raw_ptr<Profile> profile_;
  // Unflushed counts: day -> [ads, trackers, cookies]; host -> count.
  std::map<std::string, std::array<uint64_t, 3>> pending_days_;
  std::map<std::string, uint64_t> pending_hosts_;
  base::OneShotTimer flush_timer_;
};

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_STATS_H_
