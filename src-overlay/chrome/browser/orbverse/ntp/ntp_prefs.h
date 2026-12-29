// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_NTP_NTP_PREFS_H_
#define CHROME_BROWSER_ORBVERSE_NTP_NTP_PREFS_H_

#include <string_view>

class PrefRegistrySimple;

namespace orbverse::ntp {

// What the Orbverse new tab page shows (design/pictures/SettingsNewTab.png).
// The shortcut switches are Chromium's NTP prefs (ntp.shortcust_visible,
// ntp.custom_links_visible). Allowlisted for settingsPrivate (prefs_util.cc,
// webui/0018). They replace the page's localStorage switches of ntp/0001,
// which the page moves here once (kLocalSettingsMigrated).
inline constexpr char kLogoVisible[] = "orbverse.ntp.logo_visible";
inline constexpr char kSearchBoxVisible[] = "orbverse.ntp.search_box_visible";
inline constexpr char kRecentlyClosedVisible[] =
    "orbverse.ntp.recently_closed_visible";
inline constexpr char kTabGroupsVisible[] = "orbverse.ntp.tab_groups_visible";
// "none", "winter", "dusk", "pines" or "own" (a picture of the person's own,
// kept in the page's own storage because of its size).
inline constexpr char kBackground[] = "orbverse.ntp.background";
inline constexpr char kLocalSettingsMigrated[] =
    "orbverse.ntp.local_settings_migrated";

inline constexpr char kBackgroundNone[] = "none";

void RegisterProfilePrefs(PrefRegistrySimple* registry);

// True for the background names above.
bool IsValidBackground(std::string_view name);

}  // namespace orbverse::ntp

#endif  // CHROME_BROWSER_ORBVERSE_NTP_NTP_PREFS_H_
