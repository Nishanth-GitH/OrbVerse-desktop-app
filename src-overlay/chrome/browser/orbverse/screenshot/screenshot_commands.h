// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SCREENSHOT_SCREENSHOT_COMMANDS_H_
#define CHROME_BROWSER_ORBVERSE_SCREENSHOT_SCREENSHOT_COMMANDS_H_

#include "chrome/app/chrome_command_ids.h"

class BrowserWindowInterface;

namespace orbverse::screenshot {

// IDC_ORB_SCREENSHOT (Ctrl+Shift+S, opens the capture bar in the last mode),
// IDC_ORB_SCREENSHOT_VISIBLE, IDC_ORB_SCREENSHOT_FULL_PAGE and
// IDC_ORB_SCREENSHOT_SELECTION (55660-55663; the command bar lists them).
inline bool IsScreenshotCommand(int command_id) {
  return command_id == IDC_ORB_SCREENSHOT ||
         command_id == IDC_ORB_SCREENSHOT_VISIBLE ||
         command_id == IDC_ORB_SCREENSHOT_FULL_PAGE ||
         command_id == IDC_ORB_SCREENSHOT_SELECTION;
}

// Runs a screenshot command for the active tab of `browser`. No-op when the
// DisableScreenshots policy is set. Defined in
// //chrome/browser/ui/views/orbverse/screenshot (views), which
// //chrome/browser links; same split as chrome::Show...Dialog().
void ExecuteScreenshotCommand(BrowserWindowInterface* browser, int command_id);

}  // namespace orbverse::screenshot

#endif  // CHROME_BROWSER_ORBVERSE_SCREENSHOT_SCREENSHOT_COMMANDS_H_
