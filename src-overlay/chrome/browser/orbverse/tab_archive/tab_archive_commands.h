// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_COMMANDS_H_
#define CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_COMMANDS_H_

#include "chrome/app/chrome_command_ids.h"

class BrowserWindowInterface;

// IDC_ORB_TAB_ARCHIVE (55700, "Open tab archive": app menu under History and
// the command bar; docs/TAB-ARCHIVE.md "Commands"). Header only, so
// //chrome/browser/ui:browser_command_controller can use it without a
// dependency cycle (patch archive/0003).
namespace orbverse::tab_archive {

inline bool IsTabArchiveCommand(int command_id) {
  return command_id == IDC_ORB_TAB_ARCHIVE;
}

// Opens (or closes, if open) the archive panel of `browser`, anchored to the
// archive button of its tab strip, or under the menu button while the
// archive is empty. Defined in //chrome/browser/ui/views/orbverse/tab_archive
// (views), which //chrome/browser links; same split as
// chrome::Show...Dialog().
void ShowTabArchivePanel(BrowserWindowInterface* browser);

// The one-time "Idle tabs are archived" card under the archive button.
// Returns false when it could not be shown (no visible button yet); the
// caller tries again next time tabs are archived.
bool ShowTabArchiveTeachingBubble(BrowserWindowInterface* browser);

}  // namespace orbverse::tab_archive

#endif  // CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_COMMANDS_H_
