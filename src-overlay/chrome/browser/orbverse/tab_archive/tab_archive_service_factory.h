// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_SERVICE_FACTORY_H_
#define CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_SERVICE_FACTORY_H_

#include <memory>

#include "base/no_destructor.h"
#include "chrome/browser/profiles/profile_keyed_service_factory.h"

class Profile;

namespace orbverse::tab_archive {

class TabArchiveService;

// One TabArchiveService per regular profile. Private (Incognito) windows,
// Guest and system profiles get none: their tabs are never archived
// (docs/TAB-ARCHIVE.md "Rules").
class TabArchiveServiceFactory : public ProfileKeyedServiceFactory {
 public:
  static TabArchiveService* GetForProfile(Profile* profile);
  static TabArchiveServiceFactory* GetInstance();

  TabArchiveServiceFactory(const TabArchiveServiceFactory&) = delete;
  TabArchiveServiceFactory& operator=(const TabArchiveServiceFactory&) =
      delete;

 private:
  friend base::NoDestructor<TabArchiveServiceFactory>;

  TabArchiveServiceFactory();
  ~TabArchiveServiceFactory() override;

  // BrowserContextKeyedServiceFactory:
  std::unique_ptr<KeyedService> BuildServiceInstanceForBrowserContext(
      content::BrowserContext* context) const override;
  void RegisterProfilePrefs(
      user_prefs::PrefRegistrySyncable* registry) override;
};

}  // namespace orbverse::tab_archive

#endif  // CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_SERVICE_FACTORY_H_
