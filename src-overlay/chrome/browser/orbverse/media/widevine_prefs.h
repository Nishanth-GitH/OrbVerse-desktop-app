// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_MEDIA_WIDEVINE_PREFS_H_
#define CHROME_BROWSER_ORBVERSE_MEDIA_WIDEVINE_PREFS_H_

class PrefRegistrySimple;
class PrefService;

namespace orbverse::media {

// Local State, bool, default true (owner decision 2026-12-28: protected
// video works without asking). Settings > Privacy and security > Site
// settings > Protected content > "Play protected video". When true, Orbverse
// registers the Widevine CDM component, which downloads Google's Widevine
// module from Google's update server and keeps it up to date. When false,
// the component is not registered (no request to Google), the downloaded
// copy is deleted and the CDM is not loaded (after a restart if it was
// already in use). See docs/WIDEVINE.md.
inline constexpr char kWidevineEnabledPref[] =
    "orbverse.media.widevine_enabled";

void RegisterLocalStatePrefs(PrefRegistrySimple* registry);

bool IsWidevineEnabled(const PrefService* local_state);

}  // namespace orbverse::media

#endif  // CHROME_BROWSER_ORBVERSE_MEDIA_WIDEVINE_PREFS_H_
