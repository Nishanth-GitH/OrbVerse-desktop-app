// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/orbverse/adblock/adblock_stats.h"

#include <algorithm>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "base/functional/bind.h"
#include "base/json/values_util.h"
#include "base/strings/string_number_conversions.h"
#include "base/values.h"
#include "chrome/browser/profiles/profile.h"
#include "components/orbverse_adblock/core/pref_names.h"
#include "components/prefs/pref_service.h"
#include "components/prefs/scoped_user_pref_update.h"

namespace orbverse_adblock {

namespace {

constexpr char kUserDataKey[] = "orbverse_adblock_stats";
constexpr char kDays[] = "days";
constexpr char kHosts[] = "hosts";
constexpr char kSince[] = "since";
constexpr size_t kMaxDays = 35;
constexpr size_t kMaxHosts = 200;
constexpr base::TimeDelta kFlushDelay = base::Seconds(30);

std::string DayKey(base::Time time) {
  // UTC day number: stable, sortable, locale independent.
  return base::NumberToString((time - base::Time::UnixEpoch()).InDays());
}

// Pref values are doubles for counts (Value has no 64-bit integer).
double GetCount(const base::DictValue& dict, std::string_view key) {
  return dict.FindDouble(key).value_or(0);
}

}  // namespace

// static
AdblockStats* AdblockStats::Get(Profile* profile) {
  if (!profile || profile->IsOffTheRecord()) {
    return nullptr;
  }
  auto* stats = static_cast<AdblockStats*>(profile->GetUserData(kUserDataKey));
  if (!stats) {
    auto owned = std::make_unique<AdblockStats>(profile);
    stats = owned.get();
    profile->SetUserData(kUserDataKey, std::move(owned));
  }
  return stats;
}

AdblockStats::AdblockStats(Profile* profile) : profile_(profile) {}

AdblockStats::~AdblockStats() {
  // Profile user data is destroyed during profile teardown, when its prefs
  // may already be gone, so counts of the last 30 s are dropped.
  flush_timer_.Stop();
}

void AdblockStats::Record(Category category, const std::string& host) {
  size_t index = 0;
  switch (category) {
    case Category::kAd:
    case Category::kHarmful:
      index = 0;
      break;
    case Category::kTracker:
      index = 1;
      break;
    case Category::kCookieNotice:
      index = 2;
      break;
  }
  ++pending_days_[DayKey(base::Time::Now())][index];
  if (!host.empty()) {
    ++pending_hosts_[host];
  }
  ScheduleFlush();
}

void AdblockStats::ScheduleFlush() {
  if (!flush_timer_.IsRunning()) {
    flush_timer_.Start(FROM_HERE, kFlushDelay,
                       base::BindOnce(&AdblockStats::Flush,
                                      base::Unretained(this)));
  }
}

void AdblockStats::Flush() {
  if (pending_days_.empty() && pending_hosts_.empty()) {
    return;
  }
  ScopedDictPrefUpdate update(profile_->GetPrefs(), prefs::kStats);
  if (!update->Find(kSince)) {
    update->Set(kSince, base::TimeToValue(base::Time::Now()));
  }
  base::DictValue* days = update->EnsureDict(kDays);
  for (const auto& [day, counts] : pending_days_) {
    base::DictValue* entry = days->EnsureDict(day);
    entry->Set("a", GetCount(*entry, "a") + static_cast<double>(counts[0]));
    entry->Set("t", GetCount(*entry, "t") + static_cast<double>(counts[1]));
    entry->Set("c", GetCount(*entry, "c") + static_cast<double>(counts[2]));
  }
  // Drop days older than kMaxDays (keys are day numbers).
  if (days->size() > kMaxDays) {
    std::vector<int> keys;
    for (const auto [key, value] : *days) {
      int day = 0;
      if (base::StringToInt(key, &day)) {
        keys.push_back(day);
      }
    }
    std::sort(keys.begin(), keys.end());
    for (size_t i = 0; i + kMaxDays < keys.size(); ++i) {
      days->Remove(base::NumberToString(keys[i]));
    }
  }
  base::DictValue* hosts = update->EnsureDict(kHosts);
  for (const auto& [host, count] : pending_hosts_) {
    hosts->Set(host, GetCount(*hosts, host) + static_cast<double>(count));
  }
  if (hosts->size() > kMaxHosts) {
    std::vector<std::pair<double, std::string>> sorted;
    for (const auto [key, value] : *hosts) {
      sorted.emplace_back(value.GetIfDouble().value_or(0), key);
    }
    std::sort(sorted.begin(), sorted.end(), std::greater<>());
    for (size_t i = kMaxHosts; i < sorted.size(); ++i) {
      hosts->Remove(sorted[i].second);
    }
  }
  pending_days_.clear();
  pending_hosts_.clear();
}

AdblockStats::Totals AdblockStats::GetTotals() {
  Flush();
  Totals totals;
  const base::DictValue& stats = profile_->GetPrefs()->GetDict(prefs::kStats);
  totals.since =
      base::ValueToTime(stats.Find(kSince)).value_or(base::Time::Now());
  const int today = (base::Time::Now() - base::Time::UnixEpoch()).InDays();
  if (const base::DictValue* days = stats.FindDict(kDays)) {
    for (const auto [key, value] : *days) {
      const base::DictValue* entry = value.GetIfDict();
      if (!entry) {
        continue;
      }
      const auto a = static_cast<uint64_t>(GetCount(*entry, "a"));
      const auto t = static_cast<uint64_t>(GetCount(*entry, "t"));
      const auto c = static_cast<uint64_t>(GetCount(*entry, "c"));
      totals.ads += a;
      totals.trackers += t;
      totals.cookie_notices += c;
      int day = 0;
      if (base::StringToInt(key, &day) && today - day < 7) {
        totals.week += a + t + c;
      }
    }
  }
  if (const base::DictValue* hosts = stats.FindDict(kHosts)) {
    std::vector<std::pair<uint64_t, std::string>> sorted;
    for (const auto [key, value] : *hosts) {
      sorted.emplace_back(
          static_cast<uint64_t>(value.GetIfDouble().value_or(0)), key);
    }
    std::sort(sorted.begin(), sorted.end(), std::greater<>());
    for (size_t i = 0; i < sorted.size() && i < 5; ++i) {
      totals.top_hosts.emplace_back(sorted[i].second, sorted[i].first);
    }
  }
  return totals;
}

void AdblockStats::Reset() {
  flush_timer_.Stop();
  pending_days_.clear();
  pending_hosts_.clear();
  profile_->GetPrefs()->ClearPref(prefs::kStats);
}

void AdblockStats::ClearRange(base::Time begin, base::Time end) {
  Flush();
  const base::DictValue& stats = profile_->GetPrefs()->GetDict(prefs::kStats);
  const base::Time since =
      base::ValueToTime(stats.Find(kSince)).value_or(base::Time());
  if (begin.is_null() || since.is_null() || begin <= since) {
    Reset();
    return;
  }
  const int first = (begin - base::Time::UnixEpoch()).InDays();
  const int last = end.is_null() || end.is_max()
                       ? std::numeric_limits<int>::max()
                       : (end - base::Time::UnixEpoch()).InDays();
  ScopedDictPrefUpdate update(profile_->GetPrefs(), prefs::kStats);
  if (base::DictValue* days = update->FindDict(kDays)) {
    std::vector<std::string> remove;
    for (const auto [key, value] : *days) {
      int day = 0;
      if (base::StringToInt(key, &day) && day >= first && day <= last) {
        remove.push_back(key);
      }
    }
    for (const std::string& key : remove) {
      days->Remove(key);
    }
  }
  update->Remove(kHosts);
}

// static
void AdblockStats::OnHistoryDeleted(Profile* profile,
                                    base::Time begin,
                                    base::Time end) {
  if (AdblockStats* stats = Get(profile)) {
    stats->ClearRange(begin, end);
  }
}

}  // namespace orbverse_adblock
