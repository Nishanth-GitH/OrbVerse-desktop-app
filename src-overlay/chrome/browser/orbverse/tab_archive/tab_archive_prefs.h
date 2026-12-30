// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_PREFS_H_
#define CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_PREFS_H_

#include "base/time/time.h"

class PrefService;

namespace user_prefs {
class PrefRegistrySyncable;
}

// Profile prefs of the Orbverse tab archive (docs/TAB-ARCHIVE.md
// "Settings"). Registered by TabArchiveServiceFactory::RegisterProfilePrefs,
// so browser_prefs.cc is not touched. None of them sync. The pref names are
// constants in this header only, so Settings (prefs_util.cc) can allowlist
// them without linking this target.
namespace orbverse::tab_archive::prefs {

// int, default 24: Settings > Performance, "Archive idle tabs": hours a tab
// may stay unused before it moves to the archive. 12, 24, 72 or 168; 0 =
// Never. Other values count as 24.
inline constexpr char kIdleHours[] = "orbverse.tab_archive.idle_hours";
// bool, default false: "Include tabs in groups".
inline constexpr char kIncludeGroups[] = "orbverse.tab_archive.include_groups";
// bool, default false: the one-time "Idle tabs are archived" card was shown.
inline constexpr char kTeachingShown[] = "orbverse.tab_archive.teaching_shown";

inline constexpr int kDefaultIdleHours = 24;

void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry);

// The "Archive idle tabs" setting as a duration; zero = Never.
base::TimeDelta GetIdleThreshold(const PrefService* prefs);
bool IncludeGroups(const PrefService* prefs);

// Maps any stored value to one of the offered choices (0, 12, 24, 72, 168).
int NormalizeIdleHours(int hours);

}  // namespace orbverse::tab_archive::prefs

#endif  // CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_PREFS_H_
