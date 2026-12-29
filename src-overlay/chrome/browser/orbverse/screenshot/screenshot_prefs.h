// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SCREENSHOT_SCREENSHOT_PREFS_H_
#define CHROME_BROWSER_ORBVERSE_SCREENSHOT_SCREENSHOT_PREFS_H_

class PrefRegistrySimple;
class PrefService;

namespace orbverse::screenshot {

// Capture modes. Stored in kLastModePref: never renumber.
enum class Mode {
  kSelection = 0,
  kVisible = 1,
  kFullPage = 2,
};

// Profile pref, int, default 0 (selection): the mode the capture bar opens
// in (docs/FEATURES-EXTRAS-PLAN.md section 0.1).
inline constexpr char kLastModePref[] = "orbverse.screenshot.last_mode";

void RegisterProfilePrefs(PrefRegistrySimple* registry);

// kLastModePref as a Mode; out-of-range values read as kSelection.
Mode GetLastMode(const PrefService* prefs);
void SetLastMode(PrefService* prefs, Mode mode);

}  // namespace orbverse::screenshot

#endif  // CHROME_BROWSER_ORBVERSE_SCREENSHOT_SCREENSHOT_PREFS_H_
