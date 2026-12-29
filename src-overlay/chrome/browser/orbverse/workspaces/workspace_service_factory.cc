// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/workspaces/workspace_service_factory.h"

#include <memory>

#include "chrome/browser/orbverse/workspaces/workspace_prefs.h"
#include "chrome/browser/orbverse/workspaces/workspace_service.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_selections.h"

namespace orbverse::workspaces {

// static
WorkspaceService* WorkspaceServiceFactory::GetForProfile(Profile* profile) {
  return static_cast<WorkspaceService*>(
      GetInstance()->GetServiceForBrowserContext(profile, /*create=*/true));
}

// static
WorkspaceServiceFactory* WorkspaceServiceFactory::GetInstance() {
  static base::NoDestructor<WorkspaceServiceFactory> instance;
  return instance.get();
}

WorkspaceServiceFactory::WorkspaceServiceFactory()
    : ProfileKeyedServiceFactory("OrbverseWorkspaceService",
                                 ProfileSelections::BuildForRegularProfile()) {}

WorkspaceServiceFactory::~WorkspaceServiceFactory() = default;

std::unique_ptr<KeyedService>
WorkspaceServiceFactory::BuildServiceInstanceForBrowserContext(
    content::BrowserContext* context) const {
  Profile* profile = Profile::FromBrowserContext(context);
  if (profile->IsGuestSession() || profile->IsSystemProfile()) {
    return nullptr;
  }
  return std::make_unique<WorkspaceService>(profile->GetPrefs(),
                                            profile->GetPath());
}

// Created with the profile so the store is read before the first window
// needs it.
bool WorkspaceServiceFactory::ServiceIsCreatedWithBrowserContext() const {
  return true;
}

void WorkspaceServiceFactory::RegisterProfilePrefs(
    user_prefs::PrefRegistrySyncable* registry) {
  prefs::RegisterProfilePrefs(registry);
}

}  // namespace orbverse::workspaces
