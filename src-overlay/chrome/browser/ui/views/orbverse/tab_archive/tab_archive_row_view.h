// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_ROW_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_ROW_VIEW_H_

#include <string>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_entry.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/view.h"

namespace views {
class ImageButton;
class Label;
}  // namespace views

namespace orbverse::tab_archive {

// One archived tab in the panel (docs/TAB-ARCHIVE.md "Panel"): 36 px high,
// radius 10; favicon 16, title in ink, the site in dim, and the time it was
// archived in dim on the right. The selected row (hover or arrow keys; one
// highlight at a time) gets the `sel` fill and shows an x (14 px) in place
// of the time that removes the entry. Never takes focus: the search field
// keeps it and points at the selected row as the active descendant.
class TabArchiveRowView : public views::View {
  METADATA_HEADER(TabArchiveRowView, views::View)

 public:
  TabArchiveRowView(const ArchivedTab& entry,
                    const std::u16string& time_text,
                    base::RepeatingClosure on_hover,
                    base::RepeatingClosure on_open,
                    base::RepeatingClosure on_delete);
  TabArchiveRowView(const TabArchiveRowView&) = delete;
  TabArchiveRowView& operator=(const TabArchiveRowView&) = delete;
  ~TabArchiveRowView() override;

  const std::string& entry_id() const { return entry_id_; }
  void SetSelected(bool selected);
  bool selected() const { return selected_; }

  // views::View:
  bool OnMousePressed(const ui::MouseEvent& event) override;
  void OnMouseReleased(const ui::MouseEvent& event) override;
  void OnMouseEntered(const ui::MouseEvent& event) override;

 private:
  const std::string entry_id_;
  base::RepeatingClosure on_hover_;
  base::RepeatingClosure on_open_;
  raw_ptr<views::Label> time_ = nullptr;
  raw_ptr<views::ImageButton> delete_button_ = nullptr;
  bool selected_ = false;
};

}  // namespace orbverse::tab_archive

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_ROW_VIEW_H_
