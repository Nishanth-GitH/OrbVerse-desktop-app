// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_WORKSPACES_ORBVERSE_APP_MENU_SECTION_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_WORKSPACES_ORBVERSE_APP_MENU_SECTION_H_

#include <map>
#include <optional>

#include "base/files/file_path.h"
#include "base/memory/raw_ptr.h"
#include "base/uuid.h"
#include "ui/menus/simple_menu_model.h"

class AppMenuModel;
class BrowserWindowInterface;

namespace orbverse::workspaces {

// "Workspaces" submenu (design/pictures-new/WorkspaceSwitch.png): title,
// two-line rows (name, "N tabs") with a check on this window's workspace,
// then "New workspace" and "Manage workspaces". In an unsaved window the
// first row is "Save this window as a workspace".
class WorkspacesMenuModel : public ui::SimpleMenuModel,
                            public ui::SimpleMenuModel::Delegate {
 public:
  // Rows shown before "More workspaces…" (plan 8.2).
  static constexpr size_t kMaxRows = 30;

  WorkspacesMenuModel(ui::SimpleMenuModel::Delegate* app_menu_delegate,
                      BrowserWindowInterface* browser);
  WorkspacesMenuModel(const WorkspacesMenuModel&) = delete;
  WorkspacesMenuModel& operator=(const WorkspacesMenuModel&) = delete;
  ~WorkspacesMenuModel() override;

  // ui::SimpleMenuModel::Delegate:
  bool IsCommandIdChecked(int command_id) const override;
  bool IsCommandIdEnabled(int command_id) const override;
  void ExecuteCommand(int command_id, int event_flags) override;

 private:
  raw_ptr<ui::SimpleMenuModel::Delegate> app_menu_delegate_;
  raw_ptr<BrowserWindowInterface> browser_;
  std::map<int, base::Uuid> rows_;
  std::optional<int> checked_command_;
  bool can_switch_ = false;
};

// "Profiles" submenu (design/pictures-new/ProfileSwitch.png): this profile
// first, checked, "This window"; other profiles "Opens in a new window";
// then "Add profile", "Private window", "Manage profiles". Replaces
// Chromium's profile submenu (no Google account, Guest, Customize or Close
// rows) in the Orbverse app menu.
class ProfilesMenuModel : public ui::SimpleMenuModel,
                          public ui::SimpleMenuModel::Delegate {
 public:
  static constexpr size_t kMaxRows = 30;

  ProfilesMenuModel(ui::SimpleMenuModel::Delegate* app_menu_delegate,
                    BrowserWindowInterface* browser);
  ProfilesMenuModel(const ProfilesMenuModel&) = delete;
  ProfilesMenuModel& operator=(const ProfilesMenuModel&) = delete;
  ~ProfilesMenuModel() override;

  // ui::SimpleMenuModel::Delegate:
  bool IsCommandIdChecked(int command_id) const override;
  bool IsCommandIdEnabled(int command_id) const override;
  bool GetAcceleratorForCommandId(int command_id,
                                  ui::Accelerator* accelerator) const override;
  void ExecuteCommand(int command_id, int event_flags) override;

 private:
  raw_ptr<ui::SimpleMenuModel::Delegate> app_menu_delegate_;
  std::map<int, base::FilePath> other_profiles_;
  std::optional<int> current_command_;
};

// The function registered with AppMenuModel::
// SetOrbverseWorkspacesProfilesHook(): adds the "Workspaces" row and, with
// more than one profile, the "Profiles" row.
void AddWorkspacesAndProfilesRows(AppMenuModel* model);

// Shows or hides the toolbar profile button of open regular windows when a
// profile is added or removed (profiles P04; orbverse_avatar_button_updater.cc).
// Idempotent.
void StartAvatarButtonUpdater();

}  // namespace orbverse::workspaces

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_WORKSPACES_ORBVERSE_APP_MENU_SECTION_H_
