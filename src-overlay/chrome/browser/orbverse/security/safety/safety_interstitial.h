// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SECURITY_SAFETY_SAFETY_INTERSTITIAL_H_
#define CHROME_BROWSER_ORBVERSE_SECURITY_SAFETY_SAFETY_INTERSTITIAL_H_

#include <string>

#include "content/public/browser/navigation_throttle.h"

class GURL;

namespace content {
class BrowserContext;
class NavigationHandle;
}  // namespace content

// The Orbverse warning page for sites on a phishing / malware ("safety")
// list (docs/SECURITY-SPEED-PLAN.md §12.5, design picture Dangerous.png).
// The lists themselves are filter lists of the ad blocker's catalog (flag
// `security`), checked by AdblockService::CheckDocument() in the ad
// blocker's document throttle, which calls this API (docs/ADBLOCK-PLAN.md
// A5). UI thread only.
namespace orbverse::security {

// What matched, for the "Details" part of the page. Filled by the caller
// (the ad blocker knows its catalog).
struct SafetyListMatch {
  std::string list_id;        // Catalog id ("urlhaus").
  std::string list_title;     // Human-readable list name.
  std::string list_homepage;  // Where to report a false positive.
};

// Whether top-level navigations to `url` must be checked against the safety
// lists: Settings > "Warn about dangerous sites" is on, and the user has not
// turned Protections off for the site or chosen "Open the site anyway"
// (orbverse_protections Feature::kSafetyLists).
bool ShouldCheckSafetyLists(content::BrowserContext* context, const GURL& url);

// Shows the Orbverse warning page for `handle` (a primary main-frame
// navigation the caller deferred) and returns the result to cancel the
// navigation with, e.g.
//   CancelDeferredNavigation(ShowSafetyInterstitial(navigation_handle(), m));
// "Go back" leaves the page; "Open the site anyway" stores a per-site
// exception (Feature::kSafetyLists) and reloads.
content::NavigationThrottle::ThrottleCheckResult ShowSafetyInterstitial(
    content::NavigationHandle* handle,
    const SafetyListMatch& match);

}  // namespace orbverse::security

#endif  // CHROME_BROWSER_ORBVERSE_SECURITY_SAFETY_SAFETY_INTERSTITIAL_H_
