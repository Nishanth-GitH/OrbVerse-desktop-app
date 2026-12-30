// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/views/orbverse/speed/keep_awake_row_view.h"

#include <utility>

#include "base/functional/bind.h"
#include "chrome/app/vector_icons/vector_icons.h"
#include "chrome/browser/orbverse/speed/keep_awake.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/views/chrome_layout_provider.h"
#include "chrome/browser/ui/views/controls/rich_controls_container_view.h"
#include "chrome/browser/ui/views/page_info/page_info_view_factory.h"
#include "chrome/grit/generated_resources.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/controls/button/toggle_button.h"
#include "ui/views/controls/label.h"
#include "ui/views/layout/fill_layout.h"
#include "ui/views/view_class_properties.h"

namespace orbverse::speed {

DEFINE_CLASS_ELEMENT_IDENTIFIER_VALUE(KeepAwakeRowView, kToggleElementId);

// static
std::unique_ptr<KeepAwakeRowView> KeepAwakeRowView::CreateForWebContents(
    content::WebContents* web_contents) {
  if (!web_contents) {
    return nullptr;
  }
  Profile* profile =
      Profile::FromBrowserContext(web_contents->GetBrowserContext());
  const GURL& url = web_contents->GetLastCommittedURL();
  if (!CanKeepSiteAwake(profile, url)) {
    return nullptr;
  }
  return std::make_unique<KeepAwakeRowView>(profile, url);
}

KeepAwakeRowView::KeepAwakeRowView(Profile* profile, const GURL& url)
    : profile_(profile->GetWeakPtr()), url_(url) {
  SetLayoutManager(std::make_unique<views::FillLayout>());

  const bool awake = IsSiteKeptAwake(profile, url_);

  row_ = AddChildView(std::make_unique<RichControlsContainerView>());
  // Lucide "moon" (speed/0010), the sleeping-tab icon.
  row_->SetIcon(PageInfoViewFactory::GetImageModel(kOrbverseMoonIcon));
  row_->SetTitle(l10n_util::GetStringUTF16(IDS_ORB_SPEED_PAGE_INFO_KEEP_AWAKE));
  subtitle_ = row_->AddSecondaryLabel(std::u16string());

  const int spacing = ChromeLayoutProvider::Get()->GetDistanceMetric(
      views::DISTANCE_RELATED_LABEL_HORIZONTAL);
  auto toggle = std::make_unique<views::ToggleButton>(base::BindRepeating(
      &KeepAwakeRowView::OnTogglePressed, base::Unretained(this)));
  toggle->SetPreferredSize(gfx::Size(toggle->GetPreferredSize().width(),
                                     row_->GetFirstLineHeight()));
  // Same switch, size and place as Chromium's permission rows below it
  // (PermissionToggleRowView: no margin after the switch).
  toggle->SetProperty(views::kMarginsKey, gfx::Insets::TLBR(0, spacing, 0, 0));
  toggle->GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_ORB_SPEED_PAGE_INFO_KEEP_AWAKE));
  toggle->SetProperty(views::kElementIdentifierKey, kToggleElementId);
  toggle->SetIsOn(awake);
  toggle_ = row_->AddControl(std::move(toggle));

  UpdateSubtitle(awake);
}

KeepAwakeRowView::~KeepAwakeRowView() = default;

void KeepAwakeRowView::OnTogglePressed() {
  Profile* profile = profile_.get();
  if (!profile) {
    return;
  }
  const bool awake = toggle_->GetIsOn();
  SetSiteKeptAwake(profile, url_, awake);
  UpdateSubtitle(awake);
}

void KeepAwakeRowView::UpdateSubtitle(bool awake) {
  subtitle_->SetText(l10n_util::GetStringUTF16(
      awake ? IDS_ORB_SPEED_PAGE_INFO_KEEP_AWAKE_ON
            : IDS_ORB_SPEED_PAGE_INFO_KEEP_AWAKE_OFF));
}

BEGIN_METADATA(KeepAwakeRowView)
END_METADATA

}  // namespace orbverse::speed
