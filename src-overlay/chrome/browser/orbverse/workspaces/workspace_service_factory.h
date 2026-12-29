// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_SERVICE_FACTORY_H_
#define CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_SERVICE_FACTORY_H_

#include "base/no_destructor.h"
#include "chrome/browser/profiles/profile_keyed_service_factory.h"

class Profile;

namespace orbverse::workspaces {

class WorkspaceService;

// One WorkspaceService per regular profile. Private (Incognito), Guest and
// system profiles get none (plan 10.5).
class WorkspaceServiceFactory : public ProfileKeyedServiceFactory {
 public:
  static WorkspaceService* GetForProfile(Profile* profile);
  static WorkspaceServiceFactory* GetInstance();

  WorkspaceServiceFactory(const WorkspaceServiceFactory&) = delete;
  WorkspaceServiceFactory& operator=(const WorkspaceServiceFactory&) = delete;

 private:
  friend base::NoDestructor<WorkspaceServiceFactory>;

  WorkspaceServiceFactory();
  ~WorkspaceServiceFactory() override;

  // BrowserContextKeyedServiceFactory:
  std::unique_ptr<KeyedService> BuildServiceInstanceForBrowserContext(
      content::BrowserContext* context) const override;
  bool ServiceIsCreatedWithBrowserContext() const override;
  void RegisterProfilePrefs(
      user_prefs::PrefRegistrySyncable* registry) override;
};

}  // namespace orbverse::workspaces

#endif  // CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_SERVICE_FACTORY_H_
