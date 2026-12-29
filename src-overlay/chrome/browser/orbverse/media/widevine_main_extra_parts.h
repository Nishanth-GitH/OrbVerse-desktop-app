// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_MEDIA_WIDEVINE_MAIN_EXTRA_PARTS_H_
#define CHROME_BROWSER_ORBVERSE_MEDIA_WIDEVINE_MAIN_EXTRA_PARTS_H_

#include <memory>

#include "chrome/browser/chrome_browser_main_extra_parts.h"

namespace orbverse::media {

class WidevineComponentManager;

// Owns the WidevineComponentManager (docs/WIDEVINE.md). Added to
// ChromeBrowserMainParts by patches/orbverse/media/0001.
class WidevineMainExtraParts : public ChromeBrowserMainExtraParts {
 public:
  WidevineMainExtraParts();
  WidevineMainExtraParts(const WidevineMainExtraParts&) = delete;
  WidevineMainExtraParts& operator=(const WidevineMainExtraParts&) = delete;
  ~WidevineMainExtraParts() override;

  // ChromeBrowserMainExtraParts:
  void PostBrowserStart() override;
  void PostMainMessageLoopRun() override;

 private:
  std::unique_ptr<WidevineComponentManager> manager_;
};

}  // namespace orbverse::media

#endif  // CHROME_BROWSER_ORBVERSE_MEDIA_WIDEVINE_MAIN_EXTRA_PARTS_H_
