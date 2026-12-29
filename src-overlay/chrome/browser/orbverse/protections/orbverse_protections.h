// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_PROTECTIONS_ORBVERSE_PROTECTIONS_H_
#define CHROME_BROWSER_ORBVERSE_PROTECTIONS_ORBVERSE_PROTECTIONS_H_

#include <optional>
#include <string>
#include <vector>

class GURL;
class PrefService;

namespace content {
class BrowserContext;
class WebContents;
}  // namespace content

namespace user_prefs {
class PrefRegistrySyncable;
}

// The ONE per-site "Protections for this site" setting, shared by every
// Orbverse protection (docs/SECURITY-SPEED-PLAN.md §4.3, docs/ADBLOCK-PLAN.md;
// open item O1). Owned by the security work; the adblock engine, tracking-
// parameter stripping, fingerprinting protection and the safety (phishing /
// malware) lists all read it through this API instead of defining their own.
//
// Model
//   * A site is the registrable domain (eTLD+1) of the TOP-LEVEL page, e.g.
//     "news.example.co.uk" -> "example.co.uk"; IP addresses, "localhost" and
//     other hosts without a registrable domain use the host itself. Always pass
//     the top-level (main frame) URL, also for subresources and iframes.
//   * Every site starts with every protection ON. The user can turn off
//     everything for a site (the master switch in the lock-icon bubble) or a
//     single feature. A feature is on for a site only if the master switch AND
//     the feature are on.
//   * Exception: Feature::kSafetyLists (phishing/malware lists) ignores the
//     OTHER features' switches: only the master switch or its own switch
//     ("Proceed anyway" on the Orbverse warning page) turns it off, so
//     turning off "Ads and trackers" never disables phishing protection.
//   * Only http(s) sites have settings; other schemes always report ON.
//
// Storage: profile pref kSitesPref (dictionary site -> {feature key: bool}).
// Private (off-the-record) profiles read the regular profile's choices and
// keep their own changes in memory only, like content settings. Consumers that
// cache must observe kSitesPref with a PrefChangeRegistrar on the profile's
// PrefService (user_prefs::UserPrefs::Get(context)).
//
// Threading: UI thread only (it reads prefs). Pass the boolean to other
// threads/processes yourself (e.g. with the navigation or renderer prefs).
namespace orbverse::protections {

// Per-site features. Stable string keys (stored in prefs; never renumber).
enum class Feature {
  kAll,                  // "all": master switch "Protections for this site".
  kAdsAndTrackers,       // "ads": adblock engine (ADBLOCK-PLAN).
  kFingerprinting,       // "fp": fingerprinting protection (farbling).
  kStripTrackingParams,  // "strip": remove fbclid/gclid/... from links.
  kSafetyLists,          // "safety": phishing/malware lists (master only).
};

// Profile pref: dictionary { "<site>": { "all": false, "ads": false, ... } }.
// Missing site or missing key = ON.
inline constexpr char kSitesPref[] = "orbverse.protections.sites";

// Registers kSitesPref. Called from orbverse::security::RegisterProfilePrefs.
void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry);

// The settings key ("site") for `url`; empty if `url` can't have settings
// (not http/https, or invalid).
std::string GetSiteKey(const GURL& url);

// The stable pref key of `feature` ("all", "ads", "fp", "strip", "safety").
const char* GetFeatureKey(Feature feature);

// True if `feature` is on for the top-level page `top_level_url`.
bool IsEnabled(content::BrowserContext* context,
               const GURL& top_level_url,
               Feature feature = Feature::kAll);
bool IsEnabled(const PrefService& prefs,
               const GURL& top_level_url,
               Feature feature = Feature::kAll);

// Turns `feature` (or the master switch, Feature::kAll) on or off for the site
// of `top_level_url`. Turning a feature back on removes the stored value, and a
// site with nothing stored left is removed. No-op for URLs without a site key.
void SetEnabled(content::BrowserContext* context,
                const GURL& top_level_url,
                bool enabled,
                Feature feature = Feature::kAll);
void SetEnabled(PrefService& prefs,
                const GURL& top_level_url,
                bool enabled,
                Feature feature = Feature::kAll);

// Forgets every choice for the site of `top_level_url` (back to all ON).
void ResetSite(content::BrowserContext* context, const GURL& top_level_url);

// Flips "Protections for this site" (Feature::kAll) for the page shown in
// `web_contents` and reloads it, like the switch in the lock-icon bubble.
// Used by the Alt+Shift+S shortcut (IDC_ORB_TOGGLE_SITE_PROTECTIONS, patch
// orbverse/security/0026). No-op for non-http(s) pages. Returns the new
// state, or nullopt when nothing changed.
std::optional<bool> ToggleForWebContents(content::WebContents* web_contents);

// Sites with at least one protection turned off (for Settings).
std::vector<std::string> GetSitesWithExceptions(const PrefService& prefs);

// Sites (keys as returned by GetSiteKey()) where `feature` is off, i.e.
// IsEnabled() is false for any page of the site. Sorted. Used to send
// per-site exceptions to renderers (fingerprinting protection).
std::vector<std::string> GetSitesWithFeatureOff(const PrefService& prefs,
                                                Feature feature);

}  // namespace orbverse::protections

#endif  // CHROME_BROWSER_ORBVERSE_PROTECTIONS_ORBVERSE_PROTECTIONS_H_
