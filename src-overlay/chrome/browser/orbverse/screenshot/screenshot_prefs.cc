// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/screenshot/screenshot_prefs.h"

#include "components/prefs/pref_registry_simple.h"
#include "components/prefs/pref_service.h"

namespace orbverse::screenshot {

void RegisterProfilePrefs(PrefRegistrySimple* registry) {
  registry->RegisterIntegerPref(kLastModePref,
                                static_cast<int>(Mode::kSelection));
}

Mode GetLastMode(const PrefService* prefs) {
  const int value = prefs ? prefs->GetInteger(kLastModePref) : 0;
  switch (value) {
    case static_cast<int>(Mode::kVisible):
      return Mode::kVisible;
    case static_cast<int>(Mode::kFullPage):
      return Mode::kFullPage;
    default:
      return Mode::kSelection;
  }
}

void SetLastMode(PrefService* prefs, Mode mode) {
  if (prefs) {
    prefs->SetInteger(kLastModePref, static_cast<int>(mode));
  }
}

}  // namespace orbverse::screenshot
