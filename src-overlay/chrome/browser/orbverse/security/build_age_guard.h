// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SECURITY_BUILD_AGE_GUARD_H_
#define CHROME_BROWSER_ORBVERSE_SECURITY_BUILD_AGE_GUARD_H_

#include "base/time/time.h"

namespace orbverse::security {

// Build-age guard (docs/SECURITY-SPEED-PLAN.md C7, A1). ungoogled-chromium has
// no component updater, so everything Chromium refreshes through it (CRLSet,
// CT log list, root store, HSTS preload...) is frozen at build time, and HSTS
// preload + static pins switch themselves off 70 days after the build date
// (net::TransportSecurityState::IsBuildTimely()). Orbverse's release cadence
// is a security property; this nags the user when an update is overdue.

// After this age, show "Update Orbverse" (at most once a day).
inline constexpr base::TimeDelta kBuildAgeWarnAfter = base::Days(45);
// After this age, say that some protections have switched off.
inline constexpr base::TimeDelta kBuildAgeStaleAfter = base::Days(70);

// Where "Get update" goes. Orbverse ships through the Microsoft Store; this
// opens the Store's "Downloads and updates" page. Change here if the
// distribution changes.
inline constexpr char kBuildAgeUpdateUrl[] =
    "ms-windows-store://downloadsandupdates";

// Starts the guard. Call once on the UI thread after the browser has started
// (ChromeBrowserMainParts::PostBrowserStart). The first check runs a minute
// later, then once a day.
void StartBuildAgeGuard();

}  // namespace orbverse::security

#endif  // CHROME_BROWSER_ORBVERSE_SECURITY_BUILD_AGE_GUARD_H_
