// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_SITE_SETTINGS_H_
#define CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_SITE_SETTINGS_H_

#include "components/orbverse_adblock/core/adblock_types.h"

class GURL;

namespace content {
class BrowserContext;
}

// Per-site ad blocker settings (docs/ADBLOCK-PLAN.md 4.3, 4.5). The site
// on/off switch itself is the shared Protections setting
// (chrome/browser/orbverse/protections); this file holds the per-site mode.
// UI thread only.
namespace orbverse_adblock {

SiteMode GetSiteMode(content::BrowserContext* context, const GURL& top_url);
void SetSiteMode(content::BrowserContext* context,
                 const GURL& top_url,
                 SiteMode mode);

// Mode to use for requests on a page: the site override, else the global
// mode; YouTube is always Aggressive (docs/ADBLOCK-PLAN.md 3.5).
bool UseAggressive(content::BrowserContext* context,
                   const GURL& top_url,
                   Mode global_mode);

// Whether the blocker runs for this browser context at all (it is off in
// private windows only if the user turned "Block in private windows" off).
bool IsActiveForContext(content::BrowserContext* context);

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_SITE_SETTINGS_H_
