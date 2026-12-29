// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_SCREENSHOT_SCREENSHOT_CONTROLLER_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_SCREENSHOT_SCREENSHOT_CONTROLLER_H_

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "base/files/file_path.h"
#include "base/memory/weak_ptr.h"
#include "base/time/time.h"
#include "chrome/browser/orbverse/screenshot/full_page_capture.h"
#include "chrome/browser/orbverse/screenshot/screenshot_prefs.h"
#include "content/public/browser/web_contents_user_data.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "ui/gfx/geometry/size.h"
#include "ui/views/view_tracker.h"
#include "url/gurl.h"

enum class ToastId;

namespace image_editor {
class ScreenshotFlow;
struct ScreenshotCaptureResult;
}  // namespace image_editor

namespace orbverse::screenshot {

// Per-tab state of the screenshot tool (docs/FEATURES-EXTRAS-PLAN.md section
// 4): the capture bar, the selection overlay (Chromium's ScreenshotFlow), the
// full-page capture and the result card. Created on first use; holds nothing
// while idle except this small object. The captured image is dropped as soon
// as the card closes. Nothing leaves the PC: Copy writes the clipboard and
// Save writes a file in the download folder.
class ScreenshotController
    : public content::WebContentsUserData<ScreenshotController> {
 public:
  ScreenshotController(const ScreenshotController&) = delete;
  ScreenshotController& operator=(const ScreenshotController&) = delete;
  ~ScreenshotController() override;

  // IDC_ORB_SCREENSHOT: shows the capture bar in the last mode. Selection
  // starts the overlay at once; the other modes wait for a pick.
  void OpenBar();

  // A mode picked in the bar or one of the direct commands. Selection shows
  // the overlay; visible area and full page capture at once.
  void Capture(Mode mode);

  // The bar was closed by the user (Esc, Cancel, tab hidden).
  void OnBarClosed();

  // Card actions.
  void CopyResult();
  void SaveResult();
  void OnCardClosed();

 private:
  friend class content::WebContentsUserData<ScreenshotController>;

  // One finished capture, kept until the card closes.
  struct Result {
    Result();
    Result(Result&&);
    Result& operator=(Result&&);
    ~Result();

    Mode mode = Mode::kSelection;
    // Selection and visible area: the bitmap. Full page: the PNG bytes
    // (a 1200 x 16,384 bitmap is ~79 MB, so it stays compressed).
    SkBitmap bitmap;
    std::vector<uint8_t> png;
    gfx::Size size;
    bool cut = false;
    GURL url;
    base::Time when;
  };

  explicit ScreenshotController(content::WebContents* web_contents);

  void CloseBar();
  void CloseCard();
  void CancelCapture();
  void StartSelection();
  void StartVisible();
  void StartFullPage();
  void OnFlowDone(Mode mode, const image_editor::ScreenshotCaptureResult& r);
  void OnFullPageDone(std::optional<FullPageCapture::Result> result);
  void OnFullPageDecoded(Result result, SkBitmap bitmap);
  void ShowResult(Result result, const SkBitmap& source);
  void OnThumbnail(SkBitmap thumbnail);
  void WriteClipboard(SkBitmap bitmap);
  void OnSaved(base::FilePath path);
  void ShowToast(ToastId toast_id);

  std::unique_ptr<image_editor::ScreenshotFlow> flow_;
  std::unique_ptr<FullPageCapture> full_page_;
  std::optional<Result> pending_;  // Waiting for its thumbnail.
  std::optional<Result> result_;   // Shown in the card.
  views::ViewTracker bar_;
  views::ViewTracker card_;

  base::WeakPtrFactory<ScreenshotController> weak_factory_{this};

  WEB_CONTENTS_USER_DATA_KEY_DECL();
};

}  // namespace orbverse::screenshot

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_SCREENSHOT_SCREENSHOT_CONTROLLER_H_
