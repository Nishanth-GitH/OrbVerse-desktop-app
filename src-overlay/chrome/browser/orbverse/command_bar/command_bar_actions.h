// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_ACTIONS_H_
#define CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_ACTIONS_H_

#include <string>
#include <string_view>

#include "base/containers/span.h"

class BrowserWindowInterface;

namespace gfx {
struct VectorIcon;
}

// The command bar's fixed action table (docs/FEATURES-EXTRAS-PLAN.md 1.2,
// "Actions"). An action either runs a browser command (IDC_*) through
// chrome::ExecuteCommand, so it behaves exactly like its menu item or
// shortcut, or runs a small Orbverse handler (site data, forget on close,
// keep awake, light/dark). Actions that cannot run right now are hidden, never
// shown disabled.
namespace orbverse::command_bar {

enum class ActionHandler {
  // Runs `command_id`.
  kCommand,
  // Deletes the current site's cookies, storage and cache, then reloads.
  kClearSiteData,
  // "Forget this site when I close it" on/off (security/0025).
  kForgetSite,
  // "Keep this site awake" on/off (speed/0008).
  kKeepAwake,
  // Appearance mode (the same ThemeService setting as Settings >
  // Appearance, webui/0013).
  kThemeDark,
  kThemeLight,
  kThemeSystem,
};

struct Action {
  // Stable id, stored in the "Recent" pref. Never rename.
  const char* id;
  // Label (IDS_ORBVERSE_CMDBAR_ACTION_*): a full sentence, no icon-only rows.
  int label_id;
  // Label used while the action's alternate state holds (tab pinned ->
  // "Unpin this tab", protections off -> "Turn protections on for this
  // site"...); 0 when the label never changes.
  int alt_label_id;
  // Space-separated lower-case synonyms, English only (not shown).
  const char* keywords;
  const gfx::VectorIcon* icon;
  ActionHandler handler;
  // Browser command for kCommand; also gives the shortcut shown in the row.
  // 0 for the other handlers.
  int command_id;
};

base::span<const Action> GetActions();

// The action with `id`, or nullptr (e.g. an id from an older version).
const Action* FindAction(std::string_view id);

// Whether `action` can run in `browser` now (command enabled, a web page
// for site actions, a regular profile where needed...).
bool IsActionAvailable(const Action& action, BrowserWindowInterface* browser);

// The label for the current state.
std::u16string GetActionLabel(const Action& action,
                              BrowserWindowInterface* browser);

// The three suggestions of the empty state (split view, reading mode,
// screenshot when lane C adds it).
base::span<const char* const> GetSuggestedActionIds();

// Runs `action` in `browser`. No-op when it is not available (any more).
void RunAction(const Action& action, BrowserWindowInterface* browser);

}  // namespace orbverse::command_bar

#endif  // CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_ACTIONS_H_
