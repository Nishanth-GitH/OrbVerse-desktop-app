// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SECURITY_SAFETY_SAFETY_BLOCKING_PAGE_H_
#define CHROME_BROWSER_ORBVERSE_SECURITY_SAFETY_SAFETY_BLOCKING_PAGE_H_

#include <memory>
#include <string>

#include "chrome/browser/orbverse/security/safety/safety_interstitial.h"
#include "components/security_interstitials/content/security_interstitial_page.h"

namespace orbverse::security {

// Committed interstitial (security_interstitials::SecurityInterstitialPage)
// with Orbverse's own self-contained HTML in the design's error-page style.
// The page talks back through the standard `certificateErrorPageController`
// object that Chromium installs in error pages.
class SafetyBlockingPage
    : public security_interstitials::SecurityInterstitialPage {
 public:
  static const SecurityInterstitialPage::TypeID kTypeForTesting;

  SafetyBlockingPage(
      content::WebContents* web_contents,
      const GURL& request_url,
      const SafetyListMatch& match,
      std::unique_ptr<
          security_interstitials::SecurityInterstitialControllerClient>
          controller);
  SafetyBlockingPage(const SafetyBlockingPage&) = delete;
  SafetyBlockingPage& operator=(const SafetyBlockingPage&) = delete;
  ~SafetyBlockingPage() override;

  // security_interstitials::SecurityInterstitialPage:
  std::string GetHTMLContents() override;
  void OnInterstitialClosing() override;
  void CommandReceived(const std::string& command) override;
  TypeID GetTypeForTesting() override;

 protected:
  // security_interstitials::SecurityInterstitialPage:
  void PopulateInterstitialStrings(base::DictValue& load_time_data) override;

 private:
  const SafetyListMatch match_;
};

}  // namespace orbverse::security

#endif  // CHROME_BROWSER_ORBVERSE_SECURITY_SAFETY_SAFETY_BLOCKING_PAGE_H_
