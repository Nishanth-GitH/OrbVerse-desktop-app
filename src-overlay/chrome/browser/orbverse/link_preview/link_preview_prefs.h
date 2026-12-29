// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_LINK_PREVIEW_LINK_PREVIEW_PREFS_H_
#define CHROME_BROWSER_ORBVERSE_LINK_PREVIEW_LINK_PREVIEW_PREFS_H_

#include "base/feature_list.h"

class PrefRegistrySimple;
class PrefService;

namespace orbverse::link_preview {

// Kill switch for the whole feature (owner decision 2026-12-28: on by
// default). Chromium 159 has no Link Preview of its own any more, so this is
// an Orbverse feature, enabled in code; --disable-features=OrbverseLinkPreview
// turns it off without a rebuild.
BASE_DECLARE_FEATURE(kOrbverseLinkPreview);

// Profile pref, bool, default true. Settings > Appearance > "Preview links
// with Alt+click". When false, Alt+click downloads the link again (Chromium's
// behaviour) and the "Preview link" context menu item is hidden.
inline constexpr char kLinkPreviewEnabledPref[] =
    "orbverse.ui.link_preview_enabled";

void RegisterProfilePrefs(PrefRegistrySimple* registry);

// True if the feature is enabled and the user has not turned previews off.
bool IsLinkPreviewEnabled(const PrefService* profile_prefs);

}  // namespace orbverse::link_preview

#endif  // CHROME_BROWSER_ORBVERSE_LINK_PREVIEW_LINK_PREVIEW_PREFS_H_
