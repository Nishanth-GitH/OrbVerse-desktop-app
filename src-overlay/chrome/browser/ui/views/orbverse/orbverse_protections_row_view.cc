// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/views/orbverse/orbverse_protections_row_view.h"

#include <utility>

#include "base/functional/bind.h"
#include "chrome/app/vector_icons/vector_icons.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "chrome/browser/ui/views/chrome_layout_provider.h"
#include "chrome/browser/ui/views/controls/rich_controls_container_view.h"
#include "chrome/browser/ui/views/page_info/page_info_view_factory.h"
#include "chrome/grit/generated_resources.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/reload_type.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/controls/button/toggle_button.h"
#include "ui/views/controls/label.h"
#include "ui/views/layout/fill_layout.h"
#include "ui/views/view_class_properties.h"

namespace orbverse {

DEFINE_CLASS_ELEMENT_IDENTIFIER_VALUE(ProtectionsRowView, kToggleElementId);

// static
std::unique_ptr<ProtectionsRowView> ProtectionsRowView::CreateForWebContents(
    content::WebContents* web_contents) {
  if (!web_contents) {
    return nullptr;
  }
  const GURL& url = web_contents->GetLastCommittedURL();
  if (protections::GetSiteKey(url).empty()) {
    return nullptr;
  }
  return std::make_unique<ProtectionsRowView>(web_contents, url);
}

ProtectionsRowView::ProtectionsRowView(content::WebContents* web_contents,
                                       const GURL& url)
    : web_contents_(web_contents->GetWeakPtr()), url_(url) {
  SetLayoutManager(std::make_unique<views::FillLayout>());

  const bool enabled = protections::IsEnabled(
      web_contents->GetBrowserContext(), url_, protections::Feature::kAll);

  row_ = AddChildView(std::make_unique<RichControlsContainerView>());
  row_->SetIcon(PageInfoViewFactory::GetImageModel(kSecurityIcon));
  row_->SetTitle(l10n_util::GetStringUTF16(IDS_ORBVERSE_PROTECTIONS_TITLE));
  subtitle_ = row_->AddSecondaryLabel(std::u16string());

  const int spacing = ChromeLayoutProvider::Get()->GetDistanceMetric(
      views::DISTANCE_RELATED_LABEL_HORIZONTAL);
  auto toggle = std::make_unique<views::ToggleButton>(base::BindRepeating(
      &ProtectionsRowView::OnTogglePressed, base::Unretained(this)));
  toggle->SetPreferredSize(gfx::Size(toggle->GetPreferredSize().width(),
                                     row_->GetFirstLineHeight()));
  // Same switch, size and place as Chromium's permission rows below it
  // (PermissionToggleRowView: no margin after the switch).
  toggle->SetProperty(views::kMarginsKey, gfx::Insets::TLBR(0, spacing, 0, 0));
  toggle->GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_ORBVERSE_PROTECTIONS_TITLE));
  toggle->SetProperty(views::kElementIdentifierKey, kToggleElementId);
  toggle->SetIsOn(enabled);
  toggle_ = row_->AddControl(std::move(toggle));

  UpdateSubtitle(enabled);
}

ProtectionsRowView::~ProtectionsRowView() = default;

void ProtectionsRowView::OnTogglePressed() {
  content::WebContents* web_contents = web_contents_.get();
  if (!web_contents) {
    return;
  }
  const bool enabled = toggle_->GetIsOn();
  protections::SetEnabled(web_contents->GetBrowserContext(), url_, enabled,
                          protections::Feature::kAll);
  UpdateSubtitle(enabled);
  // Protections apply when the page loads (adblock, link cleaning,
  // fingerprinting), so reload to apply the new choice.
  web_contents->GetController().Reload(content::ReloadType::NORMAL,
                                       /*check_for_repost=*/true);
}

void ProtectionsRowView::UpdateSubtitle(bool enabled) {
  subtitle_->SetText(l10n_util::GetStringUTF16(
      enabled ? IDS_ORBVERSE_PROTECTIONS_ON_SUBTITLE
              : IDS_ORBVERSE_PROTECTIONS_OFF_SUBTITLE));
}

BEGIN_METADATA(ProtectionsRowView)
END_METADATA

}  // namespace orbverse
