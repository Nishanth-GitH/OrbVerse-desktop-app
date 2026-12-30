// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/views/orbverse/orbverse_forget_site_row_view.h"

#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "chrome/browser/content_settings/host_content_settings_map_factory.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "chrome/browser/orbverse/security/forget_on_close/forget_on_close.h"
#include "chrome/browser/ui/views/chrome_layout_provider.h"
#include "chrome/browser/ui/views/controls/rich_controls_container_view.h"
#include "chrome/browser/ui/views/page_info/page_info_view_factory.h"
#include "chrome/grit/generated_resources.h"
#include "components/content_settings/core/browser/host_content_settings_map.h"
#include "components/content_settings/core/common/content_settings.h"
#include "components/content_settings/core/common/content_settings_pattern.h"
#include "components/content_settings/core/common/content_settings_types.h"
#include "components/vector_icons/vector_icons.h"
#include "content/public/browser/browser_context.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/controls/button/toggle_button.h"
#include "ui/views/controls/label.h"
#include "ui/views/layout/fill_layout.h"
#include "ui/views/view_class_properties.h"

namespace orbverse {

namespace {

// "[*.]example.com" (or the bare host for IP addresses / intranet names).
ContentSettingsPattern SitePattern(const std::string& site) {
  ContentSettingsPattern pattern =
      ContentSettingsPattern::FromString("[*.]" + site);
  if (!pattern.IsValid()) {
    pattern = ContentSettingsPattern::FromString(site);
  }
  return pattern;
}

// Chromium's "Delete data when all windows are closed" for the site's
// cookies (and, through Chromium's session-only storage policy, its other
// site data), so a browser exit forgets the site as well.
void SetCookiesSessionOnly(content::BrowserContext* context,
                           const GURL& url,
                           bool session_only) {
  HostContentSettingsMap* map =
      HostContentSettingsMapFactory::GetForProfile(context);
  const std::string site = protections::GetSiteKey(url);
  if (!map || site.empty()) {
    return;
  }
  const ContentSettingsPattern pattern = SitePattern(site);
  if (!pattern.IsValid()) {
    return;
  }
  if (!session_only &&
      map->GetContentSetting(url, url, ContentSettingsType::COOKIES) !=
          CONTENT_SETTING_SESSION_ONLY) {
    return;  // The user chose something else since; leave it.
  }
  map->SetContentSettingCustomScope(
      pattern, ContentSettingsPattern::Wildcard(), ContentSettingsType::COOKIES,
      session_only ? CONTENT_SETTING_SESSION_ONLY : CONTENT_SETTING_DEFAULT);
}

}  // namespace

DEFINE_CLASS_ELEMENT_IDENTIFIER_VALUE(ForgetSiteRowView, kToggleElementId);

// static
std::unique_ptr<ForgetSiteRowView> ForgetSiteRowView::CreateForWebContents(
    content::WebContents* web_contents) {
  if (!web_contents || web_contents->GetBrowserContext()->IsOffTheRecord()) {
    return nullptr;
  }
  const GURL& url = web_contents->GetLastCommittedURL();
  if (protections::GetSiteKey(url).empty()) {
    return nullptr;
  }
  return std::make_unique<ForgetSiteRowView>(web_contents, url);
}

ForgetSiteRowView::ForgetSiteRowView(content::WebContents* web_contents,
                                     const GURL& url)
    : web_contents_(web_contents->GetWeakPtr()), url_(url) {
  SetLayoutManager(std::make_unique<views::FillLayout>());

  const bool enabled = security::forget_on_close::IsEnabledForSite(
      web_contents->GetBrowserContext(), url_);

  row_ = AddChildView(std::make_unique<RichControlsContainerView>());
  row_->SetIcon(PageInfoViewFactory::GetImageModel(vector_icons::kCookieIcon));
  row_->SetTitle(l10n_util::GetStringUTF16(IDS_ORBVERSE_FORGET_SITE_TITLE));
  subtitle_ = row_->AddSecondaryLabel(std::u16string());

  const int spacing = ChromeLayoutProvider::Get()->GetDistanceMetric(
      views::DISTANCE_RELATED_LABEL_HORIZONTAL);
  auto toggle = std::make_unique<views::ToggleButton>(base::BindRepeating(
      &ForgetSiteRowView::OnTogglePressed, base::Unretained(this)));
  toggle->SetPreferredSize(gfx::Size(toggle->GetPreferredSize().width(),
                                     row_->GetFirstLineHeight()));
  // Same switch, size and place as Chromium's permission rows below it
  // (PermissionToggleRowView: no margin after the switch).
  toggle->SetProperty(views::kMarginsKey, gfx::Insets::TLBR(0, spacing, 0, 0));
  toggle->GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_ORBVERSE_FORGET_SITE_TITLE));
  toggle->SetProperty(views::kElementIdentifierKey, kToggleElementId);
  toggle->SetIsOn(enabled);
  toggle_ = row_->AddControl(std::move(toggle));

  UpdateSubtitle(enabled);
}

ForgetSiteRowView::~ForgetSiteRowView() = default;

void ForgetSiteRowView::OnTogglePressed() {
  content::WebContents* web_contents = web_contents_.get();
  if (!web_contents) {
    return;
  }
  const bool enabled = toggle_->GetIsOn();
  content::BrowserContext* context = web_contents->GetBrowserContext();
  security::forget_on_close::SetEnabledForSite(context, url_, enabled);
  SetCookiesSessionOnly(context, url_, enabled);
  UpdateSubtitle(enabled);
}

void ForgetSiteRowView::UpdateSubtitle(bool enabled) {
  subtitle_->SetText(l10n_util::GetStringUTF16(
      enabled ? IDS_ORBVERSE_FORGET_SITE_ON_SUBTITLE
              : IDS_ORBVERSE_FORGET_SITE_OFF_SUBTITLE));
}

BEGIN_METADATA(ForgetSiteRowView)
END_METADATA

}  // namespace orbverse
