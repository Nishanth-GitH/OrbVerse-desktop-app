// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SECURITY_QUERY_FILTER_QUERY_FILTER_THROTTLE_H_
#define CHROME_BROWSER_ORBVERSE_SECURITY_QUERY_FILTER_QUERY_FILTER_THROTTLE_H_

#include "content/public/browser/navigation_throttle.h"

class GURL;

namespace content {
class NavigationThrottleRegistry;
}

namespace orbverse::query_filter {

// Removes tracking parameters (query_filter.h) from top-level navigations: when
// the request URL (or a redirect target) carries them, the navigation is
// cancelled and restarted with the cleaned URL. Only for cross-site (or
// browser-started, e.g. typed / external app) navigations of the primary main
// frame, not POST, not back/forward, not reloads. Controlled by the pref
// orbverse.security.strip_tracking_params (default on), the per-site
// Protections setting (Feature::kStripTrackingParams) and
// orbverse.security.strip_utm_params for utm_* (default off).
class QueryFilterThrottle : public content::NavigationThrottle {
 public:
  static void MaybeCreateAndAdd(content::NavigationThrottleRegistry& registry);

  explicit QueryFilterThrottle(content::NavigationThrottleRegistry& registry);
  QueryFilterThrottle(const QueryFilterThrottle&) = delete;
  QueryFilterThrottle& operator=(const QueryFilterThrottle&) = delete;
  ~QueryFilterThrottle() override;

  // content::NavigationThrottle:
  ThrottleCheckResult WillStartRequest() override;
  ThrottleCheckResult WillRedirectRequest() override;
  const char* GetNameForLogging() override;

 private:
  // `previous_url` is the page/URL the request comes from (initiator or the
  // previous hop of a redirect), used for the cross-site check.
  ThrottleCheckResult MaybeRestartWithoutTrackingParams(
      const GURL& previous_url);
};

}  // namespace orbverse::query_filter

#endif  // CHROME_BROWSER_ORBVERSE_SECURITY_QUERY_FILTER_QUERY_FILTER_THROTTLE_H_
