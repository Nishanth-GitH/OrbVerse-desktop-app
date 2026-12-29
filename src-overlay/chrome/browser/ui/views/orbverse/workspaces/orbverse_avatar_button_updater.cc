// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/views/orbverse/workspaces/orbverse_app_menu_section.h"

#include <string>

#include "base/command_line.h"
#include "base/files/file_path.h"
#include "base/functional/bind.h"
#include "base/location.h"
#include "base/memory/raw_ptr.h"
#include "base/no_destructor.h"
#include "base/scoped_observation.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_attributes_storage.h"
#include "chrome/browser/profiles/profile_attributes_storage_observer.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/profiles/profile_manager_observer.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface_iterator.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/profiles/avatar_toolbar_button.h"
#include "chrome/browser/ui/views/toolbar/avatar_toolbar_button_interface.h"
#include "chrome/browser/ui/views/toolbar/toolbar_view.h"

namespace orbverse::workspaces {

namespace {

// Profiles P04 (docs/WORKSPACES-PROFILES-PLAN.md 11.5): toolbar_view.cc
// (profiles/0004) hides the profile button of a regular window while there
// is one profile, when the toolbar is built. This keeps already open windows
// in step when a profile is added or removed later. Same rule as there:
// ungoogled's --show-avatar-button flag wins, Incognito and Guest windows
// are left alone.
class AvatarButtonUpdater : public ProfileAttributesStorageObserver {
 public:
  AvatarButtonUpdater() = default;
  AvatarButtonUpdater(const AvatarButtonUpdater&) = delete;
  AvatarButtonUpdater& operator=(const AvatarButtonUpdater&) = delete;

  void Start() {
    if (observation_.IsObserving()) {
      return;
    }
    // With the flag set, the toolbar already decided for good.
    if (base::CommandLine::ForCurrentProcess()->HasSwitch(
            "show-avatar-button")) {
      return;
    }
    ProfileManager* manager = g_browser_process->profile_manager();
    if (!manager) {
      return;
    }
    observation_.Observe(&manager->GetProfileAttributesStorage());
    manager_watcher_.Start(manager, this);
  }

  // ProfileAttributesStorageObserver:
  void OnProfileAdded(const base::FilePath& profile_path) override {
    PostUpdate();
  }
  void OnProfileWasRemoved(const base::FilePath& profile_path,
                           const std::u16string& profile_name) override {
    PostUpdate();
  }

 private:
  // Stops observing before the storage goes away with the profile manager.
  class ManagerWatcher : public ProfileManagerObserver {
   public:
    void Start(ProfileManager* manager, AvatarButtonUpdater* owner) {
      owner_ = owner;
      observation_.Observe(manager);
    }
    // ProfileManagerObserver:
    void OnProfileManagerDestroying() override {
      observation_.Reset();
      owner_->observation_.Reset();
    }

   private:
    raw_ptr<AvatarButtonUpdater> owner_ = nullptr;
    base::ScopedObservation<ProfileManager, ProfileManagerObserver>
        observation_{this};
  };

  void PostUpdate() {
    // After the storage finished its own change.
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(&AvatarButtonUpdater::UpdateAllWindows));
  }

  static void UpdateAllWindows() {
    ProfileManager* manager = g_browser_process->profile_manager();
    if (!manager) {
      return;
    }
    const bool several = manager->GetNumberOfProfiles() >= 2;
    for (BrowserWindowInterface* browser : GetAllBrowserWindowInterfaces()) {
      Profile* profile = browser->GetProfile();
      if (!profile || !profile->IsRegularProfile() ||
          browser->IsDeleteScheduled()) {
        continue;
      }
      BrowserView* browser_view = BrowserView::GetBrowserViewForBrowser(browser);
      ToolbarView* toolbar = browser_view ? browser_view->toolbar() : nullptr;
      AvatarToolbarButton* avatar =
          toolbar ? toolbar->avatar_toolbar_button() : nullptr;
      if (!avatar) {
        continue;
      }
      const bool show =
          several && AvatarToolbarButtonInterface::CanShowForProfile(profile);
      if (avatar->GetVisible() != show) {
        avatar->SetVisible(show);
      }
    }
  }

  base::ScopedObservation<ProfileAttributesStorage,
                          ProfileAttributesStorageObserver>
      observation_{this};
  ManagerWatcher manager_watcher_;
};

}  // namespace

void StartAvatarButtonUpdater() {
  static base::NoDestructor<AvatarButtonUpdater> updater;
  updater->Start();
}

}  // namespace orbverse::workspaces
