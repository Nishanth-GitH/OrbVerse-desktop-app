// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/media/auto_pip_prefs.h"

#include "components/prefs/pref_registry_simple.h"
#include "components/prefs/pref_service.h"

namespace orbverse::media {

void RegisterProfilePrefs(PrefRegistrySimple* registry) {
  registry->RegisterBooleanPref(kAutoPipOnTabSwitchPref, false);
}

bool IsAutoPipOnTabSwitchEnabled(const PrefService* profile_prefs) {
  return profile_prefs && profile_prefs->GetBoolean(kAutoPipOnTabSwitchPref);
}

}  // namespace orbverse::media
