// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SPEED_STARTUP_HISTORY_MAIN_EXTRA_PARTS_H_
#define CHROME_BROWSER_ORBVERSE_SPEED_STARTUP_HISTORY_MAIN_EXTRA_PARTS_H_

#include "base/memory/weak_ptr.h"
#include "chrome/browser/chrome_browser_main_extra_parts.h"

namespace orbverse::speed {

// Records this launch's startup timings in the startup history
// (startup_history.h, docs/FEATURES-EXTRAS-PLAN.md 6e). Chromium records
// Startup.BrowserWindow.FirstPaint and Startup.FirstWebContents.NonEmptyPaint3
// once per launch; this reads them 15 s after the browser started (again at
// 60 s if the window was not painted yet) and appends one entry: one Local
// State write per launch, then nothing. Starts Chromium does not measure
// (for example background starts) record nothing, and a launch that ends
// before the check records nothing, so entries are always complete.
class StartupHistoryMainExtraParts : public ChromeBrowserMainExtraParts {
 public:
  StartupHistoryMainExtraParts();
  StartupHistoryMainExtraParts(const StartupHistoryMainExtraParts&) = delete;
  StartupHistoryMainExtraParts& operator=(
      const StartupHistoryMainExtraParts&) = delete;
  ~StartupHistoryMainExtraParts() override;

  // ChromeBrowserMainExtraParts:
  void PostBrowserStart() override;

 private:
  // Returns true when done (recorded, or nothing to record).
  bool TryRecord(bool last_try);

  bool recorded_ = false;
  base::WeakPtrFactory<StartupHistoryMainExtraParts> weak_factory_{this};
};

}  // namespace orbverse::speed

#endif  // CHROME_BROWSER_ORBVERSE_SPEED_STARTUP_HISTORY_MAIN_EXTRA_PARTS_H_
