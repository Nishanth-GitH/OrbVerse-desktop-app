// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_MEDIA_WIDEVINE_COMPONENT_MANAGER_H_
#define CHROME_BROWSER_ORBVERSE_MEDIA_WIDEVINE_COMPONENT_MANAGER_H_

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/sequence_checker.h"
#include "components/prefs/pref_change_registrar.h"

class PrefService;

namespace component_updater {
class ComponentUpdateService;
}

namespace orbverse::media {

// Registers the Widevine CDM component with the component updater while
// kWidevineEnabledPref (Local State) is true, and follows later changes:
//  * on: register; if no CDM is installed yet, fetch it at once (so the
//    first protected video works seconds after the first start, not after
//    the updater's normal start-up delay);
//  * off: unregister: no further requests to Google, and the component
//    installer deletes the downloaded CDM. A CDM already loaded stays in use
//    until Orbverse restarts (Chromium cannot unregister a loaded CDM).
// Replaces the RegisterWidevineCdmComponent() call that upstream makes in
// RegisterComponentsForUpdate() (patches/orbverse/media/0001). Owned by
// WidevineMainExtraParts; lives on the UI thread from PostBrowserStart() to
// PostMainMessageLoopRun(), so its pref observer is gone before Local State
// is destroyed.
class WidevineComponentManager {
 public:
  WidevineComponentManager(component_updater::ComponentUpdateService* cus,
                           PrefService* local_state);
  WidevineComponentManager(const WidevineComponentManager&) = delete;
  WidevineComponentManager& operator=(const WidevineComponentManager&) =
      delete;
  ~WidevineComponentManager();

 private:
  void OnPrefChanged();
  void OnRegistered();

  SEQUENCE_CHECKER(sequence_checker_);
  const raw_ptr<component_updater::ComponentUpdateService> cus_;
  const raw_ptr<PrefService> local_state_;
  PrefChangeRegistrar registrar_;
  // True from the registration request until the user turns Widevine off.
  bool registration_requested_ = false;
  base::WeakPtrFactory<WidevineComponentManager> weak_factory_{this};
};

}  // namespace orbverse::media

#endif  // CHROME_BROWSER_ORBVERSE_MEDIA_WIDEVINE_COMPONENT_MANAGER_H_
