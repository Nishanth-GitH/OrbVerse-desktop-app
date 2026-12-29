// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/protections/orbverse_protections.h"

#include <algorithm>
#include <optional>
#include <string_view>

#include "base/values.h"
#include "components/pref_registry/pref_registry_syncable.h"
#include "components/prefs/pref_service.h"
#include "components/prefs/scoped_user_pref_update.h"
#include "components/user_prefs/user_prefs.h"
#include "content/public/browser/browser_context.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/reload_type.h"
#include "content/public/browser/web_contents.h"
#include "net/base/registry_controlled_domains/registry_controlled_domain.h"
#include "url/gurl.h"
#include "url/url_constants.h"

namespace orbverse::protections {

namespace {

PrefService* GetPrefs(content::BrowserContext* context) {
  return context ? user_prefs::UserPrefs::Get(context) : nullptr;
}

// Value stored for `feature` of the site of `url`, if any.
std::optional<bool> GetStored(const PrefService& prefs,
                              std::string_view site,
                              Feature feature) {
  const base::DictValue& sites = prefs.GetDict(kSitesPref);
  const base::DictValue* site_dict = sites.FindDict(site);
  if (!site_dict) {
    return std::nullopt;
  }
  return site_dict->FindBool(GetFeatureKey(feature));
}

}  // namespace

void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry) {
  // Not syncable: Orbverse has no accounts, and choices are per device.
  registry->RegisterDictionaryPref(kSitesPref);
}

std::string GetSiteKey(const GURL& url) {
  if (!url.is_valid() || !url.SchemeIsHTTPOrHTTPS() || url.host().empty()) {
    return std::string();
  }
  std::string site = net::registry_controlled_domains::GetDomainAndRegistry(
      url, net::registry_controlled_domains::INCLUDE_PRIVATE_REGISTRIES);
  if (site.empty()) {
    // IP address, "localhost", intranet names: use the host itself.
    site = std::string(url.host());
  }
  return site;
}

const char* GetFeatureKey(Feature feature) {
  switch (feature) {
    case Feature::kAll:
      return "all";
    case Feature::kAdsAndTrackers:
      return "ads";
    case Feature::kFingerprinting:
      return "fp";
    case Feature::kStripTrackingParams:
      return "strip";
    case Feature::kSafetyLists:
      return "safety";
  }
  return "all";
}

bool IsEnabled(content::BrowserContext* context,
               const GURL& top_level_url,
               Feature feature) {
  PrefService* prefs = GetPrefs(context);
  return prefs ? IsEnabled(*prefs, top_level_url, feature) : true;
}

bool IsEnabled(const PrefService& prefs,
               const GURL& top_level_url,
               Feature feature) {
  const std::string site = GetSiteKey(top_level_url);
  if (site.empty()) {
    return true;
  }
  if (!GetStored(prefs, site, Feature::kAll).value_or(true)) {
    return false;
  }
  if (feature == Feature::kAll) {
    return true;
  }
  // kSafetyLists only reads its own key (and the master switch above), never
  // another feature's: allowing ads on a site keeps phishing protection on.
  return GetStored(prefs, site, feature).value_or(true);
}

void SetEnabled(content::BrowserContext* context,
                const GURL& top_level_url,
                bool enabled,
                Feature feature) {
  if (PrefService* prefs = GetPrefs(context)) {
    SetEnabled(*prefs, top_level_url, enabled, feature);
  }
}

void SetEnabled(PrefService& prefs,
                const GURL& top_level_url,
                bool enabled,
                Feature feature) {
  const std::string site = GetSiteKey(top_level_url);
  if (site.empty()) {
    return;
  }
  ScopedDictPrefUpdate update(&prefs, kSitesPref);
  base::DictValue* site_dict = update->EnsureDict(site);
  if (enabled) {
    site_dict->Remove(GetFeatureKey(feature));
  } else {
    site_dict->Set(GetFeatureKey(feature), false);
  }
  if (site_dict->empty()) {
    update->Remove(site);
  }
}

void ResetSite(content::BrowserContext* context, const GURL& top_level_url) {
  PrefService* prefs = GetPrefs(context);
  const std::string site = GetSiteKey(top_level_url);
  if (!prefs || site.empty()) {
    return;
  }
  ScopedDictPrefUpdate update(prefs, kSitesPref);
  update->Remove(site);
}

std::vector<std::string> GetSitesWithExceptions(const PrefService& prefs) {
  std::vector<std::string> sites;
  for (const auto [site, value] : prefs.GetDict(kSitesPref)) {
    if (value.is_dict() && !value.GetDict().empty()) {
      sites.push_back(site);
    }
  }
  return sites;
}

std::vector<std::string> GetSitesWithFeatureOff(const PrefService& prefs,
                                                Feature feature) {
  std::vector<std::string> sites;
  for (const auto [site, value] : prefs.GetDict(kSitesPref)) {
    if (!value.is_dict()) {
      continue;
    }
    const base::DictValue& site_dict = value.GetDict();
    const bool all_off =
        !site_dict.FindBool(GetFeatureKey(Feature::kAll)).value_or(true);
    const bool feature_off =
        feature != Feature::kAll &&
        !site_dict.FindBool(GetFeatureKey(feature)).value_or(true);
    if (all_off || feature_off) {
      sites.push_back(site);
    }
  }
  // DictValue iterates in key order already; keep the promise explicit.
  std::sort(sites.begin(), sites.end());
  return sites;
}

std::optional<bool> ToggleForWebContents(content::WebContents* web_contents) {
  if (!web_contents) {
    return std::nullopt;
  }
  const GURL& url = web_contents->GetLastCommittedURL();
  if (GetSiteKey(url).empty()) {
    return std::nullopt;
  }
  content::BrowserContext* context = web_contents->GetBrowserContext();
  const bool enabled = !IsEnabled(context, url, Feature::kAll);
  SetEnabled(context, url, enabled, Feature::kAll);
  // Protections apply when the page loads (ad blocker, link cleaning,
  // fingerprinting), so reload to apply the new choice.
  web_contents->GetController().Reload(content::ReloadType::NORMAL,
                                       /*check_for_repost=*/true);
  return enabled;
}

}  // namespace orbverse::protections
