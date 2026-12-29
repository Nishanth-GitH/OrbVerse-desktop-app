// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/link_preview/link_preview_prefs.h"

#include "components/prefs/pref_registry_simple.h"
#include "components/prefs/pref_service.h"

namespace orbverse::link_preview {

BASE_FEATURE(kOrbverseLinkPreview, base::FEATURE_ENABLED_BY_DEFAULT);

void RegisterProfilePrefs(PrefRegistrySimple* registry) {
  registry->RegisterBooleanPref(kLinkPreviewEnabledPref, true);
}

bool IsLinkPreviewEnabled(const PrefService* profile_prefs) {
  return base::FeatureList::IsEnabled(kOrbverseLinkPreview) && profile_prefs &&
         profile_prefs->GetBoolean(kLinkPreviewEnabledPref);
}

}  // namespace orbverse::link_preview
