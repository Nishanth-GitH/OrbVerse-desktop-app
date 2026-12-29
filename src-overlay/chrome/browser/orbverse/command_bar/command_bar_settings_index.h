// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_SETTINGS_INDEX_H_
#define CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_SETTINGS_INDEX_H_

#include "base/containers/span.h"

namespace orbverse::command_bar {

// One searchable settings page or row (docs/FEATURES-EXTRAS-PLAN.md 1.2,
// "Settings"). Compiled in; matched in the browser; nothing is sent anywhere.
struct SettingsEntry {
  // Row title (IDS_ORBVERSE_CMDBAR_SETTING_*).
  int title_id;
  // Settings section shown as secondary text (IDS_ORBVERSE_CMDBAR_SECTION_*).
  int section_id;
  // Space-separated lower-case synonyms, English only (not shown).
  const char* keywords;
  // chrome:// page it opens (shown to the user as orbverse://, webui/0016).
  const char* url;
};

base::span<const SettingsEntry> GetSettingsIndex();

}  // namespace orbverse::command_bar

#endif  // CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_SETTINGS_INDEX_H_
