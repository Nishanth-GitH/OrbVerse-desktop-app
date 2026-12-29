// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/media/widevine_prefs.h"

#include "components/prefs/pref_registry_simple.h"
#include "components/prefs/pref_service.h"

namespace orbverse::media {

void RegisterLocalStatePrefs(PrefRegistrySimple* registry) {
  registry->RegisterBooleanPref(kWidevineEnabledPref, true);
}

bool IsWidevineEnabled(const PrefService* local_state) {
  return local_state && local_state->GetBoolean(kWidevineEnabledPref);
}

}  // namespace orbverse::media
