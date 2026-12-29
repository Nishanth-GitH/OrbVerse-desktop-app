// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/views/orbverse/screenshot/screenshot_controller.h"

#include <utility>

#include "base/functional/bind.h"
#include "base/location.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/image_editor/screenshot_flow.h"
#include "chrome/browser/orbverse/screenshot/screenshot_commands.h"
#include "chrome/browser/orbverse/screenshot/screenshot_save.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/toasts/api/toast_id.h"
#include "chrome/browser/ui/toasts/toast_controller.h"
#include "chrome/browser/ui/views/frame/toolbar_button_provider.h"  // nogncheck
#include "chrome/browser/ui/views/orbverse/screenshot/capture_bar_view.h"
#include "chrome/browser/ui/views/orbverse/screenshot/screenshot_card_view.h"
#include "chrome/common/pref_names.h"
#include "components/prefs/pref_service.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/clipboard/clipboard_buffer.h"
#include "ui/base/clipboard/scoped_clipboard_writer.h"
#include "ui/views/accessible_pane_view.h"
#include "ui/views/widget/widget.h"

namespace orbverse::screenshot {

namespace {

// Thumbnail size in the card (docs/FEATURES-EXTRAS-PLAN.md section 4.3:
// 340 wide with 18 px padding, 180 high). Rendered at 2x so it stays sharp
// on high-DPI screens.
constexpr int kThumbnailWidth = (340 - 2 * 18) * 2;
constexpr int kThumbnailHeight = 180 * 2;

BrowserWindowInterface* GetBrowser(content::WebContents* contents) {
  tabs::TabInterface* tab = tabs::TabInterface::MaybeGetFromContents(contents);
  return tab ? tab->GetBrowserWindowInterface() : nullptr;
}

bool ScreenshotsDisabled(content::WebContents* contents) {
  Profile* profile =
      Profile::FromBrowserContext(contents->GetBrowserContext());
  return !profile ||
         profile->GetPrefs()->GetBoolean(prefs::kDisableScreenshots);
}

}  // namespace

ScreenshotController::Result::Result() = default;
ScreenshotController::Result::Result(Result&&) = default;
ScreenshotController::Result& ScreenshotController::Result::operator=(
    Result&&) = default;
ScreenshotController::Result::~Result() = default;

ScreenshotController::ScreenshotController(content::WebContents* web_contents)
    : content::WebContentsUserData<ScreenshotController>(*web_contents) {}

ScreenshotController::~ScreenshotController() {
  CancelCapture();
  CloseBar();
  CloseCard();
}

void ScreenshotController::OpenBar() {
  CloseCard();
  if (bar_.view()) {
    return;
  }
  content::WebContents* contents = &GetWebContents();
  BrowserWindowInterface* browser = GetBrowser(contents);
  ToolbarButtonProvider* toolbar =
      browser ? ToolbarButtonProvider::From(browser) : nullptr;
  if (!toolbar) {
    return;
  }
  const Mode mode = GetLastMode(
      Profile::FromBrowserContext(contents->GetBrowserContext())->GetPrefs());
  bar_.SetView(CaptureBarView::Show(toolbar->GetAsAccessiblePaneView(),
                                    contents, weak_factory_.GetWeakPtr(),
                                    mode));
  if (mode == Mode::kSelection) {
    StartSelection();
  }
}

void ScreenshotController::Capture(Mode mode) {
  CloseCard();
  SetLastMode(Profile::FromBrowserContext(GetWebContents().GetBrowserContext())
                  ->GetPrefs(),
              mode);
  switch (mode) {
    case Mode::kSelection:
      if (CaptureBarView* bar = static_cast<CaptureBarView*>(bar_.view())) {
        bar->SetMode(mode);
      }
      StartSelection();
      return;
    case Mode::kVisible:
      CloseBar();
      StartVisible();
      return;
    case Mode::kFullPage:
      CloseBar();
      StartFullPage();
      return;
  }
}

void ScreenshotController::OnBarClosed() {
  // Closed by the user (Esc, Cancel, tab hidden): stop the selection.
  bar_.SetView(nullptr);
  CancelCapture();
}

// Both close asynchronously (Widget::Close()): they may be called from a
// button of the bubble being closed.
void ScreenshotController::CloseBar() {
  auto* bar = static_cast<CaptureBarView*>(bar_.view());
  bar_.SetView(nullptr);
  if (bar) {
    bar->DetachController();
    if (bar->GetWidget()) {
      bar->GetWidget()->Close();
    }
  }
}

void ScreenshotController::CloseCard() {
  auto* card = static_cast<ScreenshotCardView*>(card_.view());
  card_.SetView(nullptr);
  result_.reset();
  if (card) {
    card->DetachController();
    if (card->GetWidget()) {
      card->GetWidget()->Close();
    }
  }
}

void ScreenshotController::CancelCapture() {
  full_page_.reset();
  pending_.reset();
  // Destroying the flow removes its overlay without running its callback.
  flow_.reset();
}

void ScreenshotController::StartSelection() {
  CancelCapture();
  flow_ = std::make_unique<image_editor::ScreenshotFlow>(&GetWebContents());
  flow_->Start(base::BindOnce(&ScreenshotController::OnFlowDone,
                              weak_factory_.GetWeakPtr(), Mode::kSelection));
}

void ScreenshotController::StartVisible() {
  CancelCapture();
  flow_ = std::make_unique<image_editor::ScreenshotFlow>(&GetWebContents());
  flow_->StartFullscreenCapture(
      base::BindOnce(&ScreenshotController::OnFlowDone,
                     weak_factory_.GetWeakPtr(), Mode::kVisible));
}

void ScreenshotController::StartFullPage() {
  CancelCapture();
  full_page_ = std::make_unique<FullPageCapture>(
      &GetWebContents(),
      base::BindOnce(&ScreenshotController::OnFullPageDone,
                     weak_factory_.GetWeakPtr()));
  // May run OnFullPageDone() (and reset `full_page_`) before returning.
  full_page_->Start();
}

void ScreenshotController::OnFlowDone(
    Mode mode,
    const image_editor::ScreenshotCaptureResult& r) {
  // Also reached with the visible area when Enter is pressed on the
  // selection overlay (extras/0040, screenshot_flow.cc).
  const bool success =
      r.result_code == image_editor::ScreenshotCaptureResultCode::SUCCESS &&
      !r.image.IsEmpty();
  CloseBar();
  if (!success) {
    return;
  }
  Result result;
  result.mode = mode;
  result.bitmap = r.image.AsBitmap();
  result.size = gfx::Size(result.bitmap.width(), result.bitmap.height());
  result.url = GetWebContents().GetLastCommittedURL();
  result.when = base::Time::Now();
  const SkBitmap source = result.bitmap;
  ShowResult(std::move(result), source);
}

void ScreenshotController::OnFullPageDone(
    std::optional<FullPageCapture::Result> capture) {
  // Called from inside `full_page_`; delete it after it has returned.
  if (full_page_) {
    base::SequencedTaskRunner::GetCurrentDefault()->DeleteSoon(
        FROM_HERE, std::move(full_page_));
  }
  if (!capture) {
    // DevTools refused (policy) or the page went away: take the visible
    // area instead, so the shortcut always gives a picture.
    StartVisible();
    return;
  }
  Result result;
  result.mode = Mode::kFullPage;
  result.size = capture->size;
  result.cut = capture->cut;
  result.url = GetWebContents().GetLastCommittedURL();
  result.when = base::Time::Now();
  std::vector<uint8_t> png = capture->png;
  result.png = std::move(capture->png);
  DecodePng(std::move(png),
            base::BindOnce(&ScreenshotController::OnFullPageDecoded,
                           weak_factory_.GetWeakPtr(), std::move(result)));
}

void ScreenshotController::OnFullPageDecoded(Result result, SkBitmap bitmap) {
  if (bitmap.isNull()) {
    return;
  }
  result.size = gfx::Size(bitmap.width(), bitmap.height());
  ShowResult(std::move(result), bitmap);
}

void ScreenshotController::ShowResult(Result result, const SkBitmap& source) {
  pending_ = std::move(result);
  MakeThumbnail(source, kThumbnailWidth, kThumbnailHeight,
                base::BindOnce(&ScreenshotController::OnThumbnail,
                               weak_factory_.GetWeakPtr()));
}

void ScreenshotController::OnThumbnail(SkBitmap thumbnail) {
  if (!pending_) {
    return;
  }
  CloseCard();
  result_ = std::move(pending_);
  pending_.reset();
  content::WebContents* contents = &GetWebContents();
  BrowserWindowInterface* browser = GetBrowser(contents);
  ToolbarButtonProvider* toolbar =
      browser ? ToolbarButtonProvider::From(browser) : nullptr;
  if (!toolbar || contents->IsBeingDestroyed()) {
    result_.reset();
    return;
  }
  ScreenshotCardView::Params params;
  params.thumbnail = std::move(thumbnail);
  params.size = result_->size;
  params.mode = result_->mode;
  params.cut = result_->cut;
  params.url = result_->url;
  card_.SetView(ScreenshotCardView::Show(toolbar->GetBubbleAnchor(std::nullopt),
                                         contents, weak_factory_.GetWeakPtr(),
                                         std::move(params)));
}

void ScreenshotController::CopyResult() {
  if (!result_) {
    return;
  }
  if (!result_->bitmap.isNull()) {
    SkBitmap bitmap = result_->bitmap;
    CloseCard();
    WriteClipboard(std::move(bitmap));
    return;
  }
  std::vector<uint8_t> png = std::move(result_->png);
  CloseCard();
  DecodePng(std::move(png),
            base::BindOnce(&ScreenshotController::WriteClipboard,
                           weak_factory_.GetWeakPtr()));
}

void ScreenshotController::WriteClipboard(SkBitmap bitmap) {
  if (bitmap.isNull()) {
    return;
  }
  {
    ui::ScopedClipboardWriter writer(ui::ClipboardBuffer::kCopyPaste);
    writer.WriteImage(bitmap);
  }
  ShowToast(ToastId::kOrbverseScreenshotCopied);
}

void ScreenshotController::SaveResult() {
  if (!result_) {
    return;
  }
  Result result = std::move(*result_);
  CloseCard();
  SaveToDownloads(GetWebContents().GetBrowserContext(), std::move(result.png),
                  std::move(result.bitmap),
                  GetScreenshotFileName(result.url, result.when),
                  base::BindOnce(&ScreenshotController::OnSaved,
                                 weak_factory_.GetWeakPtr()));
}

void ScreenshotController::OnSaved(base::FilePath path) {
  if (!path.empty()) {
    ShowToast(ToastId::kOrbverseScreenshotSaved);
  }
}

void ScreenshotController::OnCardClosed() {
  // Drop the image from memory as soon as the card is gone.
  card_.SetView(nullptr);
  result_.reset();
}

void ScreenshotController::ShowToast(ToastId toast_id) {
  BrowserWindowInterface* browser = GetBrowser(&GetWebContents());
  ToastController* toasts = browser ? ToastController::From(browser) : nullptr;
  if (toasts && toasts->CanShowToast(toast_id)) {
    toasts->MaybeShowToast(ToastParams(toast_id));
  }
}

WEB_CONTENTS_USER_DATA_KEY_IMPL(ScreenshotController);

void ExecuteScreenshotCommand(BrowserWindowInterface* browser,
                              int command_id) {
  tabs::TabInterface* tab = browser ? browser->GetActiveTabInterface() : nullptr;
  content::WebContents* contents = tab ? tab->GetContents() : nullptr;
  if (!contents || ScreenshotsDisabled(contents)) {
    return;
  }
  ScreenshotController::CreateForWebContents(contents);
  ScreenshotController* controller =
      ScreenshotController::FromWebContents(contents);
  switch (command_id) {
    case IDC_ORB_SCREENSHOT:
      controller->OpenBar();
      return;
    case IDC_ORB_SCREENSHOT_VISIBLE:
      controller->Capture(Mode::kVisible);
      return;
    case IDC_ORB_SCREENSHOT_FULL_PAGE:
      controller->Capture(Mode::kFullPage);
      return;
    case IDC_ORB_SCREENSHOT_SELECTION:
      controller->Capture(Mode::kSelection);
      return;
  }
}

}  // namespace orbverse::screenshot
