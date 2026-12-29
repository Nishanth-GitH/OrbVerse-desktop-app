// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_PROFILES_PROFILES_PAGE_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_PROFILES_PROFILES_PAGE_HANDLER_H_

#include <optional>
#include <string>
#include <vector>

#include "base/files/file_path.h"
#include "base/memory/raw_ptr.h"
#include "base/scoped_observation.h"
#include "chrome/browser/profiles/profile_attributes_storage.h"
#include "chrome/browser/profiles/profile_attributes_storage_observer.h"
#include "chrome/browser/ui/webui/orbverse/profiles/profiles.mojom.h"
#include "components/prefs/pref_change_registrar.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/pending_remote.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "mojo/public/cpp/bindings/remote.h"

class Profile;

namespace orbverse::profiles {

class ProfilesPageHandler : public mojom::PageHandler,
                            public ProfileAttributesStorageObserver {
 public:
  ProfilesPageHandler(mojo::PendingReceiver<mojom::PageHandler> receiver,
                      mojo::PendingRemote<mojom::Page> page,
                      Profile* profile);
  ProfilesPageHandler(const ProfilesPageHandler&) = delete;
  ProfilesPageHandler& operator=(const ProfilesPageHandler&) = delete;
  ~ProfilesPageHandler() override;

  // mojom::PageHandler:
  void GetProfiles(GetProfilesCallback callback) override;
  void OpenProfile(const std::string& path_key) override;
  void AddProfile() override;
  void RenameProfile(const std::string& path_key,
                     const std::string& name,
                     RenameProfileCallback callback) override;
  void DeleteProfile(const std::string& path_key) override;
  void GetShowPickerOnStartup(GetShowPickerOnStartupCallback callback) override;
  void SetShowPickerOnStartup(bool on) override;

  // ProfileAttributesStorageObserver:
  void OnProfileAdded(const base::FilePath& profile_path) override;
  void OnProfileWasRemoved(const base::FilePath& profile_path,
                           const std::u16string& profile_name) override;
  void OnProfileNameChanged(const base::FilePath& profile_path,
                            const std::u16string& old_profile_name) override;

 private:
  std::vector<mojom::ProfileSummaryPtr> BuildSummaries();
  std::optional<base::FilePath> PathForKey(const std::string& path_key);
  void NotifyProfiles();
  void NotifyPickerPref();

  mojo::Receiver<mojom::PageHandler> receiver_;
  mojo::Remote<mojom::Page> page_;
  raw_ptr<Profile> profile_;
  PrefChangeRegistrar local_state_registrar_;
  base::ScopedObservation<ProfileAttributesStorage,
                          ProfileAttributesStorageObserver>
      storage_observation_{this};
};

}  // namespace orbverse::profiles

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_PROFILES_PROFILES_PAGE_HANDLER_H_
