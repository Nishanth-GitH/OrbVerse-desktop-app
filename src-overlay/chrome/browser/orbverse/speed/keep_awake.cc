// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/speed/keep_awake.h"

#include <utility>

#include "base/values.h"
#include "chrome/browser/profiles/profile.h"
#include "components/performance_manager/public/user_tuning/prefs.h"
#include "components/prefs/pref_service.h"
#include "url/gurl.h"

namespace orbverse::speed {

namespace {

namespace pm_prefs = performance_manager::user_tuning::prefs;

bool IsUsableProfile(Profile* profile) {
  return profile && profile->IsRegularProfile() && profile->GetPrefs();
}

}  // namespace

std::string KeepAwakeKeyForUrl(const GURL& url) {
  if (!url.is_valid() || !url.SchemeIsHTTPOrHTTPS()) {
    return std::string();
  }
  return url.GetHost();
}

bool CanKeepSiteAwake(Profile* profile, const GURL& url) {
  return IsUsableProfile(profile) && !KeepAwakeKeyForUrl(url).empty();
}

bool IsSiteKeptAwake(Profile* profile, const GURL& url) {
  if (!CanKeepSiteAwake(profile, url)) {
    return false;
  }
  return pm_prefs::IsSiteInTabDiscardExceptionsList(profile->GetPrefs(),
                                                    KeepAwakeKeyForUrl(url));
}

void SetSiteKeptAwake(Profile* profile, const GURL& url, bool awake) {
  if (!CanKeepSiteAwake(profile, url)) {
    return;
  }
  SetHostKeptAwake(profile, KeepAwakeKeyForUrl(url), awake);
}

void SetHostKeptAwake(Profile* profile, const std::string& host, bool awake) {
  if (!IsUsableProfile(profile) || host.empty()) {
    return;
  }
  PrefService* const prefs = profile->GetPrefs();
  if (awake) {
    // Upstream helper: adds `host` with the current time (the time lets
    // "Delete browsing data" clear entries added in a time range).
    pm_prefs::AddSiteToTabDiscardExceptionsList(prefs, host);
    return;
  }
  const base::DictValue& current =
      prefs->GetDict(pm_prefs::kTabDiscardingExceptionsWithTime);
  if (!current.contains(host)) {
    return;
  }
  base::DictValue updated = current.Clone();
  updated.Remove(host);
  prefs->SetDict(pm_prefs::kTabDiscardingExceptionsWithTime,
                 std::move(updated));
}

}  // namespace orbverse::speed
