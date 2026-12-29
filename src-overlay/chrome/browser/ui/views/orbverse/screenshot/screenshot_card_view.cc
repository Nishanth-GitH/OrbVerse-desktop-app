// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/views/orbverse/screenshot/screenshot_card_view.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "base/i18n/number_formatting.h"
#include "base/strings/utf_string_conversions.h"
#include "chrome/browser/ui/views/orbverse/screenshot/screenshot_controller.h"
#include "chrome/grit/generated_resources.h"
#include "components/vector_icons/vector_icons.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/base/ui_base_types.h"
#include "ui/color/color_id.h"
#include "ui/compositor/layer.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/rounded_corners_f.h"
#include "ui/gfx/image/image_skia.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/bubble/bubble_border.h"
#include "ui/views/controls/button/md_text_button.h"
#include "ui/views/controls/image_view.h"
#include "ui/views/controls/label.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/style/typography.h"
#include "ui/views/view.h"
#include "ui/views/widget/widget.h"

namespace orbverse::screenshot {

namespace {

constexpr int kCardWidth = 340;
constexpr int kPadding = 18;
constexpr int kGap = 14;
constexpr int kThumbnailHeight = 180;
constexpr int kThumbnailRadius = 12;
constexpr int kIconSize = 16;

std::u16string SiteForDisplay(const GURL& url) {
  if (url.SchemeIsHTTPOrHTTPS() && url.has_host()) {
    std::string host(url.host());
    if (host.starts_with("www.")) {
      host = host.substr(4);
    }
    return base::UTF8ToUTF16(host);
  }
  return std::u16string();
}

}  // namespace

ScreenshotCardView::Params::Params() = default;
ScreenshotCardView::Params::Params(Params&&) = default;
ScreenshotCardView::Params& ScreenshotCardView::Params::operator=(Params&&) =
    default;
ScreenshotCardView::Params::~Params() = default;

// static
ScreenshotCardView* ScreenshotCardView::Show(
    views::BubbleAnchor anchor,
    content::WebContents* web_contents,
    base::WeakPtr<ScreenshotController> controller,
    Params params) {
  auto card = std::make_unique<ScreenshotCardView>(
      anchor, web_contents, std::move(controller), std::move(params));
  ScreenshotCardView* raw = card.get();
  views::BubbleDialogDelegateView::CreateBubble(std::move(card));
  raw->ShowForReason(LocationBarBubbleDelegateView::USER_GESTURE);
  return raw;
}

ScreenshotCardView::ScreenshotCardView(
    views::BubbleAnchor anchor,
    content::WebContents* web_contents,
    base::WeakPtr<ScreenshotController> controller,
    Params params)
    : LocationBarBubbleDelegateView(anchor, web_contents),
      controller_(std::move(controller)) {
  SetButtons(static_cast<int>(ui::mojom::DialogButton::kNone));
  SetArrowWithoutResizing(views::BubbleBorder::TOP_RIGHT);
  SetTitle(l10n_util::GetStringUTF16(IDS_ORBVERSE_SCREENSHOT_TITLE));
  SetShowCloseButton(true);
  set_fixed_width(kCardWidth);
  set_margins(gfx::Insets(kPadding));
  SetCloseOnMainFrameOriginNavigation(true);

  SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kVertical, gfx::Insets(), kGap));

  // Thumbnail: 2x bitmap shown at 1x, rounded 12.
  gfx::ImageSkia thumbnail;
  if (!params.thumbnail.isNull()) {
    thumbnail = gfx::ImageSkia::CreateFromBitmap(params.thumbnail, 2.0f);
  }
  auto* image = AddChildView(std::make_unique<views::ImageView>(
      ui::ImageModel::FromImageSkia(thumbnail)));
  const int image_width = kCardWidth - 2 * kPadding;
  const int image_height =
      thumbnail.isNull()
          ? kThumbnailHeight
          : std::min(kThumbnailHeight, thumbnail.height());
  image->SetImageSize(gfx::Size(image_width, image_height));
  image->SetVerticalAlignment(views::ImageView::Alignment::kLeading);
  image->SetPaintToLayer();
  image->layer()->SetFillsBoundsOpaquely(false);
  image->layer()->SetRoundedCornerRadius(
      gfx::RoundedCornersF(kThumbnailRadius));
  image->layer()->SetMasksToBounds(true);
  image->GetViewAccessibility().SetIsIgnored(true);

  // Caption: "Full page · site · 1200 × 9,600" and, if cut, a second line.
  const std::u16string size_text = l10n_util::GetStringFUTF16(
      IDS_ORBVERSE_SCREENSHOT_SIZE,
      base::FormatNumber(static_cast<int64_t>(params.size.width())),
      base::FormatNumber(static_cast<int64_t>(params.size.height())));
  int mode_id = IDS_ORBVERSE_SCREENSHOT_SELECTION;
  if (params.mode == Mode::kVisible) {
    mode_id = IDS_ORBVERSE_SCREENSHOT_VISIBLE;
  } else if (params.mode == Mode::kFullPage) {
    mode_id = IDS_ORBVERSE_SCREENSHOT_FULL_PAGE;
  }
  const std::u16string mode_text = l10n_util::GetStringUTF16(mode_id);
  const std::u16string site = SiteForDisplay(params.url);
  std::u16string caption =
      site.empty()
          ? l10n_util::GetStringFUTF16(IDS_ORBVERSE_SCREENSHOT_CAPTION,
                                       mode_text, size_text)
          : l10n_util::GetStringFUTF16(
                IDS_ORBVERSE_SCREENSHOT_CAPTION_WITH_SITE, mode_text, site,
                size_text);
  if (params.cut) {
    caption += u"\n" + l10n_util::GetStringUTF16(IDS_ORBVERSE_SCREENSHOT_CUT);
  }
  auto* caption_label = AddChildView(std::make_unique<views::Label>(
      caption, views::style::CONTEXT_LABEL, views::style::STYLE_SECONDARY));
  caption_label->SetHorizontalAlignment(gfx::ALIGN_LEFT);
  caption_label->SetMultiLine(true);

  // Buttons on the right: Save (soft pill), Copy (main pill).
  auto* row = AddChildView(std::make_unique<views::View>());
  auto* row_layout = row->SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kHorizontal, gfx::Insets(), 8));
  row_layout->set_main_axis_alignment(
      views::BoxLayout::MainAxisAlignment::kEnd);

  auto save = std::make_unique<views::MdTextButton>(
      base::BindRepeating(&ScreenshotCardView::Save, base::Unretained(this)),
      l10n_util::GetStringUTF16(IDS_ORBVERSE_SCREENSHOT_SAVE));
  save->SetStyle(ui::ButtonStyle::kTonal);
  save->SetImageModel(views::Button::STATE_NORMAL,
                      ui::ImageModel::FromVectorIcon(
                          vector_icons::kOrbverseDownloadIcon, ui::kColorIcon,
                          kIconSize));
  row->AddChildView(std::move(save));

  auto copy = std::make_unique<views::MdTextButton>(
      base::BindRepeating(&ScreenshotCardView::Copy, base::Unretained(this)),
      l10n_util::GetStringUTF16(IDS_ORBVERSE_SCREENSHOT_COPY));
  copy->SetStyle(ui::ButtonStyle::kProminent);
  copy->SetImageModel(
      views::Button::STATE_NORMAL,
      ui::ImageModel::FromVectorIcon(vector_icons::kOrbverseCopyIcon,
                                     ui::kColorButtonForegroundProminent,
                                     kIconSize));
  SetInitiallyFocusedView(row->AddChildView(std::move(copy)));

  // base::Unretained: the callback runs while the widget closes, before
  // this view is deleted.
  RegisterWindowClosingCallback(base::BindOnce(
      &ScreenshotCardView::NotifyClosed, base::Unretained(this)));
}

ScreenshotCardView::~ScreenshotCardView() = default;

void ScreenshotCardView::DetachController() {
  controller_.reset();
}

void ScreenshotCardView::NotifyClosed() {
  if (controller_) {
    controller_->OnCardClosed();
  }
}

void ScreenshotCardView::Copy() {
  // Closes this card (asynchronously).
  if (controller_) {
    controller_->CopyResult();
  }
}

void ScreenshotCardView::Save() {
  // Closes this card (asynchronously).
  if (controller_) {
    controller_->SaveResult();
  }
}

BEGIN_METADATA(ScreenshotCardView)
END_METADATA

}  // namespace orbverse::screenshot
