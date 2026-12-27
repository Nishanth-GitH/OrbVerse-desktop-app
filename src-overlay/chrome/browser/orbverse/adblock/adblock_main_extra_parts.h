// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_MAIN_EXTRA_PARTS_H_
#define CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_MAIN_EXTRA_PARTS_H_

#include <memory>

#include "chrome/browser/chrome_browser_main_extra_parts.h"

namespace orbverse_adblock {

class AdblockService;

// Owns the AdblockService for the lifetime of the browser's main loop.
// Added in ChromeBrowserMainParts::Create() (patch adblock/0003).
class AdblockMainExtraParts : public ChromeBrowserMainExtraParts {
 public:
  AdblockMainExtraParts();
  AdblockMainExtraParts(const AdblockMainExtraParts&) = delete;
  AdblockMainExtraParts& operator=(const AdblockMainExtraParts&) = delete;
  ~AdblockMainExtraParts() override;

  // ChromeBrowserMainExtraParts:
  void PreProfileInit() override;
  void PostMainMessageLoopRun() override;

 private:
  std::unique_ptr<AdblockService> service_;
};

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_MAIN_EXTRA_PARTS_H_
