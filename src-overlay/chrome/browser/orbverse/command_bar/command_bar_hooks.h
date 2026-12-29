// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_HOOKS_H_
#define CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_HOOKS_H_

class BrowserWindowInterface;

// Command bar (Ctrl+K, docs/FEATURES-EXTRAS-PLAN.md section 1). Declared here
// with no dependencies, so //chrome/browser/ui:browser_command_controller_impl
// can call it without a cycle; defined in
// //chrome/browser/ui/views/orbverse/command_bar, which //chrome/browser
// links (patch extras/0001). Same split as workspace_ui_hooks.h.
namespace orbverse::command_bar {

// Opens the command bar over `browser`, or closes it when it is already open
// there (IDC_ORB_COMMAND_BAR, Ctrl+K). Normal windows only; the command is
// disabled elsewhere.
void ToggleCommandBar(BrowserWindowInterface* browser);

}  // namespace orbverse::command_bar

#endif  // CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_HOOKS_H_
