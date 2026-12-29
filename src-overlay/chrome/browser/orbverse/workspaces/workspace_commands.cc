// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/workspaces/workspace_commands.h"

#include "base/strings/string_number_conversions.h"
#include "chrome/app/chrome_command_ids.h"
#include "chrome/browser/command_updater.h"
#include "chrome/browser/orbverse/workspaces/workspace_prefs.h"
#include "chrome/browser/orbverse/workspaces/workspace_service.h"
#include "chrome/browser/orbverse/workspaces/workspace_service_factory.h"
#include "chrome/browser/orbverse/workspaces/workspace_ui_hooks.h"
#include "chrome/browser/orbverse/workspaces/workspace_window_controller.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/common/webui_url_constants.h"
#include "chrome/grit/generated_resources.h"
#include "components/prefs/pref_service.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/window_open_disposition.h"
#include "url/gurl.h"

namespace orbverse::workspaces {

namespace {

bool IsShortcutCommand(int command_id) {
  return command_id == IDC_ORB_WORKSPACE_NEXT ||
         command_id == IDC_ORB_WORKSPACE_PREVIOUS ||
         (command_id >= IDC_ORB_WORKSPACE_SHORTCUT_1 &&
          command_id <= IDC_ORB_WORKSPACE_SHORTCUT_9);
}

}  // namespace

bool IsWorkspaceCommand(int command_id) {
  return command_id >= IDC_ORB_WORKSPACES_MENU &&
         command_id <= IDC_ORB_RANGE_LAST;
}

void UpdateWorkspaceCommands(CommandUpdater* command_updater,
                             BrowserWindowInterface* browser) {
  if (!command_updater || !browser) {
    return;
  }
  RegisterAppMenuSection();
  Profile* profile = browser->GetProfile();
  const bool normal =
      browser->GetType() == BrowserWindowInterface::Type::TYPE_NORMAL;
  // Same rule as WorkspaceWindowController::MaybeCreate(); the controller
  // itself may not exist yet when the command controller initializes.
  const bool workspaces = normal && profile->IsRegularProfile() &&
                          WorkspaceServiceFactory::GetForProfile(profile);
  const bool shortcuts =
      workspaces &&
      profile->GetPrefs()->GetBoolean(prefs::kShortcutsEnabled);

  command_updater->UpdateCommandEnabled(IDC_ORB_WORKSPACES_MENU, workspaces);
  command_updater->UpdateCommandEnabled(IDC_ORB_WORKSPACE_NEW, workspaces);
  command_updater->UpdateCommandEnabled(IDC_ORB_WORKSPACES_MANAGE, workspaces);
  command_updater->UpdateCommandEnabled(IDC_ORB_WORKSPACE_SAVE_WINDOW,
                                        workspaces);
  command_updater->UpdateCommandEnabled(IDC_ORB_WORKSPACE_RENAME, workspaces);
  command_updater->UpdateCommandEnabled(IDC_ORB_WORKSPACE_NEXT, shortcuts);
  command_updater->UpdateCommandEnabled(IDC_ORB_WORKSPACE_PREVIOUS, shortcuts);
  for (int id = IDC_ORB_WORKSPACE_SHORTCUT_1; id <= IDC_ORB_WORKSPACE_SHORTCUT_9;
       ++id) {
    command_updater->UpdateCommandEnabled(id, shortcuts);
  }
  const bool profiles = normal && !profile->IsGuestSession();
  command_updater->UpdateCommandEnabled(IDC_ORB_PROFILES_MENU, profiles);
  command_updater->UpdateCommandEnabled(IDC_ORB_PROFILES_MANAGE, profiles);
}

void ExecuteWorkspaceCommand(BrowserWindowInterface* browser, int command_id) {
  if (!browser) {
    return;
  }
  if (command_id == IDC_ORB_PROFILES_MANAGE) {
    ShowSingletonPage(browser, GURL(chrome::kChromeUIOrbverseProfilesURL));
    return;
  }
  WorkspaceWindowController* controller =
      WorkspaceWindowController::From(browser);
  if (!controller) {
    return;
  }
  if (IsShortcutCommand(command_id) &&
      !browser->GetProfile()->GetPrefs()->GetBoolean(
          prefs::kShortcutsEnabled)) {
    return;
  }
  switch (command_id) {
    case IDC_ORB_WORKSPACE_NEW:
    case IDC_ORB_WORKSPACE_SAVE_WINDOW:
      ShowWorkspaceNameBubble(browser, WorkspaceNameBubbleMode::kCreate);
      return;
    case IDC_ORB_WORKSPACE_RENAME:
      if (controller->bound_id()) {
        ShowWorkspaceNameBubble(browser, WorkspaceNameBubbleMode::kRename);
      }
      return;
    case IDC_ORB_WORKSPACES_MANAGE:
    case IDC_ORB_WORKSPACES_MORE:
      ShowSingletonPage(browser, GURL(chrome::kChromeUIWorkspacesURL));
      return;
    case IDC_ORB_WORKSPACE_NEXT:
      controller->OpenRelative(1);
      return;
    case IDC_ORB_WORKSPACE_PREVIOUS:
      controller->OpenRelative(-1);
      return;
    default:
      break;
  }
  if (command_id >= IDC_ORB_WORKSPACE_SHORTCUT_1 &&
      command_id <= IDC_ORB_WORKSPACE_SHORTCUT_9) {
    controller->OpenAtIndex(
        static_cast<size_t>(command_id - IDC_ORB_WORKSPACE_SHORTCUT_1));
    return;
  }
  if (command_id >= IDC_ORB_WORKSPACE_FIRST &&
      command_id <= IDC_ORB_WORKSPACE_LAST) {
    controller->OpenAtIndex(
        static_cast<size_t>(command_id - IDC_ORB_WORKSPACE_FIRST));
  }
}

std::u16string SuggestWorkspaceName(BrowserWindowInterface* browser) {
  WorkspaceWindowController* controller =
      WorkspaceWindowController::From(browser);
  WorkspaceService* service = controller ? controller->service() : nullptr;
  for (size_t n = (service ? service->size() : 0) + 1; n < 1000; ++n) {
    std::u16string name = l10n_util::GetStringFUTF16(
        IDS_ORB_WORKSPACES_SUGGESTED_NAME, base::NumberToString16(n));
    if (!service || !service->HasName(name)) {
      return name;
    }
  }
  return l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_NEW);
}

void ShowSingletonPage(BrowserWindowInterface* browser, const GURL& url) {
  TabStripModel* model = browser->GetTabStripModel();
  for (int i = 0; i < model->count(); ++i) {
    content::WebContents* contents = model->GetWebContentsAt(i);
    const GURL& tab_url = contents->GetVisibleURL();
    if (tab_url.scheme() == url.scheme() && tab_url.host() == url.host()) {
      model->ActivateTabAt(i);
      return;
    }
  }
  browser->OpenGURL(url, WindowOpenDisposition::NEW_FOREGROUND_TAB);
}

}  // namespace orbverse::workspaces
