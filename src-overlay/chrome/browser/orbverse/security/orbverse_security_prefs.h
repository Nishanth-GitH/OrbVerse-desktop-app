// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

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

// Profile, int, default 1. Fingerprinting protection ("farbling",
// docs/SECURITY-SPEED-PLAN.md section 7): 0 off, 1 Standard, 2 Strict. Sent
// to renderers by RendererUpdater; per-site off switch through
// orbverse_protections (Feature::kFingerprinting).
inline constexpr char kFingerprintingLevel[] =
    "orbverse.security.fingerprinting_level";
inline constexpr int kFingerprintingLevelOff = 0;
inline constexpr int kFingerprintingLevelStandard = 1;
inline constexpr int kFingerprintingLevelStrict = 2;

// Profile, bool, default false. Enhanced security "Strict" (section 9): on
// sites the user isn't familiar with, run JavaScript without any JIT
// (--jitless, WebAssembly through the DrumBrake interpreter); Windows then
// adds Arbitrary Code Guard and CET to that renderer. Only applies while
// Chromium's "JavaScript optimisation blocked on unfamiliar sites"
// (prefs::kJavascriptOptimizerBlockedForUnfamiliarSites = "Balanced") is on.
inline constexpr char kEnhancedSecurityStrict[] =
    "orbverse.security.enhanced_security_strict";

// Profile, bool, default true. "Warn about dangerous sites": block pages on
// the phishing / malware lists (delivered by the ad blocker's list catalog)
// with the Orbverse warning page. Per-site exception through
// orbverse_protections (Feature::kSafetyLists, "Proceed anyway").
inline constexpr char kSafetyListsEnabled[] =
    "orbverse.security.safety_lists_enabled";

// Profile, bool, default true. Allow "Check passwords" in Password Checkup
// to look up breached passwords with Have I Been Pwned (k-anonymity: only
// the first 5 hex digits of the SHA-1 leave the device).
inline constexpr char kBreachCheckEnabled[] =
    "orbverse.security.breach_check_enabled";

// Profile, bools, default false. Delete data when Orbverse closes (A4):
// cookies and other site data; browsing and download history; cached images
// and files. Applied through Chromium's clear-on-exit mechanism
// (ChromeBrowsingDataLifetimeManager), like the ClearBrowsingDataOnExitList
// policy.
inline constexpr char kClearOnExitCookies[] =
    "orbverse.security.clear_on_exit.cookies";
inline constexpr char kClearOnExitHistory[] =
    "orbverse.security.clear_on_exit.history";
inline constexpr char kClearOnExitCache[] =
    "orbverse.security.clear_on_exit.cache";

// Profile, list of strings, default empty. "Forget this site when I close
// it" (A19): site keys (orbverse::protections::GetSiteKey(): eTLD+1, or the
// host for IP addresses and intranet names) whose cookies, storage and cache
// are deleted when their last tab closes (forget_on_close/).
inline constexpr char kForgetOnCloseSites[] =
    "orbverse.security.forget_on_close_sites";

// Local state, time. When the build-age warning was last shown (so it is shown
// at most once per day).
inline constexpr char kBuildAgeWarningLastShown[] =
    "orbverse.security.build_age_warning_last_shown";

}  // namespace orbverse::security::prefs

#endif  // CHROME_BROWSER_ORBVERSE_SECURITY_ORBVERSE_SECURITY_PREFS_H_
