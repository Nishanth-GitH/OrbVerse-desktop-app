// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_PREFS_H_
#define CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_PREFS_H_

#include <string>
#include <string_view>
#include <vector>

class PrefRegistrySimple;
class PrefService;

namespace orbverse::command_bar {

// Profile pref, list of action-id strings (command_bar_actions.h), newest
// first, at most kMaxRecentActions, default empty. Shown as "Recent" when
// the command bar opens with no text. Never written from a private window.
inline constexpr char kRecentActionsPref[] =
    "orbverse.command_bar.recent_actions";

inline constexpr size_t kMaxRecentActions = 5;

// Called from RegisterProfilePrefs() in chrome/browser/prefs/browser_prefs.cc
// (patch extras/0001).
void RegisterProfilePrefs(PrefRegistrySimple* registry);

// The stored ids, newest first. Entries that are not strings are skipped.
std::vector<std::string> GetRecentActions(const PrefService& prefs);

// Moves `action_id` to the front of the list and trims it to
// kMaxRecentActions.
void RecordRecentAction(PrefService& prefs, std::string_view action_id);

}  // namespace orbverse::command_bar

#endif  // CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_PREFS_H_
