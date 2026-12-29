// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/views/orbverse/workspaces/orbverse_app_menu_section.h"

#include <memory>
#include <vector>

#include "chrome/app/chrome_command_ids.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/orbverse/workspaces/workspace.h"
#include "chrome/browser/orbverse/workspaces/workspace_commands.h"
#include "chrome/browser/orbverse/workspaces/workspace_service.h"
#include "chrome/browser/orbverse/workspaces/workspace_ui_hooks.h"
#include "chrome/browser/orbverse/workspaces/workspace_window_controller.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_attributes_entry.h"
#include "chrome/browser/profiles/profile_attributes_storage.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/profiles/profile_window.h"
#include "chrome/browser/profiles/profiles_state.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/toolbar/app_menu_model.h"  // nogncheck
#include "chrome/grit/generated_resources.h"
#include "components/vector_icons/vector_icons.h"
#include "ui/base/accelerators/menu_label_accelerator_util.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/models/image_model.h"
#include "ui/color/color_id.h"
#include "ui/gfx/text_elider.h"

namespace orbverse::workspaces {

namespace {

constexpr int kMenuIconSize = 16;
constexpr size_t kMaxLabelLength = 40;

ui::ImageModel MenuIcon(const gfx::VectorIcon& icon) {
  return ui::ImageModel::FromVectorIcon(icon, ui::kColorMenuIcon,
                                        kMenuIconSize);
}

std::u16string MenuLabel(const std::u16string& text) {
  return ui::EscapeMenuLabelAmpersands(
      gfx::TruncateString(text, kMaxLabelLength, gfx::CHARACTER_BREAK));
}

std::vector<ProfileAttributesEntry*> GetListedProfiles() {
  ProfileManager* manager = g_browser_process->profile_manager();
  if (!manager) {
    return {};
  }
  std::vector<ProfileAttributesEntry*> out;
  for (ProfileAttributesEntry* entry :
       manager->GetProfileAttributesStorage()
           .GetAllProfilesAttributesSortedForDisplay()) {
    if (!entry->IsOmitted()) {
      out.push_back(entry);
    }
  }
  return out;
}

}  // namespace

// WorkspacesMenuModel --------------------------------------------------------

WorkspacesMenuModel::WorkspacesMenuModel(
    ui::SimpleMenuModel::Delegate* app_menu_delegate,
    BrowserWindowInterface* browser)
    : SimpleMenuModel(this),
      app_menu_delegate_(app_menu_delegate),
      browser_(browser) {
  AddTitle(l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_TITLE));
  WorkspaceWindowController* controller =
      WorkspaceWindowController::From(browser);
  if (!controller) {
    return;
  }
  WorkspaceService* service = controller->service();
  can_switch_ = controller->CanSwitch();
  const std::optional<base::Uuid>& bound = controller->bound_id();

  if (!bound) {
    AddItemWithIcon(
        IDC_ORB_WORKSPACE_SAVE_WINDOW,
        l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_SAVE_WINDOW),
        MenuIcon(vector_icons::kOrbversePlusIcon));
  }

  const std::u16string cant_save =
      l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_CANT_SAVE);
  const bool saving_ok = service->can_save();
  size_t row = 0;
  for (const Workspace* workspace : service->GetAll()) {
    if (row == kMaxRows) {
      AddItem(IDC_ORB_WORKSPACES_MORE,
              l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_MORE));
      break;
    }
    const int command_id = IDC_ORB_WORKSPACE_FIRST + static_cast<int>(row);
    const std::u16string tab_count = l10n_util::GetPluralStringFUTF16(
        IDS_ORB_WORKSPACES_TAB_COUNT, static_cast<int>(workspace->tabs.size()));
    AddCheckItem(command_id, MenuLabel(workspace->name));
    const size_t index = GetIndexOfCommandId(command_id).value();
    SetSecondaryLabel(index, saving_ok ? tab_count : cant_save);
    SetIcon(index, MenuIcon(vector_icons::kOrbverseLayersIcon));
    SetAccessibleNameAt(
        index, l10n_util::GetStringFUTF16(IDS_ORB_WORKSPACES_ROW_ACCESSIBLE,
                                          workspace->name, tab_count));
    rows_[command_id] = workspace->id;
    if (bound == workspace->id) {
      checked_command_ = command_id;
    }
    ++row;
  }

  // Rendered as an 8 px gap by the menus patch (ui/0003).
  AddSeparator(ui::NORMAL_SEPARATOR);
  if (bound) {
    AddItemWithIcon(IDC_ORB_WORKSPACE_NEW,
                    l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_NEW),
                    MenuIcon(vector_icons::kOrbversePlusIcon));
  }
  AddItemWithIcon(IDC_ORB_WORKSPACES_MANAGE,
                  l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_MANAGE),
                  MenuIcon(vector_icons::kOrbverseSettingsIcon));
}

WorkspacesMenuModel::~WorkspacesMenuModel() = default;

bool WorkspacesMenuModel::IsCommandIdChecked(int command_id) const {
  return checked_command_ == command_id;
}

bool WorkspacesMenuModel::IsCommandIdEnabled(int command_id) const {
  if (command_id == IDC_ORB_WORKSPACES_MANAGE ||
      command_id == IDC_ORB_WORKSPACES_MORE) {
    return true;
  }
  if (rows_.contains(command_id)) {
    // The current row stays enabled (it only shows the check).
    return can_switch_ || checked_command_ == command_id;
  }
  return can_switch_;
}

void WorkspacesMenuModel::ExecuteCommand(int command_id, int event_flags) {
  auto it = rows_.find(command_id);
  if (it != rows_.end()) {
    if (WorkspaceWindowController* controller =
            WorkspaceWindowController::From(browser_)) {
      controller->Open(it->second);
    }
    return;
  }
  ExecuteWorkspaceCommand(browser_, command_id);
}

// ProfilesMenuModel ----------------------------------------------------------

ProfilesMenuModel::ProfilesMenuModel(
    ui::SimpleMenuModel::Delegate* app_menu_delegate,
    BrowserWindowInterface* browser)
    : SimpleMenuModel(this), app_menu_delegate_(app_menu_delegate) {
  AddTitle(l10n_util::GetStringUTF16(IDS_ORB_PROFILES_TITLE));
  const base::FilePath current_path =
      browser->GetProfile()->GetOriginalProfile()->GetPath();
  std::vector<ProfileAttributesEntry*> entries = GetListedProfiles();

  int next_id = IDC_ORB_PROFILE_FIRST;
  auto add_row = [&](ProfileAttributesEntry* entry, bool current) {
    const int command_id = next_id++;
    if (current) {
      AddCheckItem(command_id, MenuLabel(entry->GetName()));
      current_command_ = command_id;
    } else {
      AddItem(command_id, MenuLabel(entry->GetName()));
      other_profiles_[command_id] = entry->GetPath();
    }
    const size_t index = GetIndexOfCommandId(command_id).value();
    SetSecondaryLabel(index, l10n_util::GetStringUTF16(
                                 current ? IDS_ORB_PROFILES_THIS_WINDOW
                                         : IDS_ORB_PROFILES_NEW_WINDOW));
    SetIcon(index, MenuIcon(vector_icons::kOrbverseUsersIcon));
  };
  for (ProfileAttributesEntry* entry : entries) {
    if (entry->GetPath() == current_path) {
      add_row(entry, true);
      break;
    }
  }
  for (ProfileAttributesEntry* entry : entries) {
    if (next_id > IDC_ORB_PROFILE_LAST) {
      break;
    }
    if (entry->GetPath() != current_path) {
      add_row(entry, false);
    }
  }

  AddSeparator(ui::NORMAL_SEPARATOR);
  if (::profiles::IsProfileCreationAllowed()) {
    AddItemWithIcon(IDC_ADD_NEW_PROFILE,
                    l10n_util::GetStringUTF16(IDS_ORB_PROFILES_ADD),
                    MenuIcon(vector_icons::kOrbversePlusIcon));
  }
  AddItemWithIcon(IDC_NEW_INCOGNITO_WINDOW,
                  l10n_util::GetStringUTF16(IDS_ORB_PROFILES_PRIVATE_WINDOW),
                  MenuIcon(vector_icons::kOrbverseHatGlassesIcon));
  AddItemWithIcon(IDC_ORB_PROFILES_MANAGE,
                  l10n_util::GetStringUTF16(IDS_ORB_PROFILES_MANAGE),
                  MenuIcon(vector_icons::kOrbverseSettingsIcon));
}

ProfilesMenuModel::~ProfilesMenuModel() = default;

bool ProfilesMenuModel::IsCommandIdChecked(int command_id) const {
  return current_command_ == command_id;
}

bool ProfilesMenuModel::IsCommandIdEnabled(int command_id) const {
  if (command_id >= IDC_ORB_PROFILE_FIRST &&
      command_id <= IDC_ORB_PROFILE_LAST) {
    return true;
  }
  return app_menu_delegate_ &&
         app_menu_delegate_->IsCommandIdEnabled(command_id);
}

bool ProfilesMenuModel::GetAcceleratorForCommandId(
    int command_id,
    ui::Accelerator* accelerator) const {
  return app_menu_delegate_ &&
         app_menu_delegate_->GetAcceleratorForCommandId(command_id,
                                                        accelerator);
}

void ProfilesMenuModel::ExecuteCommand(int command_id, int event_flags) {
  auto it = other_profiles_.find(command_id);
  if (it != other_profiles_.end()) {
    ::profiles::SwitchToProfile(it->second, /*always_create=*/false);
    return;
  }
  if (command_id == current_command_) {
    return;
  }
  if (app_menu_delegate_) {
    app_menu_delegate_->ExecuteCommand(command_id, event_flags);
  }
}

// Hook -----------------------------------------------------------------------

void AddWorkspacesAndProfilesRows(AppMenuModel* model) {
  BrowserWindowInterface* browser = model->browser();
  if (!browser ||
      browser->GetType() != BrowserWindowInterface::Type::TYPE_NORMAL) {
    return;
  }
  if (WorkspaceWindowController::From(browser)) {
    ui::SimpleMenuModel* workspaces = model->OrbverseAdoptSubMenu(
        std::make_unique<WorkspacesMenuModel>(model, browser));
    model->AddSubMenuWithStringIdAndIcon(
        IDC_ORB_WORKSPACES_MENU, IDS_ORB_WORKSPACES_TITLE, workspaces,
        MenuIcon(vector_icons::kOrbverseLayersIcon));
  }
  // DESIGN.md 5: the Profiles row only exists with more than one profile.
  Profile* profile = browser->GetProfile();
  if (!profile->IsGuestSession() && GetListedProfiles().size() > 1) {
    ui::SimpleMenuModel* profiles_menu = model->OrbverseAdoptSubMenu(
        std::make_unique<ProfilesMenuModel>(model, browser));
    model->AddSubMenuWithStringIdAndIcon(
        IDC_ORB_PROFILES_MENU, IDS_ORB_PROFILES_TITLE, profiles_menu,
        MenuIcon(vector_icons::kOrbverseUsersIcon));
  }
}

void RegisterAppMenuSection() {
  AppMenuModel::SetOrbverseWorkspacesProfilesHook(
      &AddWorkspacesAndProfilesRows);
  StartAvatarButtonUpdater();
}

}  // namespace orbverse::workspaces
