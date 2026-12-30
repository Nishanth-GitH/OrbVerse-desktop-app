// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/security/query_filter/query_filter_throttle.h"

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/location.h"
#include "base/memory/weak_ptr.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "chrome/browser/orbverse/security/orbverse_security_prefs.h"
#include "chrome/browser/orbverse/security/query_filter/query_filter.h"
#include "components/prefs/pref_service.h"
#include "components/user_prefs/user_prefs.h"
#include "content/public/browser/browser_context.h"
#include "content/public/browser/browser_task_traits.h"
#include "content/public/browser/browser_thread.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/navigation_throttle_registry.h"
#include "content/public/browser/reload_type.h"
#include "content/public/browser/web_contents.h"
#include "content/public/common/referrer.h"
#include "net/base/registry_controlled_domains/registry_controlled_domain.h"
#include "ui/base/page_transition_types.h"
#include "url/gurl.h"
#include "url/origin.h"

namespace orbverse::query_filter {

namespace {

void LoadCleanedUrl(base::WeakPtr<content::WebContents> web_contents,
                    content::NavigationController::LoadURLParams params) {
  if (!web_contents) {
    return;
  }
  web_contents->GetController().LoadURLWithParams(params);
}

}  // namespace

// static
void QueryFilterThrottle::MaybeCreateAndAdd(
    content::NavigationThrottleRegistry& registry) {
  content::NavigationHandle& handle = registry.GetNavigationHandle();
  if (!handle.IsInPrimaryMainFrame() || !handle.GetURL().SchemeIsHTTPOrHTTPS()) {
    return;
  }
  registry.AddThrottle(std::make_unique<QueryFilterThrottle>(registry));
}

QueryFilterThrottle::QueryFilterThrottle(
    content::NavigationThrottleRegistry& registry)
    : content::NavigationThrottle(registry) {}

QueryFilterThrottle::~QueryFilterThrottle() = default;

content::NavigationThrottle::ThrottleCheckResult
QueryFilterThrottle::WillStartRequest() {
  const std::optional<url::Origin>& initiator =
      navigation_handle()->GetInitiatorOrigin();
  return MaybeRestartWithoutTrackingParams(initiator ? initiator->GetURL()
                                                     : GURL());
}

content::NavigationThrottle::ThrottleCheckResult
QueryFilterThrottle::WillRedirectRequest() {
  const std::vector<GURL>& chain = navigation_handle()->GetRedirectChain();
  // The last entry is the redirect target (the current URL).
  return MaybeRestartWithoutTrackingParams(
      chain.size() >= 2 ? chain[chain.size() - 2] : GURL());
}

const char* QueryFilterThrottle::GetNameForLogging() {
  return "OrbverseQueryFilterThrottle";
}

content::NavigationThrottle::ThrottleCheckResult
QueryFilterThrottle::MaybeRestartWithoutTrackingParams(
    const GURL& previous_url) {
  content::NavigationHandle* handle = navigation_handle();
  const GURL& url = handle->GetURL();

  // Keep exact replays: POST bodies, history navigations and reloads.
  if (handle->IsPost() || handle->IsHistory() ||
      handle->GetReloadType() != content::ReloadType::NONE ||
      ui::PageTransitionCoreTypeIs(handle->GetPageTransition(),
                                   ui::PAGE_TRANSITION_RELOAD)) {
    return PROCEED;
  }

  // Only cross-site hops: same-site links keep their parameters (first-party
  // flows sometimes need them). Browser-started navigations without an
  // initiator (typed, bookmarks, links from other apps) are always cleaned.
  if (previous_url.is_valid() &&
      net::registry_controlled_domains::SameDomainOrHost(
          previous_url, url,
          net::registry_controlled_domains::INCLUDE_PRIVATE_REGISTRIES)) {
    return PROCEED;
  }

  content::WebContents* web_contents = handle->GetWebContents();
  if (!web_contents) {
    return PROCEED;
  }
  content::BrowserContext* context = web_contents->GetBrowserContext();
  PrefService* prefs = user_prefs::UserPrefs::Get(context);
  if (!prefs ||
      !prefs->GetBoolean(security::prefs::kStripTrackingParams) ||
      !protections::IsEnabled(*prefs, url,
                              protections::Feature::kStripTrackingParams)) {
    return PROCEED;
  }

  std::optional<GURL> cleaned = StripTrackingParams(
      url, prefs->GetBoolean(security::prefs::kStripUtmParams));
  if (!cleaned || *cleaned == url) {
    return PROCEED;
  }

  content::NavigationController::LoadURLParams params(*cleaned);
  params.referrer = content::Referrer(handle->GetReferrer());
  params.transition_type = handle->GetPageTransition();
  params.is_renderer_initiated = handle->IsRendererInitiated();
  params.initiator_origin = handle->GetInitiatorOrigin();
  params.source_site_instance = handle->GetStartingSiteInstance();
  params.has_user_gesture = handle->HasUserGesture();

  // The navigation can't be changed in place; restart it once the current one
  // is cancelled. The cleaned URL has no tracking parameters, so this can't
  // loop.
  content::GetUIThreadTaskRunner({})->PostTask(
      FROM_HERE, base::BindOnce(&LoadCleanedUrl, web_contents->GetWeakPtr(),
                                std::move(params)));
  return CANCEL_AND_IGNORE;
}

}  // namespace orbverse::query_filter
