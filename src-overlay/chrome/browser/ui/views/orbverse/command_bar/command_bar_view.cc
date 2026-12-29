// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/views/orbverse/command_bar/command_bar_view.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "base/strings/string_util.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/views/frame/browser_view.h"  // nogncheck
#include "chrome/browser/ui/views/orbverse/command_bar/command_bar_row_view.h"
#include "chrome/browser/ui/views/orbverse/command_bar/command_bar_style.h"
#include "chrome/grit/generated_resources.h"
#include "components/vector_icons/vector_icons.h"
#include "ui/accessibility/ax_enums.mojom.h"
#include "ui/base/accelerators/accelerator.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/events/event.h"
#include "ui/events/event_constants.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/background.h"
#include "ui/views/border.h"
#include "ui/views/bubble/bubble_dialog_delegate_view.h"
#include "ui/views/controls/image_view.h"
#include "ui/views/controls/label.h"
#include "ui/views/controls/scroll_view.h"
#include "ui/views/controls/textfield/textfield.h"
#include "ui/views/layout/box_layout.h"

namespace orbverse::command_bar {

namespace {

using Section = CommandBarModel::Section;

int SectionLabelId(Section section) {
  switch (section) {
    case Section::kRecent:
      return IDS_ORBVERSE_CMDBAR_SECTION_LABEL_RECENT;
    case Section::kTabs:
      return IDS_ORBVERSE_CMDBAR_SECTION_LABEL_TABS;
    case Section::kActions:
      return IDS_ORBVERSE_CMDBAR_SECTION_LABEL_ACTIONS;
    case Section::kSettings:
      return IDS_ORBVERSE_CMDBAR_SECTION_LABEL_SETTINGS;
    case Section::kHistory:
      return IDS_ORBVERSE_CMDBAR_SECTION_LABEL_HISTORY;
    case Section::kBookmarks:
      return IDS_ORBVERSE_CMDBAR_SECTION_LABEL_BOOKMARKS;
    case Section::kSearch:
      return 0;
  }
  return 0;
}

CommandBarModel::OpenMode ModeFromFlags(int flags) {
  if (flags & ui::EF_ALT_DOWN) {
    return CommandBarModel::OpenMode::kSplitView;
  }
  if (flags & ui::EF_SHIFT_DOWN) {
    return CommandBarModel::OpenMode::kNewTab;
  }
  return CommandBarModel::OpenMode::kDefault;
}

views::Label* AddDimLabel(views::View* parent,
                          const std::u16string& text,
                          const gfx::FontList& font) {
  auto* label = parent->AddChildView(std::make_unique<views::Label>(text));
  label->SetFontList(font);
  label->SetEnabledColor(style::kDim);
  label->SetAutoColorReadabilityEnabled(false);
  label->SetHorizontalAlignment(gfx::ALIGN_LEFT);
  return label;
}

}  // namespace

CommandBarView::CommandBarView(
    BrowserWindowInterface* browser,
    int max_list_height,
    views::BubbleDialogDelegate* bubble,
    base::RepeatingClosure close,
    base::RepeatingCallback<void(base::OnceClosure)> close_then_run)
    : browser_(browser->GetWeakPtr()),
      bubble_(bubble),
      close_(std::move(close)),
      close_then_run_(std::move(close_then_run)) {
  const std::u16string title =
      l10n_util::GetStringUTF16(IDS_ORBVERSE_CMDBAR_ACCESSIBLE_NAME);
  SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kVertical));

  // Field: 44 high, fully round, "sel" background, search icon, 15/23 text,
  // "Ctrl K" hint.
  auto field = std::make_unique<views::View>();
  auto* field_layout = field->SetLayoutManager(
      std::make_unique<views::BoxLayout>(
          views::BoxLayout::Orientation::kHorizontal, gfx::Insets::VH(0, 16),
          12));
  field_layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);
  field_layout->set_minimum_cross_axis_size(style::kFieldHeight);
  field->SetBackground(views::CreateRoundedRectBackground(
      style::kSel, style::kFieldHeight / 2.0f));
  field->AddChildView(std::make_unique<views::ImageView>(
      ui::ImageModel::FromVectorIcon(vector_icons::kOrbverseSearchIcon,
                                     style::kDim, style::kIconSize)));
  auto* textfield = field->AddChildView(std::make_unique<views::Textfield>());
  textfield->set_controller(this);
  textfield->SetBorder(views::NullBorder());
  textfield->SetBackgroundEnabled(false);
  textfield->RemoveHoverEffect();
  textfield->SetFontList(style::TextFont(15));
  textfield->SetTextColorId(style::kInk);
  textfield->SetPlaceholderText(
      l10n_util::GetStringUTF16(IDS_ORBVERSE_CMDBAR_PLACEHOLDER));
  textfield->SetPlaceholderTextColorId(style::kDim);
  textfield->GetViewAccessibility().SetRole(ax::mojom::Role::kSearchBox);
  textfield->GetViewAccessibility().SetName(title);
  field_layout->SetFlexForView(textfield, 1);
  textfield_ = textfield;
  views::Label* hint = AddDimLabel(
      field.get(), l10n_util::GetStringUTF16(IDS_ORBVERSE_CMDBAR_SHORTCUT_HINT),
      style::MonoFont());
  hint->GetViewAccessibility().SetIsIgnored(true);
  AddChildView(std::move(field));

  // Results: grow with the rows up to the window's room, then scroll.
  auto scroll = std::make_unique<views::ScrollView>();
  scroll->SetHorizontalScrollBarMode(
      views::ScrollView::ScrollBarMode::kDisabled);
  scroll->SetBackgroundColor(std::nullopt);
  scroll->SetDrawOverflowIndicator(false);
  scroll->ClipHeightTo(0, max_list_height);
  auto list = std::make_unique<views::View>();
  list->SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kVertical, gfx::Insets::TLBR(2, 0, 0, 0)));
  list->GetViewAccessibility().SetRole(ax::mojom::Role::kListBox);
  list->GetViewAccessibility().SetName(title);
  list_ = scroll->SetContents(std::move(list));
  scroll_view_ = AddChildView(std::move(scroll));

  // Footer: "↑↓ Move · ↵ Open · > Actions only ... Esc Close".
  auto footer = std::make_unique<views::View>();
  auto* footer_layout = footer->SetLayoutManager(
      std::make_unique<views::BoxLayout>(
          views::BoxLayout::Orientation::kHorizontal,
          gfx::Insets::TLBR(4, 12, 0, 12), 16));
  footer_layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);
  footer_layout->set_minimum_cross_axis_size(style::kFooterHeight);
  const gfx::FontList footer_font = style::TextFont(12);
  AddDimLabel(footer.get(),
              l10n_util::GetStringUTF16(IDS_ORBVERSE_CMDBAR_FOOTER_MOVE),
              footer_font);
  AddDimLabel(footer.get(),
              l10n_util::GetStringUTF16(IDS_ORBVERSE_CMDBAR_FOOTER_OPEN),
              footer_font);
  AddDimLabel(footer.get(),
              l10n_util::GetStringUTF16(IDS_ORBVERSE_CMDBAR_FOOTER_ACTIONS),
              footer_font);
  auto* spacer = footer->AddChildView(std::make_unique<views::View>());
  footer_layout->SetFlexForView(spacer, 1);
  AddDimLabel(footer.get(),
              l10n_util::GetStringUTF16(IDS_ORBVERSE_CMDBAR_FOOTER_CLOSE),
              footer_font);
  // The hints repeat the keyboard help; the screen reader gets the dialog,
  // the search box and the options instead.
  footer->GetViewAccessibility().SetIsIgnored(true);
  AddChildView(std::move(footer));

  // Esc clears the text first. Registered here so it wins over the
  // dialog's own Esc (DialogClientView adds its accelerator first).
  AddAccelerator(ui::Accelerator(ui::VKEY_ESCAPE, ui::EF_NONE));

  // base::Unretained: the model is owned by this view.
  model_ = std::make_unique<CommandBarModel>(
      browser,
      base::BindRepeating(&CommandBarView::ShortcutText,
                          base::Unretained(this)),
      base::BindRepeating(&CommandBarView::OnModelChanged,
                          base::Unretained(this)));
  model_->SetQuery(std::u16string());
}

CommandBarView::~CommandBarView() {
  // The rows' callbacks point at this view; drop them before the model.
  rows_.clear();
  if (list_) {
    list_->RemoveAllChildViews();
  }
  textfield_->set_controller(nullptr);
}

void CommandBarView::ContentsChanged(views::Textfield* sender,
                                     const std::u16string& new_contents) {
  if (!activated_) {
    model_->SetQuery(new_contents);
  }
}

bool CommandBarView::HandleKeyEvent(views::Textfield* sender,
                                    const ui::KeyEvent& key_event) {
  if (key_event.type() != ui::EventType::kKeyPressed) {
    return false;
  }
  switch (key_event.key_code()) {
    case ui::VKEY_UP:
      MoveSelection(-1);
      return true;
    case ui::VKEY_DOWN:
      MoveSelection(1);
      return true;
    case ui::VKEY_PRIOR:
      JumpSection(-1);
      return true;
    case ui::VKEY_NEXT:
      JumpSection(1);
      return true;
    case ui::VKEY_RETURN:
      Activate(selected_, ModeFromFlags(key_event.flags()));
      return true;
    case ui::VKEY_ESCAPE:
      Escape();
      return true;
    case ui::VKEY_TAB:
      // Focus stays in the field (plan 1.3).
      return true;
    case ui::VKEY_K:
      // Ctrl+K again closes. The browser's accelerator does not reach this
      // widget, so it is handled here.
      if (key_event.IsControlDown() && !key_event.IsShiftDown() &&
          !key_event.IsAltDown()) {
        close_.Run();
        return true;
      }
      return false;
    default:
      return false;
  }
}

bool CommandBarView::AcceleratorPressed(const ui::Accelerator& accelerator) {
  if (accelerator.key_code() == ui::VKEY_ESCAPE) {
    Escape();
    return true;
  }
  return views::View::AcceleratorPressed(accelerator);
}

void CommandBarView::OnModelChanged() {
  RebuildList();
}

void CommandBarView::RebuildList() {
  if (!list_ || activated_) {
    return;
  }
  rows_.clear();
  selected_ = -1;
  list_->RemoveAllChildViews();
  textfield_->GetViewAccessibility().ClearActiveDescendant();

  const std::vector<CommandBarModel::Item>& items = model_->items();
  std::optional<Section> last_section;
  for (size_t i = 0; i < items.size(); ++i) {
    const CommandBarModel::Item& item = items[i];
    if (item.section != Section::kSearch &&
        (!last_section || *last_section != item.section)) {
      views::Label* label = AddDimLabel(
          list_, l10n_util::GetStringUTF16(SectionLabelId(item.section)),
          style::TextFont(12).DeriveWithWeight(gfx::Font::Weight::MEDIUM));
      label->SetBorder(
          views::CreateEmptyBorder(gfx::Insets::TLBR(10, 12, 4, 12)));
      label->GetViewAccessibility().SetRole(ax::mojom::Role::kHeading);
    }
    last_section = item.section;
    const int index = static_cast<int>(i);
    // base::Unretained: the rows are children of `list_`, owned by this view.
    rows_.push_back(list_->AddChildView(std::make_unique<CommandBarRowView>(
        item,
        base::BindRepeating(&CommandBarView::Select, base::Unretained(this),
                            index),
        base::BindRepeating(
            [](CommandBarView* view, int row, int flags) {
              view->Activate(row, ModeFromFlags(flags));
            },
            base::Unretained(this), index))));
  }

  for (size_t i = 0; i < items.size(); ++i) {
    if (items[i].selectable) {
      Select(static_cast<int>(i));
      break;
    }
  }

  if (GetWidget()) {
    bubble_->SizeToContents();
    if (!textfield_->GetText().empty()) {
      textfield_->GetViewAccessibility().AnnouncePolitely(
          l10n_util::GetPluralStringFUTF16(IDS_ORBVERSE_CMDBAR_RESULT_COUNT,
                                           model_->result_count()));
    }
  }
}

void CommandBarView::Select(int index) {
  if (index < 0 || index >= static_cast<int>(rows_.size()) || !rows_[index] ||
      !model_->items()[index].selectable) {
    return;
  }
  if (selected_ >= 0 && selected_ < static_cast<int>(rows_.size()) &&
      rows_[selected_]) {
    rows_[selected_]->SetSelected(false);
  }
  selected_ = index;
  CommandBarRowView* row = rows_[index];
  row->SetSelected(true);
  row->ScrollViewToVisible();
  textfield_->GetViewAccessibility().SetActiveDescendant(*row);
}

void CommandBarView::MoveSelection(int delta) {
  const int count = static_cast<int>(rows_.size());
  if (count == 0) {
    return;
  }
  int index = selected_ < 0 ? (delta > 0 ? -1 : count) : selected_;
  for (int step = 0; step < count; ++step) {
    index = (index + delta + count) % count;
    if (model_->items()[index].selectable) {
      Select(index);
      return;
    }
  }
}

void CommandBarView::JumpSection(int direction) {
  const std::vector<CommandBarModel::Item>& items = model_->items();
  const int count = static_cast<int>(items.size());
  if (count == 0 || selected_ < 0) {
    return;
  }
  // Start of the selected row's section.
  int start = selected_;
  while (start > 0 && items[start - 1].section == items[selected_].section) {
    --start;
  }
  int target = -1;
  if (direction > 0) {
    for (int i = selected_ + 1; i < count; ++i) {
      if (items[i].section != items[selected_].section &&
          items[i].selectable) {
        target = i;
        break;
      }
    }
  } else if (start > 0) {
    // First row of the previous section.
    target = start - 1;
    while (target > 0 &&
           items[target - 1].section == items[start - 1].section) {
      --target;
    }
  } else {
    target = 0;
  }
  while (target >= 0 && target < count && !items[target].selectable) {
    ++target;
  }
  if (target >= 0 && target < count) {
    Select(target);
  }
}

void CommandBarView::Activate(int index, CommandBarModel::OpenMode mode) {
  if (activated_ || index < 0 ||
      index >= static_cast<int>(model_->items().size()) ||
      !model_->items()[index].selectable) {
    return;
  }
  activated_ = true;
  base::OnceClosure run = model_->TakeActivation(model_->items()[index], mode);
  close_then_run_.Run(std::move(run));
}

void CommandBarView::Escape() {
  if (!textfield_->GetText().empty()) {
    textfield_->SetText(std::u16string());
    model_->SetQuery(std::u16string());
    return;
  }
  close_.Run();
}

std::u16string CommandBarView::ShortcutText(int command_id) const {
  if (!browser_) {
    return std::u16string();
  }
  BrowserView* browser_view =
      BrowserView::GetBrowserViewForBrowser(browser_.get());
  ui::Accelerator accelerator;
  if (!browser_view ||
      !browser_view->GetAccelerator(command_id, &accelerator)) {
    return std::u16string();
  }
  // "Ctrl+Shift+Delete" -> "Ctrl Shift Delete", as in the design.
  std::u16string text = accelerator.GetShortcutText();
  base::ReplaceChars(text, u"+", u" ", &text);
  return text;
}

BEGIN_METADATA(CommandBarView)
END_METADATA

}  // namespace orbverse::command_bar
