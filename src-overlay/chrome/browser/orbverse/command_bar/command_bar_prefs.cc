// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/command_bar/command_bar_prefs.h"

#include <string>
#include <vector>

#include "base/values.h"
#include "components/prefs/pref_registry_simple.h"
#include "components/prefs/pref_service.h"
#include "components/prefs/scoped_user_pref_update.h"

namespace orbverse::command_bar {

void RegisterProfilePrefs(PrefRegistrySimple* registry) {
  registry->RegisterListPref(kRecentActionsPref);
}

std::vector<std::string> GetRecentActions(const PrefService& prefs) {
  std::vector<std::string> ids;
  for (const base::Value& value : prefs.GetList(kRecentActionsPref)) {
    if (const std::string* id = value.GetIfString()) {
      if (!id->empty() && ids.size() < kMaxRecentActions) {
        ids.push_back(*id);
      }
    }
  }
  return ids;
}

void RecordRecentAction(PrefService& prefs, std::string_view action_id) {
  if (action_id.empty()) {
    return;
  }
  // Rebuilt rather than edited in place: the list holds at most five short
  // strings.
  std::vector<std::string> ids = GetRecentActions(prefs);
  std::erase(ids, std::string(action_id));
  ids.insert(ids.begin(), std::string(action_id));
  if (ids.size() > kMaxRecentActions) {
    ids.resize(kMaxRecentActions);
  }
  ScopedListPrefUpdate update(prefs, kRecentActionsPref);
  base::ListValue& list = update.Get();
  list.clear();
  for (const std::string& id : ids) {
    list.Append(id);
  }
}

}  // namespace orbverse::command_bar
