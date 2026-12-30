// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/tab_archive/tab_archive_service_factory.h"

#include <memory>

#include "chrome/browser/history/history_service_factory.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_prefs.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_service.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_selections.h"
#include "components/keyed_service/core/service_access_type.h"

namespace orbverse::tab_archive {

// static
TabArchiveService* TabArchiveServiceFactory::GetForProfile(Profile* profile) {
  return static_cast<TabArchiveService*>(
      GetInstance()->GetServiceForBrowserContext(profile, /*create=*/true));
}

// static
TabArchiveServiceFactory* TabArchiveServiceFactory::GetInstance() {
  static base::NoDestructor<TabArchiveServiceFactory> instance;
  return instance.get();
}

TabArchiveServiceFactory::TabArchiveServiceFactory()
    : ProfileKeyedServiceFactory("OrbverseTabArchiveService",
                                 ProfileSelections::BuildForRegularProfile()) {
  // Observes history deletions ("Delete browsing data > Browsing history").
  DependsOn(HistoryServiceFactory::GetInstance());
}

TabArchiveServiceFactory::~TabArchiveServiceFactory() = default;

std::unique_ptr<KeyedService>
TabArchiveServiceFactory::BuildServiceInstanceForBrowserContext(
    content::BrowserContext* context) const {
  Profile* profile = Profile::FromBrowserContext(context);
  if (profile->IsGuestSession() || profile->IsSystemProfile() ||
      profile->IsOffTheRecord()) {
    return nullptr;
  }
  return std::make_unique<TabArchiveService>(
      profile->GetPath(),
      HistoryServiceFactory::GetForProfile(profile,
                                           ServiceAccessType::EXPLICIT_ACCESS));
}

void TabArchiveServiceFactory::RegisterProfilePrefs(
    user_prefs::PrefRegistrySyncable* registry) {
  prefs::RegisterProfilePrefs(registry);
}

}  // namespace orbverse::tab_archive
