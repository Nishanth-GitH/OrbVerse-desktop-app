// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_SCREENSHOT_SCREENSHOT_CARD_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_SCREENSHOT_SCREENSHOT_CARD_VIEW_H_

#include "base/memory/weak_ptr.h"
#include "chrome/browser/orbverse/screenshot/screenshot_prefs.h"
#include "chrome/browser/ui/views/location_bar/location_bar_bubble_delegate_view.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/gfx/geometry/size.h"
#include "ui/views/bubble/bubble_anchor.h"
#include "url/gurl.h"

namespace content {
class WebContents;
}

namespace orbverse::screenshot {

class ScreenshotController;

// The result card under the menu button (docs/FEATURES-EXTRAS-PLAN.md
// section 4.3): title "Screenshot" with the pixel size, a top-aligned
// thumbnail, "Full page · site" (plus "Cut at 16,384 px"), then Save and the
// main button Copy (owner decision: Copy is the main button). A dialog named
// "Screenshot"; focus starts on Copy; Esc or a click outside closes it.
class ScreenshotCardView : public LocationBarBubbleDelegateView {
  METADATA_HEADER(ScreenshotCardView, LocationBarBubbleDelegateView)

 public:
  struct Params {
    Params();
    Params(Params&&);
    Params& operator=(Params&&);
    ~Params();

    // 2x thumbnail, already scaled and cropped on the thread pool.
    SkBitmap thumbnail;
    // Image size in pixels.
    gfx::Size size;
    Mode mode = Mode::kSelection;
    bool cut = false;
    GURL url;
  };

  static ScreenshotCardView* Show(
      views::BubbleAnchor anchor,
      content::WebContents* web_contents,
      base::WeakPtr<ScreenshotController> controller,
      Params params);

  ScreenshotCardView(views::BubbleAnchor anchor,
                     content::WebContents* web_contents,
                     base::WeakPtr<ScreenshotController> controller,
                     Params params);
  ScreenshotCardView(const ScreenshotCardView&) = delete;
  ScreenshotCardView& operator=(const ScreenshotCardView&) = delete;
  ~ScreenshotCardView() override;

  // The controller closes the card itself: it is not told when it closes.
  void DetachController();

 private:
  void Copy();
  void Save();
  void NotifyClosed();

  base::WeakPtr<ScreenshotController> controller_;
};

}  // namespace orbverse::screenshot

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_SCREENSHOT_SCREENSHOT_CARD_VIEW_H_
