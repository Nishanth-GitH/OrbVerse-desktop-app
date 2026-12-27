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
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/navigation_throttle_registry.h"
#include "content/public/browser/web_contents.h"
#include "net/base/net_errors.h"
#include "url/gurl.h"

namespace orbverse_adblock {

namespace {

// Self-contained page (no external resources). Replaced by the security
// plan's interstitial.
constexpr char kBlockedPage[] = R"html(<!doctype html>
<html><head><meta charset="utf-8"><title>Site blocked</title>
<style>body{font:15px system-ui,sans-serif;max-width:520px;margin:15vh auto;
padding:0 24px;color:#ddd;background:#1c1c1e}h1{font-size:22px;font-weight:600}
p{line-height:1.5;color:#aaa}</style></head><body>
<h1>This site is dangerous</h1>
<p>It is on a list of sites known for phishing or harmful software, so
Orbverse did not open it.</p>
<p>If you trust this site, turn off Protections for it in the lock menu of
the address bar.</p>
</body></html>)html";

}  // namespace

// static
void AdblockDocumentThrottle::MaybeCreateAndAdd(
    content::NavigationThrottleRegistry& registry) {
  content::NavigationHandle& handle = registry.GetNavigationHandle();
  if (!handle.IsInPrimaryMainFrame() || !handle.GetURL().SchemeIsHTTPOrHTTPS() ||
      !AdblockService::Get() ||
      !IsActiveForContext(handle.GetWebContents()->GetBrowserContext())) {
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
  if (!service || !service->engine_ready() || !url.SchemeIsHTTPOrHTTPS() ||
      !orbverse::protections::IsEnabled(
          navigation_handle()->GetWebContents()->GetBrowserContext(), url,
          orbverse::protections::Feature::kSafetyLists)) {
    return PROCEED;
  }
  service->CheckDocument(url,
                         base::BindOnce(&AdblockDocumentThrottle::OnChecked,
                                        weak_factory_.GetWeakPtr()));
  return DEFER;
}

void AdblockDocumentThrottle::OnChecked(CheckResult result) {
  if (result.block && result.security) {
    CancelDeferredNavigation(ThrottleCheckResult(
        BLOCK_REQUEST, net::ERR_BLOCKED_BY_CLIENT, std::string(kBlockedPage)));
    return;
  }
  Resume();
}

}  // namespace orbverse_adblock
