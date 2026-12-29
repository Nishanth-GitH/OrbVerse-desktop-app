// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SPEED_KEEP_AWAKE_H_
#define CHROME_BROWSER_ORBVERSE_SPEED_KEEP_AWAKE_H_

#include <string>

class GURL;
class Profile;

// "Keep this site awake" (docs/SPEED-PLAN.md 4.3.3). A site is kept awake
// when its host is on Chromium's tab discarding exception list, the same list
// as Settings > Performance > "Keep these sites awake" (upstream: "Always keep
// these sites active") and the memory saver bubble's "always keep this site
// active" button. Memory saver then never puts its tabs to sleep (urgent
// discards under real memory pressure can still happen, as upstream).
namespace orbverse::speed {

// The list key for `url`: its host, as the memory saver bubble stores it.
// Empty when `url` cannot be kept awake (not http/https, or no host).
std::string KeepAwakeKeyForUrl(const GURL& url);

// Whether the "Keep this site awake" command applies: a regular (not
// private, not guest) profile and an http/https page with a host.
bool CanKeepSiteAwake(Profile* profile, const GURL& url);

// Whether the host of `url` is on the list.
bool IsSiteKeptAwake(Profile* profile, const GURL& url);

// Adds (`awake` = true) or removes the host of `url`. No-op when
// CanKeepSiteAwake() is false.
void SetSiteKeptAwake(Profile* profile, const GURL& url, bool awake);

// Same as SetSiteKeptAwake() for a host string (the Speed report page sends
// hosts). Ignores empty hosts and non-regular profiles.
void SetHostKeptAwake(Profile* profile, const std::string& host, bool awake);

}  // namespace orbverse::speed

#endif  // CHROME_BROWSER_ORBVERSE_SPEED_KEEP_AWAKE_H_
