// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/views/orbverse/tab_archive/tab_archive_row_view.h"

#include <memory>
#include <utility>

#include "base/containers/span.h"
#include "chrome/browser/ui/views/orbverse/tab_archive/tab_archive_style.h"
#include "chrome/grit/generated_resources.h"
#include "components/vector_icons/vector_icons.h"
#include "ui/accessibility/ax_enums.mojom.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/events/event.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/size.h"
#include "ui/gfx/image/image.h"
#include "ui/gfx/text_constants.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/background.h"
#include "ui/views/controls/button/image_button.h"
#include "ui/views/controls/button/image_button_factory.h"
#include "ui/views/controls/image_view.h"
#include "ui/views/controls/label.h"
#include "ui/views/layout/box_layout.h"

namespace orbverse::tab_archive {

namespace {

views::Label* AddLabel(views::View* parent,
                       const std::u16string& text,
                       const gfx::FontList& font,
                       ui::ColorId color) {
  auto* label = parent->AddChildView(std::make_unique<views::Label>(text));
  label->SetFontList(font);
  label->SetEnabledColor(color);
  label->SetAutoColorReadabilityEnabled(false);
  label->SetHorizontalAlignment(gfx::ALIGN_LEFT);
  label->SetElideBehavior(gfx::ELIDE_TAIL);
  label->GetViewAccessibility().SetIsIgnored(true);
  return label;
}

ui::ImageModel FaviconFor(const ArchivedTab& entry) {
  if (!entry.favicon_png.empty()) {
    gfx::Image image =
        gfx::Image::CreateFrom1xPNGBytes(base::as_byte_span(entry.favicon_png));
    if (!image.IsEmpty()) {
      return ui::ImageModel::FromImage(image);
    }
  }
  return ui::ImageModel::FromVectorIcon(vector_icons::kOrbverseGlobeIcon,
                                        style::kDim, style::kIconSize);
}

}  // namespace

TabArchiveRowView::TabArchiveRowView(const ArchivedTab& entry,
                                     const std::u16string& time_text,
                                     base::RepeatingClosure on_hover,
                                     base::RepeatingClosure on_open,
                                     base::RepeatingClosure on_delete)
    : entry_id_(entry.id),
      on_hover_(std::move(on_hover)),
      on_open_(std::move(on_open)) {
  auto* layout = SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kHorizontal, gfx::Insets::TLBR(0, 12, 0, 6),
      10));
  layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);
  layout->set_minimum_cross_axis_size(style::kRowHeight);
  SetNotifyEnterExitOnChild(true);

  auto* icon = AddChildView(std::make_unique<views::ImageView>(FaviconFor(entry)));
  icon->SetImageSize(gfx::Size(style::kIconSize, style::kIconSize));

  const std::u16string host = GetDisplayHost(entry.url);
  const std::u16string title = entry.title.empty() ? host : entry.title;
  views::Label* title_label =
      AddLabel(this, title, style::TextFont(13), style::kInk);
  layout->SetFlexForView(title_label, 3, /*use_min_size=*/true);
  views::Label* host_label =
      AddLabel(this, host, style::TextFont(13), style::kDim);
  layout->SetFlexForView(host_label, 2, /*use_min_size=*/true);
  if (entry.title.empty()) {
    host_label->SetVisible(false);
  }

  time_ = AddLabel(this, time_text, style::TextFont(12), style::kDim);
  time_->SetElideBehavior(gfx::NO_ELIDE);

  // The x: hidden until the row is selected; same 24 px slot as the time so
  // the row does not jump.
  auto delete_button = views::CreateVectorImageButtonWithNativeTheme(
      std::move(on_delete), vector_icons::kOrbverseXIcon, style::kCloseIconSize,
      style::kDim);
  delete_button->SetFocusBehavior(views::View::FocusBehavior::NEVER);
  delete_button->SetPreferredSize(gfx::Size(24, 24));
  delete_button->SetTooltipText(
      l10n_util::GetStringUTF16(IDS_ORB_TAB_ARCHIVE_REMOVE_TOOLTIP));
  delete_button->GetViewAccessibility().SetName(l10n_util::GetStringFUTF16(
      IDS_ORB_TAB_ARCHIVE_REMOVE_ACCNAME, title));
  delete_button->SetVisible(false);
  delete_button_ = AddChildView(std::move(delete_button));

  // Listbox option: "Title, site, archived 3:42 PM".
  GetViewAccessibility().SetRole(ax::mojom::Role::kListBoxOption);
  GetViewAccessibility().SetName(l10n_util::GetStringFUTF16(
      IDS_ORB_TAB_ARCHIVE_ROW_ACCNAME, title, host, time_text));
  GetViewAccessibility().SetIsSelected(false);
}

TabArchiveRowView::~TabArchiveRowView() = default;

void TabArchiveRowView::SetSelected(bool selected) {
  if (selected_ == selected) {
    return;
  }
  selected_ = selected;
  SetBackground(selected ? views::CreateRoundedRectBackground(style::kSel,
                                                             style::kRowRadius)
                         : nullptr);
  time_->SetVisible(!selected);
  delete_button_->SetVisible(selected);
  GetViewAccessibility().SetIsSelected(selected);
  InvalidateLayout();
  SchedulePaint();
}

bool TabArchiveRowView::OnMousePressed(const ui::MouseEvent& event) {
  return event.IsOnlyLeftMouseButton() || event.IsOnlyMiddleMouseButton();
}

void TabArchiveRowView::OnMouseReleased(const ui::MouseEvent& event) {
  if ((event.IsOnlyLeftMouseButton() || event.IsOnlyMiddleMouseButton()) &&
      HitTestPoint(event.location())) {
    on_open_.Run();
  }
}

void TabArchiveRowView::OnMouseEntered(const ui::MouseEvent& event) {
  on_hover_.Run();
}

BEGIN_METADATA(TabArchiveRowView)
END_METADATA

}  // namespace orbverse::tab_archive
