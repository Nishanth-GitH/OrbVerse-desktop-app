// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/views/orbverse/screenshot/capture_bar_view.h"

#include <memory>
#include <utility>

#include "base/functional/bind.h"
#include "chrome/browser/ui/views/orbverse/screenshot/screenshot_controller.h"
#include "chrome/grit/generated_resources.h"
#include "components/vector_icons/vector_icons.h"
#include "ui/accessibility/ax_enums.mojom.h"
#include "ui/base/accelerators/accelerator.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/base/ui_base_types.h"
#include "ui/color/color_id.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/size.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/bubble/bubble_border.h"
#include "ui/views/controls/button/image_button.h"
#include "ui/views/controls/button/image_button_factory.h"
#include "ui/views/controls/button/md_text_button.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/focus/focus_manager.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/widget/widget.h"

namespace orbverse::screenshot {

namespace {

constexpr int kSegmentHeight = 32;
constexpr int kIconSize = 16;

struct Segment {
  Mode mode;
  int label_id;
  const gfx::VectorIcon& icon;
};

}  // namespace

// static
CaptureBarView* CaptureBarView::Show(
    views::View* anchor,
    content::WebContents* web_contents,
    base::WeakPtr<ScreenshotController> controller,
    Mode mode) {
  auto bar = std::make_unique<CaptureBarView>(anchor, web_contents,
                                              std::move(controller), mode);
  CaptureBarView* raw = bar.get();
  views::BubbleDialogDelegateView::CreateBubble(std::move(bar));
  raw->ShowForReason(LocationBarBubbleDelegateView::USER_GESTURE,
                     /*allow_refocus_alert=*/false);
  return raw;
}

CaptureBarView::CaptureBarView(views::View* anchor,
                               content::WebContents* web_contents,
                               base::WeakPtr<ScreenshotController> controller,
                               Mode mode)
    : LocationBarBubbleDelegateView(anchor, web_contents),
      controller_(std::move(controller)) {
  SetButtons(static_cast<int>(ui::mojom::DialogButton::kNone));
  SetShowCloseButton(false);
  SetArrowWithoutResizing(views::BubbleBorder::TOP_CENTER);
  set_margins(gfx::Insets(4));
  // The user drags on the page with the bar open.
  set_close_on_deactivate(false);
  SetAccessibleTitle(
      l10n_util::GetStringUTF16(IDS_ORBVERSE_SCREENSHOT_BAR_NAME));
  GetViewAccessibility().SetRole(ax::mojom::Role::kToolbar);
  GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_ORBVERSE_SCREENSHOT_BAR_NAME));

  auto* layout = SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kHorizontal, gfx::Insets(), 4));
  layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);

  const Segment segments[] = {
      {Mode::kSelection, IDS_ORBVERSE_SCREENSHOT_SELECTION,
       vector_icons::kOrbverseSquareDashedMousePointerIcon},
      {Mode::kVisible, IDS_ORBVERSE_SCREENSHOT_VISIBLE,
       vector_icons::kOrbverseAppWindowIcon},
      {Mode::kFullPage, IDS_ORBVERSE_SCREENSHOT_FULL_PAGE,
       vector_icons::kOrbverseScrollTextIcon},
  };
  for (const Segment& segment : segments) {
    auto button = std::make_unique<views::MdTextButton>(
        base::BindRepeating(&CaptureBarView::Pick, base::Unretained(this),
                            segment.mode),
        l10n_util::GetStringUTF16(segment.label_id));
    button->SetImageModel(
        views::Button::STATE_NORMAL,
        ui::ImageModel::FromVectorIcon(segment.icon, ui::kColorIcon,
                                       kIconSize));
    button->SetCornerRadius(kSegmentHeight / 2);
    button->SetMinSize(gfx::Size(0, kSegmentHeight));
    button->GetViewAccessibility().SetRole(ax::mojom::Role::kRadioButton);
    segments_[static_cast<size_t>(segment.mode)] =
        AddChildView(std::move(button));
  }

  auto close_button = views::CreateVectorImageButtonWithNativeTheme(
      base::BindRepeating(&CaptureBarView::CancelCapture, base::Unretained(this)),
      vector_icons::kOrbverseXIcon, kIconSize);
  const std::u16string close_text =
      l10n_util::GetStringUTF16(IDS_ORBVERSE_SCREENSHOT_CANCEL);
  close_button->SetTooltipText(close_text);
  close_button->GetViewAccessibility().SetName(close_text);
  close_button->SetPreferredSize(gfx::Size(kSegmentHeight, kSegmentHeight));
  views::InstallCircleHighlightPathGenerator(close_button.get());
  AddChildView(std::move(close_button));

  AddAccelerator(ui::Accelerator(ui::VKEY_LEFT, ui::EF_NONE));
  AddAccelerator(ui::Accelerator(ui::VKEY_RIGHT, ui::EF_NONE));

  SetMode(mode);
  SetInitiallyFocusedView(segments_[static_cast<size_t>(mode)]);

  // base::Unretained: the callback runs while the widget closes, before
  // this view is deleted.
  RegisterWindowClosingCallback(base::BindOnce(&CaptureBarView::NotifyClosed,
                                               base::Unretained(this)));
}

CaptureBarView::~CaptureBarView() = default;

void CaptureBarView::SetMode(Mode mode) {
  for (size_t i = 0; i < segments_.size(); ++i) {
    views::MdTextButton* button = segments_[i];
    if (!button) {
      continue;
    }
    const bool chosen = i == static_cast<size_t>(mode);
    button->SetStyle(chosen ? ui::ButtonStyle::kTonal
                            : ui::ButtonStyle::kText);
    button->GetViewAccessibility().SetCheckedState(
        chosen ? ax::mojom::CheckedState::kTrue
               : ax::mojom::CheckedState::kFalse);
  }
}

bool CaptureBarView::AcceleratorPressed(const ui::Accelerator& accelerator) {
  if (accelerator.key_code() == ui::VKEY_LEFT ||
      accelerator.key_code() == ui::VKEY_RIGHT) {
    if (views::FocusManager* focus = GetFocusManager()) {
      focus->AdvanceFocus(/*reverse=*/accelerator.key_code() ==
                          ui::VKEY_LEFT);
    }
    return true;
  }
  return LocationBarBubbleDelegateView::AcceleratorPressed(accelerator);
}

void CaptureBarView::DetachController() {
  controller_.reset();
}

void CaptureBarView::NotifyClosed() {
  if (controller_) {
    controller_->OnBarClosed();
  }
}

void CaptureBarView::Pick(Mode mode) {
  SetMode(mode);
  // May close this bar (visible area, full page; asynchronously).
  if (controller_) {
    controller_->Capture(mode);
  }
}

void CaptureBarView::CancelCapture() {
  if (GetWidget()) {
    GetWidget()->CloseWithReason(
        views::Widget::ClosedReason::kCancelButtonClicked);
  }
}

BEGIN_METADATA(CaptureBarView)
END_METADATA

}  // namespace orbverse::screenshot
