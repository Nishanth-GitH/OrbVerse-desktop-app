// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/orbverse/adblock/adblock_site_settings.h"

#include <map>
#include <memory>
#include <string>

#include "base/supports_user_data.h"
#include "base/values.h"
#include "chrome/browser/orbverse/adblock/adblock_service.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "chrome/browser/profiles/profile.h"
#include "components/orbverse_adblock/core/pref_names.h"
#include "components/prefs/pref_service.h"
#include "components/prefs/scoped_user_pref_update.h"
#include "url/gurl.h"

namespace orbverse_adblock {

namespace {

constexpr char kModeKey[] = "mode";

class PrivateSiteModes : public base::SupportsUserData::Data {
 public:
  static PrivateSiteModes* Get(content::BrowserContext* context) {
    auto* data = static_cast<PrivateSiteModes*>(context->GetUserData(kKey));
    if (!data) {
      auto owned = std::make_unique<PrivateSiteModes>();
      data = owned.get();
      context->SetUserData(kKey, std::move(owned));
    }
    return data;
  }
  std::map<std::string, SiteMode>& modes() { return modes_; }

 private:
  static constexpr char kKey[] = "orbverse_adblock_private_site_modes";
  std::map<std::string, SiteMode> modes_;
};

SiteMode FromInt(int value) {
  switch (value) {
    case static_cast<int>(SiteMode::kStandard):
      return SiteMode::kStandard;
    case static_cast<int>(SiteMode::kAggressive):
      return SiteMode::kAggressive;
    default:
      return SiteMode::kDefault;
  }
}

}  // namespace

SiteMode GetSiteMode(content::BrowserContext* context, const GURL& top_url) {
  const std::string site = orbverse::protections::GetSiteKey(top_url);
  if (site.empty() || !context) {
    return SiteMode::kDefault;
  }
  Profile* profile = Profile::FromBrowserContext(context);
  if (profile->IsOffTheRecord()) {
    auto& modes = PrivateSiteModes::Get(context)->modes();
    auto it = modes.find(site);
    if (it != modes.end()) {
      return it->second;
    }
  }
  const base::DictValue* entry =
      profile->GetOriginalProfile()->GetPrefs()->GetDict(prefs::kSites).FindDict(
          site);
  return entry ? FromInt(entry->FindInt(kModeKey).value_or(-1))
               : SiteMode::kDefault;
}

void SetSiteMode(content::BrowserContext* context,
                 const GURL& top_url,
                 SiteMode mode) {
  const std::string site = orbverse::protections::GetSiteKey(top_url);
  if (site.empty()) {
    return;
  }
  Profile* profile = Profile::FromBrowserContext(context);
  if (profile->IsOffTheRecord()) {
    PrivateSiteModes::Get(context)->modes()[site] = mode;
    return;
  }
  ScopedDictPrefUpdate update(profile->GetPrefs(), prefs::kSites);
  if (mode == SiteMode::kDefault) {
    if (base::DictValue* entry = update->FindDict(site)) {
      entry->Remove(kModeKey);
      if (entry->empty()) {
        update->Remove(site);
      }
    }
    return;
  }
  update->EnsureDict(site)->Set(kModeKey, static_cast<int>(mode));
}

bool UseAggressive(content::BrowserContext* context,
                   const GURL& top_url,
                   Mode global_mode) {
  if (top_url.SchemeIsHTTPOrHTTPS() && top_url.DomainIs("youtube.com")) {
    return true;
  }
  switch (GetSiteMode(context, top_url)) {
    case SiteMode::kStandard:
      return false;
    case SiteMode::kAggressive:
      return true;
    case SiteMode::kDefault:
      break;
  }
  return global_mode == Mode::kAggressive;
}

bool IsActiveForContext(content::BrowserContext* context) {
  AdblockService* service = AdblockService::Get();
  if (!service || !context) {
    return false;
  }
  Profile* profile = Profile::FromBrowserContext(context);
  return profile->IsOffTheRecord() ? service->IsEnabledInPrivate()
                                   : service->IsEnabled();
}

}  // namespace orbverse_adblock
