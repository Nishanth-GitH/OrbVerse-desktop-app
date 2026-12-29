// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/speed/startup_history.h"

#include <utility>

#include "base/values.h"
#include "components/prefs/pref_registry_simple.h"
#include "components/prefs/pref_service.h"
#include "components/prefs/scoped_user_pref_update.h"

namespace orbverse::speed {

void RegisterLocalStatePrefs(PrefRegistrySimple* registry) {
  registry->RegisterListPref(kStartupHistoryPref);
}

std::vector<StartupSample> GetStartupHistory(const PrefService* local_state) {
  std::vector<StartupSample> samples;
  if (!local_state) {
    return samples;
  }
  for (const base::Value& value : local_state->GetList(kStartupHistoryPref)) {
    const base::DictValue* entry = value.GetIfDict();
    if (!entry) {
      continue;
    }
    const std::optional<double> time = entry->FindDouble("t");
    const std::optional<double> window = entry->FindDouble("w");
    if (!time || !window || *window < 0) {
      continue;
    }
    StartupSample sample;
    sample.time = base::Time::FromSecondsSinceUnixEpoch(*time);
    sample.window_ms = *window;
    sample.page_ms = entry->FindDouble("p");
    samples.push_back(sample);
  }
  return samples;
}

void AppendStartupSample(PrefService* local_state,
                         const StartupSample& sample) {
  if (!local_state) {
    return;
  }
  base::DictValue entry;
  entry.Set("t", sample.time.InSecondsFSinceUnixEpoch());
  entry.Set("w", sample.window_ms);
  if (sample.page_ms) {
    entry.Set("p", *sample.page_ms);
  }
  ScopedListPrefUpdate update(local_state, kStartupHistoryPref);
  base::ListValue& list = update.Get();
  list.Append(std::move(entry));
  while (list.size() > kMaxStartupHistory) {
    list.erase(list.begin());
  }
}

void ClearStartupHistory(PrefService* local_state) {
  if (local_state) {
    local_state->ClearPref(kStartupHistoryPref);
  }
}

}  // namespace orbverse::speed
