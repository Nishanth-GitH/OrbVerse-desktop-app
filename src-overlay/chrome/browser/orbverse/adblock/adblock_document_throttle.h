// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_DOCUMENT_THROTTLE_H_
#define CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_DOCUMENT_THROTTLE_H_

#include "base/memory/weak_ptr.h"
#include "components/orbverse_adblock/core/adblock_types.h"
#include "content/public/browser/navigation_throttle.h"

namespace content {
class NavigationThrottleRegistry;
}

namespace orbverse_adblock {

// Blocks top-level navigations to sites on a safety (phishing / malware)
// list, through the ad blocker's `$document` rules
// (docs/SECURITY-SPEED-PLAN.md 12.3, docs/ADBLOCK-PLAN.md phase A5).
// Applies unless the user turned Protections off for the site (Feature::kAll
// / kSafetyLists); ads and trackers being allowed does not matter.
// Shows a plain blocked page for now; the security plan's interstitial
// (Dangerous.png, "Go back" / "Details" / "Continue") replaces it.
class AdblockDocumentThrottle : public content::NavigationThrottle {
 public:
  static void MaybeCreateAndAdd(content::NavigationThrottleRegistry& registry);

  explicit AdblockDocumentThrottle(
      content::NavigationThrottleRegistry& registry);
  AdblockDocumentThrottle(const AdblockDocumentThrottle&) = delete;
  AdblockDocumentThrottle& operator=(const AdblockDocumentThrottle&) = delete;
  ~AdblockDocumentThrottle() override;

  // content::NavigationThrottle:
  ThrottleCheckResult WillStartRequest() override;
  ThrottleCheckResult WillRedirectRequest() override;
  const char* GetNameForLogging() override;

 private:
  ThrottleCheckResult Check();
  void OnChecked(CheckResult result);

  base::WeakPtrFactory<AdblockDocumentThrottle> weak_factory_{this};
};

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_DOCUMENT_THROTTLE_H_
