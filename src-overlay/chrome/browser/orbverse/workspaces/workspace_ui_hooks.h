// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_UI_HOOKS_H_
#define CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_UI_HOOKS_H_

#include <string>

#include "base/functional/callback_forward.h"

class BrowserWindowInterface;

// Window UI used by the workspace controller and commands. Declared here
// (no views dependency) and defined in
// //chrome/browser/ui/views/orbverse/workspaces, which //chrome/browser links
// (patch workspaces/0004). Same split as chrome::Show...Dialog().
namespace orbverse::workspaces {

enum class SwitchAnimationStep {
  // Old tabs fade out (100 ms).
  kFadeOut,
  // New tabs fade in with an 8 px glide (180 ms).
  kFadeIn,
};

// Animates the tab strip region of `browser` (plan 12). `forward` = moving
// down the workspace list (glide from the right). `done` runs when the step
// ends, at once when animations are off (Windows "Show animations" off /
// reduced motion), and also when the animation is aborted.
void AnimateWorkspaceSwitch(BrowserWindowInterface* browser,
                            SwitchAnimationStep step,
                            bool forward,
                            base::OnceClosure done);

// Jumps any running switch animation to its end state (input during the
// animation, window closing).
void FinishWorkspaceSwitchAnimation(BrowserWindowInterface* browser);

enum class WorkspaceNameBubbleMode {
  // "New workspace": bound window -> new empty workspace; unsaved window ->
  // the window's tabs become the workspace.
  kCreate,
  kRename,
};

// Shows the prompt card under the app-menu button (plan 8.5).
void ShowWorkspaceNameBubble(BrowserWindowInterface* browser,
                             WorkspaceNameBubbleMode mode);

// Browser message under the app-menu button after Orbverse closed while it
// was switching workspaces (plan 10.1): title "Orbverse closed while
// switching workspaces", `body` ("Home and Work are saved.") and OK. Waits a
// few seconds for the window to become visible; never shown otherwise.
void ShowWorkspaceRecoveredMessage(BrowserWindowInterface* browser,
                                   const std::u16string& body);

// Polite screen reader announcement in `browser` (plan 13).
void AnnounceWorkspaceText(BrowserWindowInterface* browser,
                           const std::u16string& text);

// Registers the Workspaces/Profiles rows with the Orbverse app menu
// (AppMenuModel::SetOrbverseWorkspacesProfilesHook, ui/0005). Idempotent;
// called for every new window by UpdateWorkspaceCommands().
void RegisterAppMenuSection();

}  // namespace orbverse::workspaces

#endif  // CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_UI_HOOKS_H_
