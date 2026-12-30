// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_VIEW_HOOKS_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_VIEW_HOOKS_H_

#include <memory>

class BrowserWindowInterface;

namespace views {
class View;
}

// Entry points the upstream tab strip views call (patch archive/0004). This
// header has no dependencies, so //chrome/browser/ui/views/frame and
// //chrome/browser/ui/views/tabs/vertical can include it without a cycle; the
// functions are defined in :tab_archive, which //chrome/browser links.
namespace orbverse::tab_archive {

enum class ArchiveButtonPlacement {
  // First child of the horizontal tab strip region (FlexLayout): the button
  // carries its own margins and cross-axis alignment.
  kHorizontalStrip,
  // Header of the vertical tab strip, next to the collapse button (laid out
  // by VerticalTabStripTopContainer).
  kVerticalHeader,
};

// The archive button for `browser`, or null for windows without an archive
// (not a normal window, private window, Guest). The button hides itself
// while the window's archive is empty.
std::unique_ptr<views::View> CreateTabArchiveButton(
    BrowserWindowInterface* browser,
    ArchiveButtonPlacement placement);

}  // namespace orbverse::tab_archive

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_VIEW_HOOKS_H_
