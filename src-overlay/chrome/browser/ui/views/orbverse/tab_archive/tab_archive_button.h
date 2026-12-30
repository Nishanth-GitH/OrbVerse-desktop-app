// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_BUTTON_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_BUTTON_H_

#include <string>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_service.h"
#include "chrome/browser/orbverse/workspaces/workspace_service.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/gfx/animation/slide_animation.h"
#include "ui/gfx/image/image_skia.h"
#include "ui/views/controls/button/button.h"

class BrowserWindowInterface;

namespace orbverse::tab_archive {

// View id of the archive button, used to find the visible one (horizontal
// strip or vertical header) as the anchor of the panel and the teaching
// card. Far above Chromium's VIEW_ID_* values.
inline constexpr int kTabArchiveButtonViewId = 55700;

// The archive button at the start of the tab strip / in the vertical strip
// header (docs/TAB-ARCHIVE.md "Button"): 32 px, fully round, Lucide
// "archive" 16 px in dim (ink on hover), `sel` fill on hover. A 6 px accent
// dot shows while something was archived since the panel was last opened in
// this workspace; it fades in and out over 150 ms (no fade under reduced
// motion). Hidden while the window's archive is empty. Click (or Space /
// Enter) toggles the panel.
class TabArchiveButton : public views::Button,
                         public TabArchiveService::Observer,
                         public workspaces::WorkspaceService::Observer {
  METADATA_HEADER(TabArchiveButton, views::Button)

 public:
  TabArchiveButton(BrowserWindowInterface* browser,
                   TabArchiveService* service,
                   workspaces::WorkspaceService* workspace_service);
  TabArchiveButton(const TabArchiveButton&) = delete;
  TabArchiveButton& operator=(const TabArchiveButton&) = delete;
  ~TabArchiveButton() override;

  // Re-reads the archive: visibility, dot, accessible name.
  void Refresh();
  bool has_dot() const { return has_dot_; }

  // views::Button:
  gfx::Size CalculatePreferredSize(
      const views::SizeBounds& available_size) const override;
  void PaintButtonContents(gfx::Canvas* canvas) override;
  void OnThemeChanged() override;
  void StateChanged(ButtonState old_state) override;
  void AddedToWidget() override;

  // TabArchiveService::Observer:
  void OnTabArchiveChanged() override;

  // workspaces::WorkspaceService::Observer:
  void OnWorkspacesChanged() override;

 private:
  void OnPressed();
  void UpdateIcon();

  base::WeakPtr<BrowserWindowInterface> browser_;
  raw_ptr<TabArchiveService> service_;
  bool has_dot_ = false;
  gfx::SlideAnimation dot_animation_{this};
  gfx::ImageSkia icon_;
  base::ScopedObservation<TabArchiveService, TabArchiveService::Observer>
      archive_observation_{this};
  base::ScopedObservation<workspaces::WorkspaceService,
                          workspaces::WorkspaceService::Observer>
      workspace_observation_{this};
};

}  // namespace orbverse::tab_archive

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_BUTTON_H_
