// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SECURITY_ORBVERSE_SECURITY_PREFS_H_
#define CHROME_BROWSER_ORBVERSE_SECURITY_ORBVERSE_SECURITY_PREFS_H_

// Names of Orbverse security and privacy prefs. Header-only so any target can
// read them without a new GN dependency. Registered in
// orbverse_pref_defaults.cc (RegisterProfilePrefs / RegisterLocalStatePrefs).
// See docs/SECURITY-SPEED-PLAN.md.

namespace orbverse::security::prefs {

// Profile, bool, default true. Settings > Downloads > "Warn about dangerous
// files". When false, offline file-type warnings are suppressed (unless the
// DownloadRestrictions policy is set). Mark-of-the-Web is written either way.
inline constexpr char kDangerousDownloadWarnings[] =
    "orbverse.security.dangerous_download_warnings";

// Profile, bool, default true. Strip known cross-site tracking parameters
// (fbclid, gclid, msclkid...) from top-level navigations. Per-site opt-out
// through orbverse_protections (Feature::kStripTrackingParams).
inline constexpr char kStripTrackingParams[] =
    "orbverse.security.strip_tracking_params";

// Profile, bool, default false. Also strip utm_* parameters (Strict).
inline constexpr char kStripUtmParams[] =
    "orbverse.security.strip_utm_params";

// Local state, time. When the build-age warning was last shown (so it is shown
// at most once per day).
inline constexpr char kBuildAgeWarningLastShown[] =
    "orbverse.security.build_age_warning_last_shown";

}  // namespace orbverse::security::prefs

#endif  // CHROME_BROWSER_ORBVERSE_SECURITY_ORBVERSE_SECURITY_PREFS_H_
