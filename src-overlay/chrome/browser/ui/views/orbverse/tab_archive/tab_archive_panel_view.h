// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_PANEL_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_PANEL_VIEW_H_

#include <string>
#include <vector>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_service.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/controls/textfield/textfield_controller.h"
#include "ui/views/view.h"

class BrowserWindowInterface;

namespace views {
class BubbleDialogDelegate;
class Label;
class MdTextButton;
class ScrollView;
class Textfield;
}  // namespace views

namespace orbverse::tab_archive {

class TabArchiveRowView;

// Contents of the archive panel (docs/TAB-ARCHIVE.md "Panel"): a round
// filled search field, the archived tabs of the window's workspace grouped
// by Today / Yesterday / Earlier, and a footer with the count, "Reopen all"
// and "Clear archive".
//
// Keyboard: the field keeps focus; Up/Down move the one highlight
// (wrapping), Enter reopens the highlighted tab, Delete removes it from the
// archive, Esc clears the text and then closes, Tab reaches the footer
// buttons. Screen readers get a listbox with the field pointing at the
// highlighted option (active descendant), and the result count is announced
// after typing.
class TabArchivePanelView : public views::View,
                            public views::TextfieldController,
                            public TabArchiveService::Observer {
  METADATA_HEADER(TabArchivePanelView, views::View)

 public:
  // `close` closes the panel; `close_then_run` closes it and then runs the
  // closure. `bubble` is the delegate that shows this view and outlives it.
  TabArchivePanelView(BrowserWindowInterface* browser,
                      TabArchiveService* service,
                      views::BubbleDialogDelegate* bubble,
                      base::RepeatingClosure close,
                      base::RepeatingCallback<void(base::OnceClosure)>
                          close_then_run);
  TabArchivePanelView(const TabArchivePanelView&) = delete;
  TabArchivePanelView& operator=(const TabArchivePanelView&) = delete;
  ~TabArchivePanelView() override;

  views::Textfield* textfield() { return textfield_; }

  // views::TextfieldController:
  void ContentsChanged(views::Textfield* sender,
                       const std::u16string& new_contents) override;
  bool HandleKeyEvent(views::Textfield* sender,
                      const ui::KeyEvent& key_event) override;

  // views::View:
  bool AcceleratorPressed(const ui::Accelerator& accelerator) override;

  // TabArchiveService::Observer:
  void OnTabArchiveChanged() override;

 private:
  void ScheduleRebuild();
  void Rebuild();
  void Select(int index);
  void MoveSelection(int delta);
  // Reopens row `index`; `select` = make the tab active and close the
  // panel, otherwise (middle click) the panel stays open.
  void Open(int index, bool select);
  void DeleteRow(int index);
  void ReopenAll();
  void ClearArchive();
  void Escape();
  std::string WorkspaceKey() const;

  base::WeakPtr<BrowserWindowInterface> browser_;
  raw_ptr<TabArchiveService> service_;
  raw_ptr<views::BubbleDialogDelegate> bubble_;
  base::RepeatingClosure close_;
  base::RepeatingCallback<void(base::OnceClosure)> close_then_run_;

  raw_ptr<views::Textfield> textfield_ = nullptr;
  raw_ptr<views::ScrollView> scroll_view_ = nullptr;
  raw_ptr<views::View> list_ = nullptr;
  raw_ptr<views::Label> count_label_ = nullptr;
  raw_ptr<views::MdTextButton> reopen_all_ = nullptr;
  raw_ptr<views::MdTextButton> clear_ = nullptr;
  std::vector<raw_ptr<TabArchiveRowView>> rows_;
  int selected_ = -1;
  bool rebuild_pending_ = false;
  bool closing_ = false;

  base::ScopedObservation<TabArchiveService, TabArchiveService::Observer>
      archive_observation_{this};
  base::WeakPtrFactory<TabArchivePanelView> weak_factory_{this};
};

}  // namespace orbverse::tab_archive

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_PANEL_VIEW_H_
