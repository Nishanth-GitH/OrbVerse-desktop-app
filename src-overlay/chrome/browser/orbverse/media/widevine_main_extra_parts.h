// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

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
