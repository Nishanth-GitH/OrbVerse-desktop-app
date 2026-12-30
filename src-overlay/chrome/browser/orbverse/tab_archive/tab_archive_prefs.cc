// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/tab_archive/tab_archive_prefs.h"

#include "components/pref_registry/pref_registry_syncable.h"
#include "components/prefs/pref_service.h"

namespace orbverse::tab_archive::prefs {

void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry) {
  // Plain Register*Pref without SYNCABLE_PREF: local to this profile.
  registry->RegisterIntegerPref(kIdleHours, kDefaultIdleHours);
  registry->RegisterBooleanPref(kIncludeGroups, false);
  registry->RegisterBooleanPref(kTeachingShown, false);
}

int NormalizeIdleHours(int hours) {
  switch (hours) {
    case 0:
    case 12:
    case 24:
    case 72:
    case 168:
      return hours;
    default:
      return kDefaultIdleHours;
  }
}

base::TimeDelta GetIdleThreshold(const PrefService* prefs) {
  if (!prefs) {
    return base::TimeDelta();
  }
  return base::Hours(NormalizeIdleHours(prefs->GetInteger(kIdleHours)));
}

bool IncludeGroups(const PrefService* prefs) {
  return prefs && prefs->GetBoolean(kIncludeGroups);
}

}  // namespace orbverse::tab_archive::prefs
