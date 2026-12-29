// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/workspaces/workspace_prefs.h"

#include "components/pref_registry/pref_registry_syncable.h"

namespace orbverse::workspaces::prefs {

void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry) {
  registry->RegisterBooleanPref(kLazyLoad, true);
  registry->RegisterBooleanPref(kConfirmDelete, false);
  registry->RegisterIntegerPref(kMigrated, 0);
  registry->RegisterBooleanPref(kShortcutsEnabled, false);
}

}  // namespace orbverse::workspaces::prefs
