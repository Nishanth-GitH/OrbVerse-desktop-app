// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_COMMANDS_H_
#define CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_COMMANDS_H_

#include <string>

class BrowserWindowInterface;
class CommandUpdater;
class GURL;

// Browser commands of Orbverse workspaces and profiles, IDC range
// 55100-55199 (docs/WORKSPACES-PROFILES-PLAN.md 8.3). Wired into
// BrowserCommandController by patch workspaces/0003.
namespace orbverse::workspaces {

bool IsWorkspaceCommand(int command_id);

// Enables the commands that apply to `browser`. The keyboard-shortcut
// commands are enabled only while the pref
// orbverse.workspaces.shortcuts_enabled is on (off by default, plan 19.2),
// so a disabled shortcut does not swallow the key.
void UpdateWorkspaceCommands(CommandUpdater* command_updater,
                             BrowserWindowInterface* browser);

void ExecuteWorkspaceCommand(BrowserWindowInterface* browser, int command_id);

// "Workspace 4": the first free number.
std::u16string SuggestWorkspaceName(BrowserWindowInterface* browser);

// Activates a tab of `browser` that shows `url` (same scheme and host) or
// opens one in the foreground.
void ShowSingletonPage(BrowserWindowInterface* browser, const GURL& url);

}  // namespace orbverse::workspaces

#endif  // CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_COMMANDS_H_
