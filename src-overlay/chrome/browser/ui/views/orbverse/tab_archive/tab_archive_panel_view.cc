// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/views/orbverse/tab_archive/tab_archive_panel_view.h"

#include <memory>
#include <optional>
#include <utility>

#include "base/functional/bind.h"
#include "base/i18n/time_formatting.h"
#include "base/location.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_entry.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_window_controller.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/views/orbverse/tab_archive/tab_archive_row_view.h"
#include "chrome/browser/ui/views/orbverse/tab_archive/tab_archive_style.h"
#include "chrome/grit/generated_resources.h"
#include "components/vector_icons/vector_icons.h"
#include "ui/accessibility/ax_enums.mojom.h"
#include "ui/base/accelerators/accelerator.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/base/ui_base_types.h"
#include "ui/events/event.h"
#include "ui/events/event_constants.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/background.h"
#include "ui/views/border.h"
#include "ui/views/bubble/bubble_dialog_delegate_view.h"
#include "ui/views/controls/button/md_text_button.h"
#include "ui/views/controls/image_view.h"
#include "ui/views/controls/label.h"
#include "ui/views/controls/scroll_view.h"
#include "ui/views/controls/textfield/textfield.h"
#include "ui/views/layout/box_layout.h"

namespace orbverse::tab_archive {

namespace {

int SectionLabelId(DayBucket bucket) {
  switch (bucket) {
    case DayBucket::kToday:
      return IDS_ORB_TAB_ARCHIVE_SECTION_TODAY;
    case DayBucket::kYesterday:
      return IDS_ORB_TAB_ARCHIVE_SECTION_YESTERDAY;
    case DayBucket::kEarlier:
      return IDS_ORB_TAB_ARCHIVE_SECTION_EARLIER;
  }
  return IDS_ORB_TAB_ARCHIVE_SECTION_EARLIER;
}

std::u16string TimeText(base::Time archived, DayBucket bucket) {
  return bucket == DayBucket::kEarlier ? base::TimeFormatShortDate(archived)
                                       : base::TimeFormatTimeOfDay(archived);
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

TabArchivePanelView::TabArchivePanelView(
    BrowserWindowInterface* browser,
    TabArchiveService* service,
    views::BubbleDialogDelegate* bubble,
    base::RepeatingClosure close,
    base::RepeatingCallback<void(base::OnceClosure)> close_then_run)
    : browser_(browser->GetWeakPtr()),
      service_(service),
      bubble_(bubble),
      close_(std::move(close)),
      close_then_run_(std::move(close_then_run)) {
  const std::u16string title =
      l10n_util::GetStringUTF16(IDS_ORB_TAB_ARCHIVE_TITLE);
  SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kVertical));

  // Field: 34 high, fully round, `sel`, 16 px search icon, 13 px text.
  auto field = std::make_unique<views::View>();
  auto* field_layout =
      field->SetLayoutManager(std::make_unique<views::BoxLayout>(
          views::BoxLayout::Orientation::kHorizontal, gfx::Insets::VH(0, 12),
          8));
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
  textfield->SetFontList(style::TextFont(13));
  textfield->SetTextColorId(style::kInk);
  textfield->SetPlaceholderText(
      l10n_util::GetStringUTF16(IDS_ORB_TAB_ARCHIVE_SEARCH_PLACEHOLDER));
  textfield->SetPlaceholderTextColorId(style::kDim);
  textfield->GetViewAccessibility().SetRole(ax::mojom::Role::kSearchBox);
  textfield->GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_ORB_TAB_ARCHIVE_SEARCH_PLACEHOLDER));
  field_layout->SetFlexForView(textfield, 1);
  textfield_ = textfield;
  AddChildView(std::move(field));

  // List: grows with the rows up to kPanelMaxListHeight, then scrolls.
  auto scroll = std::make_unique<views::ScrollView>();
  scroll->SetHorizontalScrollBarMode(
      views::ScrollView::ScrollBarMode::kDisabled);
  scroll->SetBackgroundColor(std::nullopt);
  scroll->SetDrawOverflowIndicator(false);
  scroll->ClipHeightTo(0, style::kPanelMaxListHeight);
  auto list = std::make_unique<views::View>();
  list->SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kVertical, gfx::Insets::TLBR(2, 0, 2, 0)));
  list->GetViewAccessibility().SetRole(ax::mojom::Role::kListBox);
  list->GetViewAccessibility().SetName(title);
  list_ = scroll->SetContents(std::move(list));
  scroll_view_ = AddChildView(std::move(scroll));

  // Footer: "12 tabs" on the left, "Clear archive" and "Reopen all" pills
  // on the right (Reopen all is the main button: ink on base).
  auto footer = std::make_unique<views::View>();
  auto* footer_layout =
      footer->SetLayoutManager(std::make_unique<views::BoxLayout>(
          views::BoxLayout::Orientation::kHorizontal,
          gfx::Insets::TLBR(6, 12, 0, 0), 8));
  footer_layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);
  count_label_ =
      AddDimLabel(footer.get(), std::u16string(), style::TextFont(12));
  footer_layout->SetFlexForView(count_label_, 1);
  // base::Unretained: the buttons are owned by this view.
  auto clear = std::make_unique<views::MdTextButton>(
      base::BindRepeating(&TabArchivePanelView::ClearArchive,
                          base::Unretained(this)),
      l10n_util::GetStringUTF16(IDS_ORB_TAB_ARCHIVE_CLEAR));
  clear->SetStyle(ui::ButtonStyle::kTonal);
  clear->SetCustomPadding(gfx::Insets::VH(0, 14));
  clear_ = footer->AddChildView(std::move(clear));
  auto reopen_all = std::make_unique<views::MdTextButton>(
      base::BindRepeating(&TabArchivePanelView::ReopenAll,
                          base::Unretained(this)),
      l10n_util::GetStringUTF16(IDS_ORB_TAB_ARCHIVE_REOPEN_ALL));
  reopen_all->SetStyle(ui::ButtonStyle::kProminent);
  reopen_all->SetCustomPadding(gfx::Insets::VH(0, 14));
  reopen_all_ = footer->AddChildView(std::move(reopen_all));
  AddChildView(std::move(footer));

  // Esc clears the text first. Registered here so it wins over the
  // dialog's own Esc.
  AddAccelerator(ui::Accelerator(ui::VKEY_ESCAPE, ui::EF_NONE));

  archive_observation_.Observe(service);
  Rebuild();
  // Opening the panel is "seeing" the new entries: the dot goes away.
  service_->MarkSeen(WorkspaceKey());
}

TabArchivePanelView::~TabArchivePanelView() {
  rows_.clear();
  if (list_) {
    list_->RemoveAllChildViews();
  }
  textfield_->set_controller(nullptr);
}

std::string TabArchivePanelView::WorkspaceKey() const {
  return browser_ ? TabArchiveWindowController::GetWorkspaceKeyFor(
                        browser_.get())
                  : std::string();
}

void TabArchivePanelView::ContentsChanged(views::Textfield* sender,
                                          const std::u16string& new_contents) {
  Rebuild();
  if (!new_contents.empty() && GetWidget()) {
    textfield_->GetViewAccessibility().AnnouncePolitely(
        l10n_util::GetPluralStringFUTF16(IDS_ORB_TAB_ARCHIVE_RESULT_COUNT,
                                         static_cast<int>(rows_.size())));
  }
}

bool TabArchivePanelView::HandleKeyEvent(views::Textfield* sender,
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
    case ui::VKEY_RETURN:
      Open(selected_, /*select=*/true);
      return true;
    case ui::VKEY_DELETE:
      // Delete edits the text while there is text after the caret.
      if (!textfield_->GetText().empty() &&
          textfield_->GetCursorPosition() < textfield_->GetText().size()) {
        return false;
      }
      DeleteRow(selected_);
      return true;
    case ui::VKEY_ESCAPE:
      Escape();
      return true;
    default:
      return false;
  }
}

bool TabArchivePanelView::AcceleratorPressed(
    const ui::Accelerator& accelerator) {
  if (accelerator.key_code() == ui::VKEY_ESCAPE) {
    Escape();
    return true;
  }
  return views::View::AcceleratorPressed(accelerator);
}

void TabArchivePanelView::OnTabArchiveChanged() {
  ScheduleRebuild();
}

void TabArchivePanelView::ScheduleRebuild() {
  // Never synchronously: the caller may be a row's x, which Rebuild()
  // deletes.
  if (rebuild_pending_ || closing_) {
    return;
  }
  rebuild_pending_ = true;
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(
                     [](base::WeakPtr<TabArchivePanelView> view) {
                       if (view) {
                         view->rebuild_pending_ = false;
                         view->Rebuild();
                       }
                     },
                     weak_factory_.GetWeakPtr()));
}

void TabArchivePanelView::Rebuild() {
  if (!list_ || closing_) {
    return;
  }
  // Keep the highlight on the same entry when the list changes.
  std::string selected_id;
  if (selected_ >= 0 && selected_ < static_cast<int>(rows_.size()) &&
      rows_[selected_]) {
    selected_id = rows_[selected_]->entry_id();
  }
  rows_.clear();
  selected_ = -1;
  list_->RemoveAllChildViews();
  textfield_->GetViewAccessibility().ClearActiveDescendant();

  const std::u16string query(textfield_->GetText());
  const std::vector<const ArchivedTab*> entries =
      service_->GetForWorkspace(WorkspaceKey());
  const base::Time now = base::Time::Now();
  std::optional<DayBucket> last_bucket;
  for (const ArchivedTab* entry : entries) {
    if (!MatchesQuery(*entry, query)) {
      continue;
    }
    const DayBucket bucket = GetDayBucket(entry->archived, now);
    if (!last_bucket || *last_bucket != bucket) {
      views::Label* label = AddDimLabel(
          list_, l10n_util::GetStringUTF16(SectionLabelId(bucket)),
          style::TextFont(12).DeriveWithWeight(gfx::Font::Weight::MEDIUM));
      label->SetBorder(
          views::CreateEmptyBorder(gfx::Insets::TLBR(10, 12, 4, 12)));
      label->GetViewAccessibility().SetRole(ax::mojom::Role::kHeading);
      last_bucket = bucket;
    }
    const int index = static_cast<int>(rows_.size());
    // base::Unretained: the rows are children of `list_`, owned by this view.
    rows_.push_back(list_->AddChildView(std::make_unique<TabArchiveRowView>(
        *entry, TimeText(entry->archived, bucket),
        base::BindRepeating(&TabArchivePanelView::Select,
                            base::Unretained(this), index),
        base::BindRepeating(&TabArchivePanelView::Open,
                            base::Unretained(this), index, /*select=*/true),
        base::BindRepeating(&TabArchivePanelView::DeleteRow,
                            base::Unretained(this), index))));
  }

  if (rows_.empty()) {
    // Empty archive, or no matches for the search.
    views::Label* empty = AddDimLabel(
        list_,
        l10n_util::GetStringUTF16(entries.empty()
                                      ? IDS_ORB_TAB_ARCHIVE_EMPTY
                                      : IDS_ORB_TAB_ARCHIVE_NO_MATCHES),
        style::TextFont(13));
    empty->SetHorizontalAlignment(gfx::ALIGN_CENTER);
    empty->SetMultiLine(true);
    empty->SetBorder(views::CreateEmptyBorder(gfx::Insets::VH(24, 12)));
  }

  count_label_->SetText(l10n_util::GetPluralStringFUTF16(
      IDS_ORB_TAB_ARCHIVE_COUNT, static_cast<int>(entries.size())));
  count_label_->SetVisible(!entries.empty());
  reopen_all_->SetEnabled(!entries.empty());
  clear_->SetEnabled(!entries.empty());

  int to_select = rows_.empty() ? -1 : 0;
  for (size_t i = 0; i < rows_.size(); ++i) {
    if (rows_[i]->entry_id() == selected_id) {
      to_select = static_cast<int>(i);
      break;
    }
  }
  if (to_select >= 0) {
    Select(to_select);
  }
  if (GetWidget()) {
    bubble_->SizeToContents();
  }
}

void TabArchivePanelView::Select(int index) {
  if (index < 0 || index >= static_cast<int>(rows_.size()) || !rows_[index]) {
    return;
  }
  if (selected_ >= 0 && selected_ < static_cast<int>(rows_.size()) &&
      rows_[selected_]) {
    rows_[selected_]->SetSelected(false);
  }
  selected_ = index;
  TabArchiveRowView* row = rows_[index];
  row->SetSelected(true);
  row->ScrollViewToVisible();
  textfield_->GetViewAccessibility().SetActiveDescendant(*row);
}

void TabArchivePanelView::MoveSelection(int delta) {
  const int count = static_cast<int>(rows_.size());
  if (count == 0) {
    return;
  }
  const int from = selected_ < 0 ? (delta > 0 ? -1 : count) : selected_;
  Select((from + delta + count) % count);
}

void TabArchivePanelView::Open(int index, bool select) {
  if (closing_ || index < 0 || index >= static_cast<int>(rows_.size()) ||
      !rows_[index] || !browser_) {
    return;
  }
  const std::string id = rows_[index]->entry_id();
  if (!select) {
    if (TabArchiveWindowController* controller =
            TabArchiveWindowController::From(browser_.get())) {
      controller->Reopen(id, /*select=*/false);
    }
    return;
  }
  closing_ = true;
  close_then_run_.Run(base::BindOnce(
      [](base::WeakPtr<BrowserWindowInterface> browser, std::string id) {
        if (!browser) {
          return;
        }
        if (TabArchiveWindowController* controller =
                TabArchiveWindowController::From(browser.get())) {
          controller->Reopen(id, /*select=*/true);
        }
      },
      browser_, id));
}

void TabArchivePanelView::DeleteRow(int index) {
  if (closing_ || index < 0 || index >= static_cast<int>(rows_.size()) ||
      !rows_[index]) {
    return;
  }
  const std::string id = rows_[index]->entry_id();
  // The highlight moves to the next row (or the previous one at the end).
  const int next = index + 1 < static_cast<int>(rows_.size()) ? index + 1
                                                               : index - 1;
  if (next >= 0) {
    Select(next);
  }
  // Removing notifies OnTabArchiveChanged(), which rebuilds from a task.
  service_->Remove(id);
  textfield_->GetViewAccessibility().AnnouncePolitely(
      l10n_util::GetStringUTF16(IDS_ORB_TAB_ARCHIVE_REMOVED));
}

void TabArchivePanelView::ReopenAll() {
  if (closing_ || !browser_) {
    return;
  }
  closing_ = true;
  close_then_run_.Run(base::BindOnce(
      [](base::WeakPtr<BrowserWindowInterface> browser) {
        if (!browser) {
          return;
        }
        if (TabArchiveWindowController* controller =
                TabArchiveWindowController::From(browser.get())) {
          controller->ReopenAll();
        }
      },
      browser_));
}

void TabArchivePanelView::ClearArchive() {
  if (closing_ || !browser_) {
    return;
  }
  closing_ = true;
  close_then_run_.Run(base::BindOnce(
      [](base::WeakPtr<BrowserWindowInterface> browser) {
        if (!browser) {
          return;
        }
        if (TabArchiveWindowController* controller =
                TabArchiveWindowController::From(browser.get())) {
          controller->ClearArchive();
        }
      },
      browser_));
}

void TabArchivePanelView::Escape() {
  if (!textfield_->GetText().empty()) {
    textfield_->SetText(std::u16string());
    Rebuild();
    return;
  }
  close_.Run();
}

BEGIN_METADATA(TabArchivePanelView)
END_METADATA

}  // namespace orbverse::tab_archive
