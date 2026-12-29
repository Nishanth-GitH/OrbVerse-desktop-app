// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_COMMAND_BAR_COMMAND_BAR_ROW_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_COMMAND_BAR_COMMAND_BAR_ROW_VIEW_H_

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "chrome/browser/orbverse/command_bar/command_bar_model.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/view.h"

namespace orbverse::command_bar {

// One command bar result (docs/FEATURES-EXTRAS-PLAN.md 1.3, "Rows"): 36 px
// high, radius 10, icon (favicon for tabs), title with the matched characters
// at weight 600, dim secondary text, shortcut in Geist Mono and, on the
// selected row, "Open"/"Switch"/"Run" with the corner-down-left icon. Hover
// selects the row (same "sel" background). Never takes focus: the field keeps
// it and points at the selected row as the active descendant.
class CommandBarRowView : public views::View {
  METADATA_HEADER(CommandBarRowView, views::View)

 public:
  // `on_hover` selects this row; `on_click` runs it with the event flags
  // (Shift = new tab, Alt = split view).
  CommandBarRowView(const CommandBarModel::Item& item,
                    base::RepeatingClosure on_hover,
                    base::RepeatingCallback<void(int event_flags)> on_click);
  CommandBarRowView(const CommandBarRowView&) = delete;
  CommandBarRowView& operator=(const CommandBarRowView&) = delete;
  ~CommandBarRowView() override;

  void SetSelected(bool selected);
  bool selected() const { return selected_; }

  // views::View:
  bool OnMousePressed(const ui::MouseEvent& event) override;
  void OnMouseReleased(const ui::MouseEvent& event) override;
  void OnMouseEntered(const ui::MouseEvent& event) override;

 private:
  base::RepeatingClosure on_hover_;
  base::RepeatingCallback<void(int)> on_click_;
  raw_ptr<views::View> verb_ = nullptr;
  bool selected_ = false;
};

}  // namespace orbverse::command_bar

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_COMMAND_BAR_COMMAND_BAR_ROW_VIEW_H_
