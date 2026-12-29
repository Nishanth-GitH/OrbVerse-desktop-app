// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

// Browser message under the app-menu button after Orbverse closed while it
// was switching a window between workspaces
// (docs/WORKSPACES-PROFILES-PLAN.md 10.1; docs/DESIGN.md 2.2, "Under the menu
// button: browser messages"). Implements ShowWorkspaceRecoveredMessage() from
// chrome/browser/orbverse/workspaces/workspace_ui_hooks.h.

#include <memory>
#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "base/functional/callback_helpers.h"
#include "base/location.h"
#include "base/memory/weak_ptr.h"
#include "base/task/sequenced_task_runner.h"
#include "base/time/time.h"
#include "chrome/browser/orbverse/workspaces/workspace_ui_hooks.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/views/frame/toolbar_button_provider.h"
#include "chrome/browser/ui/views/toolbar/app_menu_control.h"
#include "chrome/grit/generated_resources.h"
#include "ui/base/base_window.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/models/dialog_model.h"
#include "ui/views/bubble/bubble_border.h"
#include "ui/views/bubble/bubble_dialog_delegate_view.h"
#include "ui/views/bubble/bubble_dialog_model_host.h"
#include "ui/views/widget/widget.h"

namespace orbverse::workspaces {

namespace {

// The message is usually requested while the restored window is still being
// shown; wait for it a little.
constexpr base::TimeDelta kRetryDelay = base::Milliseconds(500);
constexpr int kMaxAttempts = 10;

void ShowWhenVisible(base::WeakPtr<BrowserWindowInterface> weak_browser,
                     std::u16string body,
                     int attempts_left) {
  BrowserWindowInterface* browser = weak_browser.get();
  if (!browser || browser->IsDeleteScheduled()) {
    return;
  }
  ToolbarButtonProvider* toolbar = ToolbarButtonProvider::From(browser);
  AppMenuControl* app_menu = toolbar ? toolbar->GetAppMenuControl() : nullptr;
  const ui::BaseWindow* window = browser->GetWindow();
  const bool ready = window && window->IsVisible() && !window->IsMinimized() &&
                     app_menu && app_menu->IsDrawn();
  if (!ready) {
    if (attempts_left > 0) {
      base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
          FROM_HERE,
          base::BindOnce(&ShowWhenVisible, std::move(weak_browser),
                         std::move(body), attempts_left - 1),
          kRetryDelay);
    }
    // Never shown: the workspaces are saved either way; the message is only
    // information.
    return;
  }

  ui::DialogModel::Button::Params ok_params;
  ok_params.SetLabel(
      l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_RECOVERED_OK));
  ui::DialogModel::Builder builder;
  builder
      .SetTitle(l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_RECOVERED_TITLE))
      .AddParagraph(ui::DialogModelLabel(body))
      .AddOkButton(base::DoNothing(), ok_params);

  auto host = std::make_unique<views::BubbleDialogModelHost>(
      builder.Build(), app_menu->GetAnchor(), views::BubbleBorder::TOP_RIGHT);
  views::Widget* widget = views::BubbleDialogDelegate::CreateBubbleDeprecated(
      std::move(host), views::Widget::InitParams::NATIVE_WIDGET_OWNS_WIDGET);
  // Shown without taking focus from the page the user may already be typing
  // in.
  widget->ShowInactive();
}

}  // namespace

void ShowWorkspaceRecoveredMessage(BrowserWindowInterface* browser,
                                   const std::u16string& body) {
  if (!browser) {
    return;
  }
  ShowWhenVisible(browser->GetWeakPtr(), body, kMaxAttempts);
}

}  // namespace orbverse::workspaces
