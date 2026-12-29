// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/ntp/ntp_prefs.h"

#include <algorithm>

#include "components/prefs/pref_registry_simple.h"

namespace orbverse::ntp {

void RegisterProfilePrefs(PrefRegistrySimple* registry) {
  registry->RegisterBooleanPref(kLogoVisible, true);
  registry->RegisterBooleanPref(kSearchBoxVisible, true);
  registry->RegisterBooleanPref(kRecentlyClosedVisible, true);
  registry->RegisterBooleanPref(kTabGroupsVisible, true);
  registry->RegisterStringPref(kBackground, kBackgroundNone);
  registry->RegisterBooleanPref(kLocalSettingsMigrated, false);
}

bool IsValidBackground(std::string_view name) {
  static constexpr std::string_view kBackgrounds[] = {
      kBackgroundNone, "winter", "dusk", "pines", "own"};
  return std::ranges::contains(kBackgrounds, name);
}

}  // namespace orbverse::ntp
