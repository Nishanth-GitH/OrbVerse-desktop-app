// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_MEDIA_AUTO_PIP_PREFS_H_
#define CHROME_BROWSER_ORBVERSE_MEDIA_AUTO_PIP_PREFS_H_

class PrefRegistrySimple;
class PrefService;

namespace orbverse::media {

// Profile pref, bool, default false. Settings > Appearance > "Pop out playing
// videos when you switch tabs" (docs/FEATURES-EXTRAS-PLAN.md section 5).
// Gates Chromium's browser-initiated automatic picture-in-picture (any video
// playing with sound pops out when its tab is hidden). Turning it on counts
// as consent: no Allow / Don't allow overlay for plain videos, but a site
// set to Block still never pops out. Pages that ask for it themselves
// (video calls) keep Chromium's behaviour (Ask), and private windows keep
// Ask = Block.
inline constexpr char kAutoPipOnTabSwitchPref[] =
    "orbverse.media.auto_pip_on_tab_switch";

void RegisterProfilePrefs(PrefRegistrySimple* registry);

bool IsAutoPipOnTabSwitchEnabled(const PrefService* profile_prefs);

}  // namespace orbverse::media

#endif  // CHROME_BROWSER_ORBVERSE_MEDIA_AUTO_PIP_PREFS_H_
