// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/views/orbverse/command_bar/command_bar_row_view.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

#include "chrome/browser/ui/views/orbverse/command_bar/command_bar_style.h"
#include "chrome/browser/ui/views/orbverse/command_bar/icons/vector_icons.h"
#include "chrome/grit/generated_resources.h"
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
#include "ui/views/controls/image_view.h"
#include "ui/views/controls/label.h"
#include "ui/views/layout/box_layout.h"

namespace orbverse::command_bar {

namespace {

views::Label* AddLabel(views::View* parent,
                       std::u16string_view text,
                       const gfx::FontList& font,
                       ui::ColorId color) {
  auto* label = parent->AddChildView(std::make_unique<views::Label>(text));
  label->SetFontList(font);
  label->SetEnabledColor(color);
  label->SetAutoColorReadabilityEnabled(false);
  label->SetHorizontalAlignment(gfx::ALIGN_LEFT);
  label->SetElideBehavior(gfx::ELIDE_TAIL);
  return label;
}

int VerbMessageId(CommandBarModel::Verb verb) {
  switch (verb) {
    case CommandBarModel::Verb::kSwitch:
      return IDS_ORBVERSE_CMDBAR_VERB_SWITCH;
    case CommandBarModel::Verb::kRun:
      return IDS_ORBVERSE_CMDBAR_VERB_RUN;
    case CommandBarModel::Verb::kOpen:
      return IDS_ORBVERSE_CMDBAR_VERB_OPEN;
  }
  return IDS_ORBVERSE_CMDBAR_VERB_OPEN;
}

// The title: plain segments in ink 13/20, matched segments at weight 600.
// The last segment shrinks and ends with an ellipsis when space runs out.
std::unique_ptr<views::View> MakeTitle(const CommandBarModel::Item& item) {
  auto title = std::make_unique<views::View>();
  auto* layout = title->SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kHorizontal));
  layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);
  const gfx::FontList regular = style::TextFont(13);
  const gfx::FontList strong =
      regular.DeriveWithWeight(gfx::Font::Weight::SEMIBOLD);
  const std::u16string& text = item.title;

  views::Label* last = nullptr;
  size_t pos = 0;
  for (const MatchRange& range : item.highlights) {
    if (range.start < pos || range.start >= text.size() || range.length == 0) {
      continue;
    }
    if (range.start > pos) {
      last = AddLabel(
          title.get(),
          std::u16string_view(text).substr(pos, range.start - pos), regular,
          style::kInk);
    }
    const size_t length = std::min(range.length, text.size() - range.start);
    last = AddLabel(title.get(),
                    std::u16string_view(text).substr(range.start, length),
                    strong, style::kInk);
    pos = range.start + length;
  }
  if (pos < text.size() || !last) {
    last = AddLabel(title.get(), std::u16string_view(text).substr(pos), regular,
                    style::kInk);
  }
  layout->SetFlexForView(last, 1, /*use_min_size=*/true);
  return title;
}

}  // namespace

CommandBarRowView::CommandBarRowView(
    const CommandBarModel::Item& item,
    base::RepeatingClosure on_hover,
    base::RepeatingCallback<void(int event_flags)> on_click)
    : on_hover_(std::move(on_hover)), on_click_(std::move(on_click)) {
  auto* layout = SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kHorizontal, gfx::Insets::VH(0, 12), 12));
  layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);
  layout->set_minimum_cross_axis_size(style::kRowHeight);
  SetNotifyEnterExitOnChild(true);

  if (!item.selectable) {
    // "No matches": text only, never selected.
    auto* label = AddLabel(this, item.title, style::TextFont(13), style::kDim);
    layout->SetFlexForView(label, 1);
    GetViewAccessibility().SetRole(ax::mojom::Role::kStaticText);
    GetViewAccessibility().SetName(item.title);
    return;
  }

  auto* icon = AddChildView(std::make_unique<views::ImageView>());
  if (!item.favicon.IsEmpty()) {
    icon->SetImage(ui::ImageModel::FromImage(item.favicon));
  } else if (item.icon) {
    icon->SetImage(ui::ImageModel::FromVectorIcon(*item.icon, style::kDim,
                                                  style::kIconSize));
  }
  icon->SetImageSize(gfx::Size(style::kIconSize, style::kIconSize));

  auto* title = AddChildView(MakeTitle(item));
  layout->SetFlexForView(title, 2, /*use_min_size=*/true);

  views::Label* secondary =
      AddLabel(this, item.secondary, style::TextFont(13), style::kDim);
  layout->SetFlexForView(secondary, 1, /*use_min_size=*/true);
  if (item.secondary.empty()) {
    secondary->SetVisible(false);
  }

  if (!item.shortcut.empty()) {
    views::Label* shortcut =
        AddLabel(this, item.shortcut, style::MonoFont(), style::kDim);
    shortcut->SetElideBehavior(gfx::NO_ELIDE);
  }

  auto verb = std::make_unique<views::View>();
  auto* verb_layout = verb->SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kHorizontal, gfx::Insets(), 6));
  verb_layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);
  views::Label* verb_label =
      AddLabel(verb.get(), l10n_util::GetStringUTF16(VerbMessageId(item.verb)),
               style::TextFont(13), style::kDim);
  verb_label->SetElideBehavior(gfx::NO_ELIDE);
  verb->AddChildView(std::make_unique<views::ImageView>(
      ui::ImageModel::FromVectorIcon(kOrbverseCommandBarEnterIcon, style::kDim,
                                     style::kEnterIconSize)));
  verb->SetVisible(false);
  verb_ = AddChildView(std::move(verb));

  // Listbox option; the name is what the row says, the secondary text and
  // the shortcut come after it.
  GetViewAccessibility().SetRole(ax::mojom::Role::kListBoxOption);
  std::u16string name = item.title;
  if (!item.secondary.empty()) {
    name += u", " + item.secondary;
  }
  if (!item.shortcut.empty()) {
    name += u", " + item.shortcut;
  }
  GetViewAccessibility().SetName(name);
  GetViewAccessibility().SetIsSelected(false);
}

CommandBarRowView::~CommandBarRowView() = default;

void CommandBarRowView::SetSelected(bool selected) {
  if (selected_ == selected || !verb_) {
    return;
  }
  selected_ = selected;
  SetBackground(selected ? views::CreateRoundedRectBackground(style::kSel,
                                                             style::kRowRadius)
                         : nullptr);
  verb_->SetVisible(selected);
  GetViewAccessibility().SetIsSelected(selected);
  InvalidateLayout();
  SchedulePaint();
}

bool CommandBarRowView::OnMousePressed(const ui::MouseEvent& event) {
  return verb_ && event.IsOnlyLeftMouseButton();
}

void CommandBarRowView::OnMouseReleased(const ui::MouseEvent& event) {
  if (verb_ && event.IsOnlyLeftMouseButton() &&
      HitTestPoint(event.location())) {
    on_click_.Run(event.flags());
  }
}

void CommandBarRowView::OnMouseEntered(const ui::MouseEvent& event) {
  if (verb_) {
    on_hover_.Run();
  }
}

BEGIN_METADATA(CommandBarRowView)
END_METADATA

}  // namespace orbverse::command_bar
