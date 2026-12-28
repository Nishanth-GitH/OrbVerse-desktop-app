// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/orbverse/adblock/adblock_document_throttle.h"

#include <memory>
#include <optional>
#include <string>

#include "base/functional/bind.h"
#include "chrome/browser/orbverse/adblock/adblock_service.h"
#include "chrome/browser/orbverse/adblock/adblock_site_settings.h"
#include "chrome/browser/orbverse/security/safety/safety_interstitial.h"
#include "components/orbverse_adblock/core/filter_list_catalog.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/navigation_throttle_registry.h"
#include "content/public/browser/web_contents.h"
#include "net/base/net_errors.h"
#include "url/gurl.h"

namespace orbverse_adblock {

// static
void AdblockDocumentThrottle::MaybeCreateAndAdd(
    content::NavigationThrottleRegistry& registry) {
  content::NavigationHandle& handle = registry.GetNavigationHandle();
  // Not tied to the ad blocker being on (globally or in Private windows):
  // dangerous-site warnings are a security feature with their own switch
  // (Settings > "Warn about dangerous sites", checked per URL in Check()).
  // The engine and the safety lists stay loaded and updated while the ad
  // blocker is off (security/SECURITY-SPEED-PLAN "Safety lists").
  if (!handle.IsInPrimaryMainFrame() || !handle.GetURL().SchemeIsHTTPOrHTTPS() ||
      !AdblockService::Get()) {
    return;
  }
  registry.AddThrottle(std::make_unique<AdblockDocumentThrottle>(registry));
}

AdblockDocumentThrottle::AdblockDocumentThrottle(
    content::NavigationThrottleRegistry& registry)
    : content::NavigationThrottle(registry) {}

AdblockDocumentThrottle::~AdblockDocumentThrottle() = default;

content::NavigationThrottle::ThrottleCheckResult
AdblockDocumentThrottle::WillStartRequest() {
  return Check();
}

content::NavigationThrottle::ThrottleCheckResult
AdblockDocumentThrottle::WillRedirectRequest() {
  return Check();
}

const char* AdblockDocumentThrottle::GetNameForLogging() {
  return "OrbverseAdblockDocumentThrottle";
}

content::NavigationThrottle::ThrottleCheckResult
AdblockDocumentThrottle::Check() {
  AdblockService* service = AdblockService::Get();
  const GURL& url = navigation_handle()->GetURL();
  // Settings > "Warn about dangerous sites", Protections and the per-site
  // "Open the site anyway" choice (orbverse/security/safety).
  if (!service || !service->engine_ready() || !url.SchemeIsHTTPOrHTTPS() ||
      !orbverse::security::ShouldCheckSafetyLists(
          navigation_handle()->GetWebContents()->GetBrowserContext(), url)) {
    return PROCEED;
  }
  service->CheckDocument(url,
                         base::BindOnce(&AdblockDocumentThrottle::OnChecked,
                                        weak_factory_.GetWeakPtr()));
  return DEFER;
}

void AdblockDocumentThrottle::OnChecked(CheckResult result) {
  if (result.block && result.security) {
    // The Orbverse warning page (docs/SECURITY-SPEED-PLAN.md 12.5).
    orbverse::security::SafetyListMatch match;
    match.list_id = result.list_id;
    if (const CatalogEntry* entry = FindCatalogEntry(result.list_id)) {
      match.list_title = entry->title;
      match.list_homepage = entry->homepage;
    }
    CancelDeferredNavigation(
        orbverse::security::ShowSafetyInterstitial(navigation_handle(), match));
    return;
  }
  Resume();
}

}  // namespace orbverse_adblock
