// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_SCREENSHOT_CAPTURE_BAR_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_SCREENSHOT_CAPTURE_BAR_VIEW_H_

#include <array>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "chrome/browser/orbverse/screenshot/screenshot_prefs.h"
#include "chrome/browser/ui/views/location_bar/location_bar_bubble_delegate_view.h"
#include "ui/base/metadata/metadata_header_macros.h"

namespace content {
class WebContents;
}

namespace views {
class MdTextButton;
}

namespace orbverse::screenshot {

class ScreenshotController;

// The capture bar (docs/FEATURES-EXTRAS-PLAN.md section 4.3): a pill centred
// under the toolbar with Selection | Visible area | Full page and Cancel.
// A toolbar for assistive technology; the segments are radio-like
// (checked state through ViewAccessibility). Left/Right move between them,
// Enter or Space picks, Esc cancels. It stays open while the user drags a
// selection on the page (it does not close when the page takes focus).
class CaptureBarView : public LocationBarBubbleDelegateView {
  METADATA_HEADER(CaptureBarView, LocationBarBubbleDelegateView)

 public:
  // Shows the bar and returns it (owned by its widget).
  static CaptureBarView* Show(views::View* anchor,
                              content::WebContents* web_contents,
                              base::WeakPtr<ScreenshotController> controller,
                              Mode mode);

  CaptureBarView(views::View* anchor,
                 content::WebContents* web_contents,
                 base::WeakPtr<ScreenshotController> controller,
                 Mode mode);
  CaptureBarView(const CaptureBarView&) = delete;
  CaptureBarView& operator=(const CaptureBarView&) = delete;
  ~CaptureBarView() override;

  // Marks `mode` as the chosen segment.
  void SetMode(Mode mode);

  // The controller closes the bar itself (a capture started): it is not told
  // when the bar closes.
  void DetachController();

  // views::View:
  bool AcceleratorPressed(const ui::Accelerator& accelerator) override;

 private:
  void Pick(Mode mode);
  void CancelCapture();
  void NotifyClosed();

  base::WeakPtr<ScreenshotController> controller_;
  std::array<raw_ptr<views::MdTextButton>, 3> segments_ = {};
};

}  // namespace orbverse::screenshot

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_SCREENSHOT_CAPTURE_BAR_VIEW_H_
