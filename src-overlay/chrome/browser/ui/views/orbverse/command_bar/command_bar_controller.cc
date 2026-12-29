// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

// Opens and closes the command bar (docs/FEATURES-EXTRAS-PLAN.md 1.3).
// Defines orbverse::command_bar::ToggleCommandBar() declared in
// chrome/browser/orbverse/command_bar/command_bar_hooks.h.

#include <algorithm>
#include <memory>
#include <utility>

#include "base/callback_list.h"
#include "base/functional/bind.h"
#include "base/location.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/no_destructor.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/orbverse/command_bar/command_bar_hooks.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/views/frame/browser_view.h"  // nogncheck
#include "chrome/browser/ui/views/orbverse/command_bar/command_bar_style.h"
#include "chrome/browser/ui/views/orbverse/command_bar/command_bar_view.h"
#include "chrome/grit/generated_resources.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/views/bubble/bubble_anchor.h"
#include "ui/views/bubble/bubble_border.h"
#include "ui/views/bubble/bubble_dialog_delegate_view.h"
#include "ui/views/controls/textfield/textfield.h"
#include "ui/views/widget/widget.h"

namespace orbverse::command_bar {

namespace {

// The card: a bubble with no anchor view, centred on the page area 8 px under
// the address row (window y = 92 with the Orbverse toolbar). Pop background,
// radius 18, padding 8, the bubble shadow without an outline, no scrim. The
// show and hide motion (150 ms fade and 6 px slide, none under reduced
// motion) comes from ui/0007 and ui/0010, which animate every bubble.
class CommandBarBubble : public views::BubbleDialogDelegate {
 public:
  CommandBarBubble(BrowserWindowInterface* browser,
                   int width,
                   int max_list_height,
                   base::RepeatingClosure close,
                   base::RepeatingCallback<void(base::OnceClosure)> run)
      : views::BubbleDialogDelegate(views::BubbleAnchor(),
                                    views::BubbleBorder::TOP_CENTER) {
    SetButtons(static_cast<int>(ui::mojom::DialogButton::kNone));
    SetShowCloseButton(false);
    SetShowTitle(false);
    SetAccessibleTitle(
        l10n_util::GetStringUTF16(IDS_ORBVERSE_CMDBAR_ACCESSIBLE_NAME));
    set_margins(gfx::Insets(style::kCardPadding));
    set_corner_radius(style::kCardRadius);
    set_fixed_width(width);
    set_border_style({.draw_border_stroke = false});
    view_ = SetContentsView(std::make_unique<CommandBarView>(
        browser, max_list_height, this, std::move(close), std::move(run)));
    SetInitiallyFocusedView(view_->textfield());
  }
  CommandBarBubble(const CommandBarBubble&) = delete;
  CommandBarBubble& operator=(const CommandBarBubble&) = delete;
  ~CommandBarBubble() override = default;

 private:
  raw_ptr<CommandBarView> view_ = nullptr;
};

// One bar at a time for the whole browser: opening it in another window
// closes the first one (it would close on deactivation anyway).
class CommandBarController {
 public:
  static CommandBarController& Get() {
    static base::NoDestructor<CommandBarController> instance;
    return *instance;
  }

  CommandBarController() = default;
  CommandBarController(const CommandBarController&) = delete;
  CommandBarController& operator=(const CommandBarController&) = delete;

  void Toggle(BrowserWindowInterface* browser) {
    if (widget_ && !closing_ && browser_.get() == browser) {
      Close();
      return;
    }
    // Called from the browser's accelerator or menu, never from inside the
    // bar, so an old bar can be destroyed right away.
    Reset();
    Show(browser);
  }

 private:
  void Show(BrowserWindowInterface* browser) {
    BrowserView* browser_view = BrowserView::GetBrowserViewForBrowser(browser);
    if (!browser_view || !browser_view->GetWidget()) {
      return;
    }
    views::View* page = browser_view->contents_container();
    const gfx::Rect area = page && page->GetVisibleBounds().height() > 0
                               ? page->GetBoundsInScreen()
                               : browser_view->GetBoundsInScreen();
    // Width min(600, window - 32); height up to min(560, window - 140).
    const int width = std::max(
        200, std::min(style::kMaxWidth, browser_view->width() - 32));
    const int max_height =
        std::min(style::kMaxHeight, browser_view->height() - 140);
    const int max_list_height =
        std::max(style::kRowHeight * 3,
                 max_height - 2 * style::kCardPadding - style::kFieldHeight -
                     style::kFooterHeight - 6);

    browser_ = browser->GetWeakPtr();
    browser_closed_ = browser->RegisterBrowserDidClose(base::BindRepeating(
        &CommandBarController::OnBrowserClosed, base::Unretained(this)));
    // base::Unretained: the controller is never destroyed (NoDestructor).
    delegate_ = std::make_unique<CommandBarBubble>(
        browser, width, max_list_height,
        base::BindRepeating(&CommandBarController::Close,
                            base::Unretained(this)),
        base::BindRepeating(&CommandBarController::CloseThenRun,
                            base::Unretained(this)));
    delegate_->SetAnchorRect(gfx::Rect(area.x(), area.y() + 8, area.width(), 0));
    delegate_->set_parent_window(browser_view->GetWidget()->GetNativeView());
    closing_ = false;
    widget_ = views::BubbleDialogDelegate::CreateBubble(
        delegate_.get(),
        base::BindOnce(&CommandBarController::OnWidgetClosed,
                       weak_factory_.GetWeakPtr(), ++generation_));
    widget_->Show();
  }

  // Asks the widget to close; OnWidgetClosed() does the rest.
  void Close() {
    if (widget_ && !closing_) {
      widget_->Close();
    }
  }

  // Closes the bar, then runs `run` (the picked row) once the bar is gone.
  void CloseThenRun(base::OnceClosure run) {
    Close();
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(FROM_HERE,
                                                             std::move(run));
  }

  // The bubble was closed (Esc, a pick, Ctrl+K, deactivation...). This can
  // run inside the bar's own event handler, so the widget is only hidden
  // here and destroyed from a task.
  void OnWidgetClosed(int generation, views::Widget::ClosedReason reason) {
    if (generation != generation_ || !widget_) {
      return;
    }
    closing_ = true;
    widget_->Hide();
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(&CommandBarController::ResetIfGeneration,
                                  weak_factory_.GetWeakPtr(), generation));
  }

  void ResetIfGeneration(int generation) {
    if (generation == generation_) {
      Reset();
    }
  }

  void OnBrowserClosed(BrowserWindowInterface* browser) {
    // The window is going away; take the bar (and its model, which points at
    // the window's profile) with it.
    if (browser_.get() == browser) {
      Reset();
    }
  }

  void Reset() {
    ++generation_;
    browser_closed_ = {};
    // The widget before its delegate (the delegate must outlive it).
    widget_.reset();
    delegate_.reset();
    browser_.reset();
    closing_ = false;
  }

  base::WeakPtr<BrowserWindowInterface> browser_;
  base::CallbackListSubscription browser_closed_;
  std::unique_ptr<CommandBarBubble> delegate_;
  std::unique_ptr<views::Widget> widget_;
  bool closing_ = false;
  int generation_ = 0;
  base::WeakPtrFactory<CommandBarController> weak_factory_{this};
};

}  // namespace

void ToggleCommandBar(BrowserWindowInterface* browser) {
  if (browser) {
    CommandBarController::Get().Toggle(browser);
  }
}

}  // namespace orbverse::command_bar
