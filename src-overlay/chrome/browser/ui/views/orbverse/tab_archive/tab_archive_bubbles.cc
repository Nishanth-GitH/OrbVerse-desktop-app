// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

// Opens and closes the archive panel and the one-time teaching card
// (docs/TAB-ARCHIVE.md "Panel", "Teaching card"). Defines
// orbverse::tab_archive::ShowTabArchivePanel() and
// ShowTabArchiveTeachingBubble(), declared in
// chrome/browser/orbverse/tab_archive/tab_archive_commands.h.

#include <memory>
#include <optional>
#include <utility>

#include "base/callback_list.h"
#include "base/functional/bind.h"
#include "base/location.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/no_destructor.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_commands.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_service.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_service_factory.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/views/frame/browser_view.h"  // nogncheck
#include "chrome/browser/ui/views/frame/toolbar_button_provider.h"  // nogncheck
#include "chrome/browser/ui/views/orbverse/tab_archive/tab_archive_button.h"
#include "chrome/browser/ui/views/orbverse/tab_archive/tab_archive_panel_view.h"
#include "chrome/browser/ui/views/orbverse/tab_archive/tab_archive_style.h"
#include "chrome/grit/generated_resources.h"
#include "components/vector_icons/vector_icons.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/models/image_model.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/bubble/bubble_anchor.h"
#include "ui/views/bubble/bubble_border.h"
#include "ui/views/bubble/bubble_dialog_delegate_view.h"
#include "ui/views/controls/button/image_button.h"
#include "ui/views/controls/button/image_button_factory.h"
#include "ui/views/controls/image_view.h"
#include "ui/views/controls/label.h"
#include "ui/views/controls/textfield/textfield.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/view.h"
#include "ui/views/widget/widget.h"

namespace orbverse::tab_archive {

namespace {

// The archive button of `browser` that is on screen (horizontal strip or
// vertical header), if any.
views::View* FindDrawnButton(views::View* root) {
  if (!root) {
    return nullptr;
  }
  if (root->GetID() == kTabArchiveButtonViewId && root->IsDrawn()) {
    return root;
  }
  for (views::View* child : root->children()) {
    if (views::View* found = FindDrawnButton(child)) {
      return found;
    }
  }
  return nullptr;
}

views::View* FindArchiveButton(BrowserWindowInterface* browser) {
  BrowserView* browser_view = BrowserView::GetBrowserViewForBrowser(browser);
  return browser_view ? FindDrawnButton(browser_view) : nullptr;
}

// The panel: a pop card (radius 18, padding 8, the bubble shadow without an
// outline) under the archive button. The show/hide motion (150 ms fade and
// 6 px slide, none under reduced motion) comes from ui/0007 and ui/0010,
// which animate every bubble.
class TabArchivePanelBubble : public views::BubbleDialogDelegate {
 public:
  TabArchivePanelBubble(views::BubbleAnchor anchor,
                        views::BubbleBorder::Arrow arrow,
                        BrowserWindowInterface* browser,
                        TabArchiveService* service,
                        base::RepeatingClosure close,
                        base::RepeatingCallback<void(base::OnceClosure)> run)
      : views::BubbleDialogDelegate(std::move(anchor), arrow) {
    SetButtons(static_cast<int>(ui::mojom::DialogButton::kNone));
    SetShowCloseButton(false);
    SetShowTitle(false);
    SetAccessibleTitle(l10n_util::GetStringUTF16(IDS_ORB_TAB_ARCHIVE_TITLE));
    set_margins(gfx::Insets(style::kCardPadding));
    set_corner_radius(style::kCardRadius);
    set_fixed_width(style::kPanelWidth);
    set_border_style({.draw_border_stroke = false});
    view_ = SetContentsView(std::make_unique<TabArchivePanelView>(
        browser, service, this, std::move(close), std::move(run)));
    SetInitiallyFocusedView(view_->textfield());
  }
  TabArchivePanelBubble(const TabArchivePanelBubble&) = delete;
  TabArchivePanelBubble& operator=(const TabArchivePanelBubble&) = delete;
  ~TabArchivePanelBubble() override = default;

 private:
  raw_ptr<TabArchivePanelView> view_ = nullptr;
};

// "Idle tabs are archived" (docs/TAB-ARCHIVE.md "Teaching card"): prompt
// card shape (pop, radius 18, padding 18) with the 18 px archive icon, the
// title at weight 500, an x and the body in dim. It never takes focus, so
// typing in the page goes on; it stays until the x, the archive button or
// the panel closes it.
class TeachingBubble : public views::BubbleDialogDelegate {
 public:
  TeachingBubble(views::View* anchor, base::RepeatingClosure close)
      : views::BubbleDialogDelegate(anchor, views::BubbleBorder::TOP_LEFT) {
    SetButtons(static_cast<int>(ui::mojom::DialogButton::kNone));
    SetShowCloseButton(false);
    SetShowTitle(false);
    SetCanActivate(false);
    set_close_on_deactivate(false);
    set_focus_traversable_from_anchor_view(false);
    SetAccessibleTitle(
        l10n_util::GetStringUTF16(IDS_ORB_TAB_ARCHIVE_TEACHING_TITLE));
    set_margins(gfx::Insets(style::kTeachingPadding));
    set_corner_radius(style::kCardRadius);
    set_fixed_width(style::kTeachingWidth);
    set_border_style({.draw_border_stroke = false});

    auto contents = std::make_unique<views::View>();
    contents->SetLayoutManager(std::make_unique<views::BoxLayout>(
        views::BoxLayout::Orientation::kVertical, gfx::Insets(), 10));

    auto header = std::make_unique<views::View>();
    auto* header_layout =
        header->SetLayoutManager(std::make_unique<views::BoxLayout>(
            views::BoxLayout::Orientation::kHorizontal, gfx::Insets(), 10));
    header_layout->set_cross_axis_alignment(
        views::BoxLayout::CrossAxisAlignment::kCenter);
    header->AddChildView(std::make_unique<views::ImageView>(
        ui::ImageModel::FromVectorIcon(vector_icons::kOrbverseArchiveIcon,
                                       style::kInk, 18)));
    auto* title = header->AddChildView(std::make_unique<views::Label>(
        l10n_util::GetStringUTF16(IDS_ORB_TAB_ARCHIVE_TEACHING_TITLE)));
    title->SetFontList(
        style::TextFont(13).DeriveWithWeight(gfx::Font::Weight::MEDIUM));
    title->SetEnabledColor(style::kInk);
    title->SetAutoColorReadabilityEnabled(false);
    title->SetHorizontalAlignment(gfx::ALIGN_LEFT);
    header_layout->SetFlexForView(title, 1);
    auto close_button = views::CreateVectorImageButtonWithNativeTheme(
        std::move(close), vector_icons::kOrbverseXIcon, 16, style::kDim);
    close_button->SetTooltipText(
        l10n_util::GetStringUTF16(IDS_ORB_TAB_ARCHIVE_CLOSE));
    close_button->GetViewAccessibility().SetName(
        l10n_util::GetStringUTF16(IDS_ORB_TAB_ARCHIVE_CLOSE));
    header->AddChildView(std::move(close_button));
    contents->AddChildView(std::move(header));

    auto* body = contents->AddChildView(std::make_unique<views::Label>(
        l10n_util::GetStringUTF16(IDS_ORB_TAB_ARCHIVE_TEACHING_BODY)));
    body->SetFontList(style::TextFont(13));
    body->SetEnabledColor(style::kDim);
    body->SetAutoColorReadabilityEnabled(false);
    body->SetHorizontalAlignment(gfx::ALIGN_LEFT);
    body->SetMultiLine(true);
    SetContentsView(std::move(contents));
  }
  TeachingBubble(const TeachingBubble&) = delete;
  TeachingBubble& operator=(const TeachingBubble&) = delete;
  ~TeachingBubble() override = default;
};

// One panel and one teaching card at a time for the whole browser. Widgets
// are client-owned; closing can happen inside the bubble's own event
// handler, so a closed widget is hidden at once and destroyed from a task.
class TabArchiveBubbles {
 public:
  static TabArchiveBubbles& Get() {
    static base::NoDestructor<TabArchiveBubbles> instance;
    return *instance;
  }

  TabArchiveBubbles() = default;
  TabArchiveBubbles(const TabArchiveBubbles&) = delete;
  TabArchiveBubbles& operator=(const TabArchiveBubbles&) = delete;

  void TogglePanel(BrowserWindowInterface* browser) {
    CloseTeaching();
    if (panel_.widget && !panel_.closing && panel_.browser.get() == browser) {
      ClosePanel();
      return;
    }
    panel_.Reset();
    ShowPanel(browser);
  }

  bool ShowTeaching(BrowserWindowInterface* browser) {
    views::View* button = FindArchiveButton(browser);
    if (!button || panel_.widget) {
      return false;
    }
    teaching_.Reset();
    teaching_.browser = browser->GetWeakPtr();
    teaching_.browser_closed =
        browser->RegisterBrowserDidClose(base::BindRepeating(
            &TabArchiveBubbles::OnBrowserClosed, base::Unretained(this)));
    // base::Unretained: this object is never destroyed (NoDestructor).
    teaching_.delegate = std::make_unique<TeachingBubble>(
        button, base::BindRepeating(&TabArchiveBubbles::CloseTeaching,
                                    base::Unretained(this)));
    teaching_.closing = false;
    teaching_.widget = views::BubbleDialogDelegate::CreateBubble(
        teaching_.delegate.get(),
        base::BindOnce(&TabArchiveBubbles::OnWidgetClosed,
                       weak_factory_.GetWeakPtr(), base::Unretained(&teaching_),
                       ++teaching_.generation));
    teaching_.widget->ShowInactive();
    return true;
  }

 private:
  struct Slot {
    void Reset() {
      ++generation;
      browser_closed = {};
      // The widget before its delegate (the delegate must outlive it).
      widget.reset();
      delegate.reset();
      browser.reset();
      closing = false;
    }

    base::WeakPtr<BrowserWindowInterface> browser;
    base::CallbackListSubscription browser_closed;
    std::unique_ptr<views::BubbleDialogDelegate> delegate;
    std::unique_ptr<views::Widget> widget;
    bool closing = false;
    int generation = 0;
  };

  void ShowPanel(BrowserWindowInterface* browser) {
    BrowserView* browser_view = BrowserView::GetBrowserViewForBrowser(browser);
    TabArchiveService* service = TabArchiveServiceFactory::GetForProfile(
        browser->GetProfile());
    if (!browser_view || !browser_view->GetWidget() || !service) {
      return;
    }
    // Under the archive button; while the archive is empty the button is
    // hidden, so the (empty) panel opens under the menu button instead.
    auto make_delegate = [&](views::BubbleAnchor anchor,
                             views::BubbleBorder::Arrow arrow) {
      // base::Unretained: this object is never destroyed (NoDestructor).
      return std::make_unique<TabArchivePanelBubble>(
          std::move(anchor), arrow, browser, service,
          base::BindRepeating(&TabArchiveBubbles::ClosePanel,
                              base::Unretained(this)),
          base::BindRepeating(&TabArchiveBubbles::ClosePanelThenRun,
                              base::Unretained(this)));
    };
    if (views::View* button = FindArchiveButton(browser)) {
      panel_.delegate = make_delegate(views::BubbleAnchor(button),
                                      views::BubbleBorder::TOP_LEFT);
    } else if (ToolbarButtonProvider* toolbar =
                   ToolbarButtonProvider::From(browser)) {
      panel_.delegate = make_delegate(toolbar->GetBubbleAnchor(std::nullopt),
                                      views::BubbleBorder::TOP_RIGHT);
    } else {
      return;
    }

    panel_.browser = browser->GetWeakPtr();
    panel_.browser_closed =
        browser->RegisterBrowserDidClose(base::BindRepeating(
            &TabArchiveBubbles::OnBrowserClosed, base::Unretained(this)));
    panel_.closing = false;
    panel_.widget = views::BubbleDialogDelegate::CreateBubble(
        panel_.delegate.get(),
        base::BindOnce(&TabArchiveBubbles::OnWidgetClosed,
                       weak_factory_.GetWeakPtr(), base::Unretained(&panel_),
                       ++panel_.generation));
    panel_.widget->Show();
  }

  void ClosePanel() { Close(&panel_); }
  void CloseTeaching() { Close(&teaching_); }

  void Close(Slot* slot) {
    if (slot->widget && !slot->closing) {
      slot->widget->Close();
    }
  }

  // Closes the panel, then runs `run` (reopen, clear...) once it is gone.
  void ClosePanelThenRun(base::OnceClosure run) {
    ClosePanel();
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(FROM_HERE,
                                                             std::move(run));
  }

  void OnWidgetClosed(Slot* slot,
                      int generation,
                      views::Widget::ClosedReason reason) {
    if (generation != slot->generation || !slot->widget) {
      return;
    }
    slot->closing = true;
    slot->widget->Hide();
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(&TabArchiveBubbles::ResetIfGeneration,
                                  weak_factory_.GetWeakPtr(),
                                  base::Unretained(slot), generation));
  }

  void ResetIfGeneration(Slot* slot, int generation) {
    if (generation == slot->generation) {
      slot->Reset();
    }
  }

  void OnBrowserClosed(BrowserWindowInterface* browser) {
    for (Slot* slot : {&panel_, &teaching_}) {
      if (slot->browser.get() == browser) {
        slot->Reset();
      }
    }
  }

  Slot panel_;
  Slot teaching_;
  base::WeakPtrFactory<TabArchiveBubbles> weak_factory_{this};
};

}  // namespace

void ShowTabArchivePanel(BrowserWindowInterface* browser) {
  if (browser) {
    TabArchiveBubbles::Get().TogglePanel(browser);
  }
}

bool ShowTabArchiveTeachingBubble(BrowserWindowInterface* browser) {
  return browser && TabArchiveBubbles::Get().ShowTeaching(browser);
}

}  // namespace orbverse::tab_archive
