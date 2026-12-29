// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

// "New workspace" / "Rename workspace" prompt card under the toolbar
// (design/pictures-new/WorkspaceNew.png, docs/WORKSPACES-PROFILES-PLAN.md
// 8.5). Built with ui::DialogModel, so Enter = default button, Esc = cancel
// and focus returns to the window as for every Chromium bubble.

#include <memory>
#include <optional>
#include <utility>

#include "base/functional/bind.h"
#include "base/memory/weak_ptr.h"
#include "base/uuid.h"
#include "chrome/browser/orbverse/workspaces/workspace.h"
#include "chrome/browser/orbverse/workspaces/workspace_commands.h"
#include "chrome/browser/orbverse/workspaces/workspace_service.h"
#include "chrome/browser/orbverse/workspaces/workspace_ui_hooks.h"
#include "chrome/browser/orbverse/workspaces/workspace_window_controller.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/views/frame/toolbar_button_provider.h"  // nogncheck
#include "chrome/grit/generated_resources.h"
#include "ui/base/interaction/element_identifier.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/models/dialog_model.h"
#include "ui/views/bubble/bubble_border.h"
#include "ui/views/bubble/bubble_dialog_model_host.h"
#include "ui/views/widget/widget.h"

namespace orbverse::workspaces {

namespace {

DEFINE_LOCAL_ELEMENT_IDENTIFIER_VALUE(kWorkspaceNameFieldId);

class NameDialogDelegate : public ui::DialogModelDelegate {
 public:
  NameDialogDelegate(base::WeakPtr<BrowserWindowInterface> browser,
                     WorkspaceNameBubbleMode mode,
                     std::optional<base::Uuid> workspace_id)
      : browser_(std::move(browser)),
        mode_(mode),
        workspace_id_(std::move(workspace_id)) {}

  // Returns false to keep the card open (empty name).
  bool OnAccept() {
    const ui::DialogModelTextfield* field =
        dialog_model()->GetTextfieldByUniqueId(kWorkspaceNameFieldId);
    const std::u16string name = field ? SanitizeName(field->text()) : u"";
    if (name.empty()) {
      return false;
    }
    BrowserWindowInterface* browser = browser_.get();
    WorkspaceWindowController* controller =
        browser ? WorkspaceWindowController::From(browser) : nullptr;
    if (!controller) {
      return true;
    }
    if (mode_ == WorkspaceNameBubbleMode::kRename) {
      if (workspace_id_) {
        controller->service()->Rename(*workspace_id_, name);
      }
    } else {
      controller->CreateWorkspace(name);
    }
    return true;
  }

 private:
  base::WeakPtr<BrowserWindowInterface> browser_;
  const WorkspaceNameBubbleMode mode_;
  const std::optional<base::Uuid> workspace_id_;
};

}  // namespace

void ShowWorkspaceNameBubble(BrowserWindowInterface* browser,
                             WorkspaceNameBubbleMode mode) {
  WorkspaceWindowController* controller =
      WorkspaceWindowController::From(browser);
  ToolbarButtonProvider* toolbar = ToolbarButtonProvider::From(browser);
  if (!controller || !toolbar || !controller->CanSwitch()) {
    return;
  }
  const Workspace* current = controller->bound_workspace();
  if (mode == WorkspaceNameBubbleMode::kRename && !current) {
    return;
  }

  auto delegate = std::make_unique<NameDialogDelegate>(
      browser->GetWeakPtr(), mode,
      current ? std::optional<base::Uuid>(current->id) : std::nullopt);
  NameDialogDelegate* delegate_ptr = delegate.get();

  ui::DialogModel::Builder builder(std::move(delegate));
  std::u16string initial_text;
  if (mode == WorkspaceNameBubbleMode::kRename) {
    builder.SetTitle(l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_RENAME_TITLE));
    initial_text = current->name;
  } else {
    builder.SetTitle(l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_NEW));
    builder.AddParagraph(ui::DialogModelLabel(
        current ? l10n_util::GetStringFUTF16(IDS_ORB_WORKSPACES_NEW_BODY,
                                             current->name)
                : l10n_util::GetPluralStringFUTF16(
                      IDS_ORB_WORKSPACES_SAVE_BODY,
                      controller->GetTabCount())));
    initial_text = SuggestWorkspaceName(browser);
  }

  ui::DialogModelTextfield::Params field_params;
  field_params.SetAccessibleName(
      l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_NAME_LABEL));
  ui::DialogModel::Button::Params ok_params;
  ok_params.SetLabel(l10n_util::GetStringUTF16(
      mode == WorkspaceNameBubbleMode::kRename ? IDS_ORB_WORKSPACES_SAVE
                                               : IDS_ORB_WORKSPACES_CREATE));
  builder
      .AddTextfield(kWorkspaceNameFieldId, std::u16string(), initial_text,
                    field_params)
      .SetInitiallyFocusedField(kWorkspaceNameFieldId)
      // base::Unretained: the delegate is owned by the model that owns this
      // callback.
      .AddOkButton(base::BindRepeating(&NameDialogDelegate::OnAccept,
                                       base::Unretained(delegate_ptr)),
                   ok_params)
      .AddCancelButton(base::DoNothing());

  auto host = std::make_unique<views::BubbleDialogModelHost>(
      builder.Build(), toolbar->GetBubbleAnchor(std::nullopt),
      views::BubbleBorder::TOP_RIGHT);
  views::Widget* widget = views::BubbleDialogDelegate::CreateBubbleDeprecated(
      std::move(host), views::Widget::InitParams::NATIVE_WIDGET_OWNS_WIDGET);
  widget->Show();
}

}  // namespace orbverse::workspaces
