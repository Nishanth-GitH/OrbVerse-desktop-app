// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SECURITY_FORGET_ON_CLOSE_FORGET_ON_CLOSE_H_
#define CHROME_BROWSER_ORBVERSE_SECURITY_FORGET_ON_CLOSE_FORGET_ON_CLOSE_H_

#include "chrome/browser/orbverse/security/orbverse_security_prefs.h"

class GURL;
class PrefService;

namespace content {
class BrowserContext;
class NavigationHandle;
}  // namespace content

// "Forget this site when I close it" (docs/SECURITY-SPEED-PLAN.md A19): for
// sites the user picked (switch in the lock-icon bubble), the site's cookies,
// storage (localStorage, IndexedDB, service workers, cache storage...) and
// HTTP cache are deleted a moment after its last tab in the profile closes or
// navigates to another site. The page-info row also marks the site's cookies
// "Delete when Orbverse closes" (Chromium's session-only cookie setting), so
// the data is gone after a browser exit too, when tabs close without this
// code getting a chance to run.
//
// Cost: one WebContentsUserData per tab, a map lookup per committed main-frame
// navigation; nothing per request, no new process or timer.
namespace orbverse::security::forget_on_close {

bool IsEnabledForSite(const PrefService& prefs, const GURL& url);
bool IsEnabledForSite(content::BrowserContext* context, const GURL& url);
// Adds or removes the site of `url`. Regular profiles only (Private windows
// forget everything anyway); no-op for non-http(s) URLs.
void SetEnabledForSite(content::BrowserContext* context,
                       const GURL& url,
                       bool enabled);

// Called for every navigation (chrome_content_browser_client_navigation_
// throttles.cc): makes sure the tab is counted. Adds no throttle.
void MaybeTrackNavigation(content::NavigationHandle& handle);

}  // namespace orbverse::security::forget_on_close

#endif  // CHROME_BROWSER_ORBVERSE_SECURITY_FORGET_ON_CLOSE_FORGET_ON_CLOSE_H_
