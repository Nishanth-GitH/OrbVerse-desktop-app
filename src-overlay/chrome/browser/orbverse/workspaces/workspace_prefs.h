// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_PREFS_H_
#define CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_PREFS_H_

namespace user_prefs {
class PrefRegistrySyncable;
}

// Profile prefs of Orbverse workspaces (docs/WORKSPACES-PROFILES-PLAN.md
// 4.4). Registered by WorkspaceServiceFactory::RegisterProfilePrefs, so no
// change to browser_prefs.cc is needed.
namespace orbverse::workspaces::prefs {

// bool, default true: "Load tabs only when you open them".
inline constexpr char kLazyLoad[] = "orbverse.workspaces.lazy_load";
// bool, default false: "Ask before closing a workspace" (= before delete,
// plan 19.3).
inline constexpr char kConfirmDelete[] = "orbverse.workspaces.confirm_delete";
// int, default 0: one-time creation of "Home" from the first window
// (plan 10.6).
inline constexpr char kMigrated[] = "orbverse.workspaces.migrated";
// bool, default false: Alt+Shift+1...9 and Alt+Shift+PageUp/PageDown. Off
// until the owner decides (plan 8.4, 19.2).
inline constexpr char kShortcutsEnabled[] =
    "orbverse.workspaces.shortcuts_enabled";

void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry);

}  // namespace orbverse::workspaces::prefs

#endif  // CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_PREFS_H_
