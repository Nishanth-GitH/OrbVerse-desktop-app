// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/default_browser/prompt_policy.h"

#include "components/prefs/pref_registry_simple.h"
#include "components/prefs/pref_service.h"

namespace orbverse::default_browser {

void RegisterLocalStatePrefs(PrefRegistrySimple* registry) {
  registry->RegisterBooleanPref(kPromptDonePref, false);
  registry->RegisterTimePref(kFirstCheckTimePref, base::Time());
}

void RecordFirstCheck(PrefService* local_state, base::Time now) {
  if (local_state->GetTime(kFirstCheckTimePref).is_null()) {
    local_state->SetTime(kFirstCheckTimePref, now);
  }
}

void MarkPromptDone(PrefService* local_state) {
  local_state->SetBoolean(kPromptDonePref, true);
}

void OnSeenAsDefault(PrefService* local_state, base::Time now) {
  RecordFirstCheck(local_state, now);
  MarkPromptDone(local_state);
}

bool ShouldShowStartupPromptAndConsume(PrefService* local_state,
                                       base::Time now) {
  if (local_state->GetBoolean(kPromptDonePref)) {
    return false;
  }
  const base::Time first_check = local_state->GetTime(kFirstCheckTimePref);
  if (first_check.is_null()) {
    RecordFirstCheck(local_state, now);
    return false;
  }
  // A clock that went backwards (first_check in the future) waits as well.
  if (first_check > now || now - first_check < kMinDelay) {
    return false;
  }
  MarkPromptDone(local_state);
  return true;
}

}  // namespace orbverse::default_browser
