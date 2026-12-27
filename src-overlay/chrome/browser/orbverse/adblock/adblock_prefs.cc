// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/orbverse/adblock/adblock_prefs.h"

#include <string>

#include "components/orbverse_adblock/core/adblock_types.h"
#include "components/orbverse_adblock/core/pref_names.h"
#include "components/pref_registry/pref_registry_syncable.h"
#include "components/prefs/pref_registry_simple.h"

namespace orbverse_adblock {

void RegisterLocalStatePrefs(PrefRegistrySimple* registry) {
  // Defaults: docs/ADBLOCK-PLAN.md 4.1 and 4.5 (on, Standard mode, also on
  // in private windows). Change them here.
  registry->RegisterBooleanPref(prefs::kEnabled, true);
  registry->RegisterIntegerPref(prefs::kMode,
                                static_cast<int>(Mode::kStandard));
  registry->RegisterDictionaryPref(prefs::kListsEnabled);
  registry->RegisterBooleanPref(prefs::kListsAutoUpdate, true);
  registry->RegisterDictionaryPref(prefs::kListsState);
  registry->RegisterStringPref(prefs::kCustomRules, std::string());
  registry->RegisterListPref(prefs::kCustomLists);
  registry->RegisterBooleanPref(prefs::kEnabledInPrivate, true);
  registry->RegisterIntegerPref(prefs::kColdStartPassThrough, 0);
}

void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry) {
  registry->RegisterDictionaryPref(prefs::kSites);
  registry->RegisterDictionaryPref(prefs::kStats);
  registry->RegisterBooleanPref(prefs::kExtNoticeShown, false);
}

}  // namespace orbverse_adblock
