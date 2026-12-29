// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_COMMAND_BAR_COMMAND_BAR_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_COMMAND_BAR_COMMAND_BAR_VIEW_H_

#include <memory>
#include <string>
#include <vector>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "chrome/browser/orbverse/command_bar/command_bar_model.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/controls/textfield/textfield_controller.h"
#include "ui/views/view.h"

class BrowserWindowInterface;

namespace views {
class BubbleDialogDelegate;
class ScrollView;
class Textfield;
}  // namespace views

namespace orbverse::command_bar {

class CommandBarRowView;

// Contents of the command bar card (docs/FEATURES-EXTRAS-PLAN.md 1.3): the
// round search field, the scrolling result list with section labels, and the
// key-hint footer. Keyboard: Up/Down move (wrapping), PgUp/PgDn jump a
// section, Enter runs, Shift+Enter opens in a new tab, Alt+Enter opens in
// split view, Esc clears the text then closes, Ctrl+K closes, Tab does
// nothing. Owns the CommandBarModel; both go away when the bar closes.
class CommandBarView : public views::View, public views::TextfieldController {
  METADATA_HEADER(CommandBarView, views::View)

 public:
  // `close` closes the bar; `close_then_run` closes it and then runs the
  // closure (the picked row). `bubble` is the delegate that shows this view;
  // it outlives the view.
  CommandBarView(BrowserWindowInterface* browser,
                 int max_list_height,
                 views::BubbleDialogDelegate* bubble,
                 base::RepeatingClosure close,
                 base::RepeatingCallback<void(base::OnceClosure)> close_then_run);
  CommandBarView(const CommandBarView&) = delete;
  CommandBarView& operator=(const CommandBarView&) = delete;
  ~CommandBarView() override;

  views::Textfield* textfield() { return textfield_; }

  // views::TextfieldController:
  void ContentsChanged(views::Textfield* sender,
                       const std::u16string& new_contents) override;
  bool HandleKeyEvent(views::Textfield* sender,
                      const ui::KeyEvent& key_event) override;

  // views::View:
  bool AcceleratorPressed(const ui::Accelerator& accelerator) override;

 private:
  void OnModelChanged();
  void RebuildList();
  void Select(int index);
  void MoveSelection(int delta);
  void JumpSection(int direction);
  void Activate(int index, CommandBarModel::OpenMode mode);
  void Escape();
  std::u16string ShortcutText(int command_id) const;

  base::WeakPtr<BrowserWindowInterface> browser_;
  raw_ptr<views::BubbleDialogDelegate> bubble_;
  base::RepeatingClosure close_;
  base::RepeatingCallback<void(base::OnceClosure)> close_then_run_;

  raw_ptr<views::Textfield> textfield_ = nullptr;
  raw_ptr<views::ScrollView> scroll_view_ = nullptr;
  raw_ptr<views::View> list_ = nullptr;
  // One entry per model item (nullptr for none), same order.
  std::vector<raw_ptr<CommandBarRowView>> rows_;
  int selected_ = -1;
  bool activated_ = false;

  std::unique_ptr<CommandBarModel> model_;
};

}  // namespace orbverse::command_bar

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_COMMAND_BAR_COMMAND_BAR_VIEW_H_
