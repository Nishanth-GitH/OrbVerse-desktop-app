// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SPEED_STARTUP_HISTORY_H_
#define CHROME_BROWSER_ORBVERSE_SPEED_STARTUP_HISTORY_H_

#include <cstddef>
#include <optional>
#include <vector>

#include "base/time/time.h"

class PrefRegistrySimple;
class PrefService;

namespace orbverse::speed {

// Local State pref: list, newest last, at most kMaxStartupHistory entries,
// each {"t": seconds since the epoch, "w": window first paint ms, "p": first
// page paint ms (absent when not measured)}. Timings only, local, never
// sent; "Clear" in the Speed report empties it.
inline constexpr char kStartupHistoryPref[] = "orbverse.speed.startup_history";
inline constexpr size_t kMaxStartupHistory = 30;

struct StartupSample {
  base::Time time;
  double window_ms = 0;
  std::optional<double> page_ms;
};

void RegisterLocalStatePrefs(PrefRegistrySimple* registry);

// Oldest first. Malformed entries are skipped.
std::vector<StartupSample> GetStartupHistory(const PrefService* local_state);

// Appends `sample` and drops the oldest entries beyond kMaxStartupHistory.
void AppendStartupSample(PrefService* local_state,
                         const StartupSample& sample);

void ClearStartupHistory(PrefService* local_state);

}  // namespace orbverse::speed

#endif  // CHROME_BROWSER_ORBVERSE_SPEED_STARTUP_HISTORY_H_
