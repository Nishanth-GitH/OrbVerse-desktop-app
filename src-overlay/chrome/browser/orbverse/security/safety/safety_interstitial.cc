// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/security/safety/safety_interstitial.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "chrome/browser/browser_process.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "chrome/browser/orbverse/security/orbverse_security_prefs.h"
#include "chrome/browser/orbverse/security/safety/safety_blocking_page.h"
#include "components/prefs/pref_service.h"
#include "components/security_interstitials/content/security_interstitial_controller_client.h"
#include "components/security_interstitials/content/security_interstitial_tab_helper.h"
#include "components/security_interstitials/content/settings_page_helper.h"
#include "components/security_interstitials/core/metrics_helper.h"
#include "components/user_prefs/user_prefs.h"
#include "content/public/browser/browser_context.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/web_contents.h"
#include "net/base/net_errors.h"
#include "url/gurl.h"

namespace orbverse::security {

bool ShouldCheckSafetyLists(content::BrowserContext* context, const GURL& url) {
  if (!context || !url.SchemeIsHTTPOrHTTPS()) {
    return false;
  }
  const PrefService* prefs = user_prefs::UserPrefs::Get(context);
  if (prefs && !prefs->GetBoolean(prefs::kSafetyListsEnabled)) {
    return false;
  }
  return orbverse::protections::IsEnabled(
      context, url, orbverse::protections::Feature::kSafetyLists);
}

content::NavigationThrottle::ThrottleCheckResult ShowSafetyInterstitial(
    content::NavigationHandle* handle,
    const SafetyListMatch& match) {
  content::WebContents* web_contents = handle->GetWebContents();
  const GURL& url = handle->GetURL();

  security_interstitials::MetricsHelper::ReportDetails report_details;
  report_details.metric_prefix = "orbverse_safety_list";
  auto controller =
      std::make_unique<security_interstitials::SecurityInterstitialControllerClient>(
          web_contents,
          std::make_unique<security_interstitials::MetricsHelper>(
              url, report_details, /*history_service=*/nullptr),
          user_prefs::UserPrefs::Get(web_contents->GetBrowserContext()),
          g_browser_process->GetApplicationLocale(),
          GURL("chrome://newtab/"), /*settings_page_helper=*/nullptr);

  auto blocking_page = std::make_unique<SafetyBlockingPage>(
      web_contents, url, match, std::move(controller));
  std::optional<std::string> html = blocking_page->GetHTMLContents();
  security_interstitials::SecurityInterstitialTabHelper::AssociateBlockingPage(
      handle, std::move(blocking_page));
  return content::NavigationThrottle::ThrottleCheckResult(
      content::NavigationThrottle::CANCEL, net::ERR_BLOCKED_BY_CLIENT,
      std::move(html));
}

}  // namespace orbverse::security
