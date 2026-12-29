// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/media/widevine_component_manager.h"

#include <string>

#include "base/check.h"
#include "base/functional/bind.h"
#include "base/functional/callback_helpers.h"
#include "base/version.h"
#include "chrome/browser/orbverse/media/widevine_prefs.h"
#include "components/component_updater/component_installer.h"
#include "components/component_updater/component_updater_service.h"
#include "components/prefs/pref_service.h"
#include "components/update_client/orbverse_update_allowlist.h"
#include "third_party/widevine/cdm/buildflags.h"

#if BUILDFLAG(ENABLE_WIDEVINE_CDM_COMPONENT)
#include "chrome/browser/component_updater/widevine_cdm_component_installer.h"  // nogncheck
#endif

namespace orbverse::media {

namespace {

std::string WidevineAppId() {
  return std::string(update_client::kOrbverseWidevineCdmAppId);
}

}  // namespace

WidevineComponentManager::WidevineComponentManager(
    component_updater::ComponentUpdateService* cus,
    PrefService* local_state)
    : cus_(cus), local_state_(local_state) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  CHECK(cus_);
  CHECK(local_state_);
  registrar_.Init(local_state_);
  registrar_.Add(
      kWidevineEnabledPref,
      base::BindRepeating(&WidevineComponentManager::OnPrefChanged,
                          base::Unretained(this)));
  OnPrefChanged();
}

WidevineComponentManager::~WidevineComponentManager() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
}

void WidevineComponentManager::OnPrefChanged() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (IsWidevineEnabled(local_state_)) {
    if (registration_requested_) {
      return;
    }
    registration_requested_ = true;
#if BUILDFLAG(ENABLE_WIDEVINE_CDM_COMPONENT)
    component_updater::RegisterWidevineCdmComponent(
        cus_, base::BindOnce(&WidevineComponentManager::OnRegistered,
                             weak_factory_.GetWeakPtr()));
#endif
    return;
  }

  if (!registration_requested_) {
    return;
  }
  registration_requested_ = false;
  // Returns false if the registration has not finished yet; OnRegistered()
  // then unregisters.
  cus_->UnregisterComponent(WidevineAppId());
}

void WidevineComponentManager::OnRegistered() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  const std::string app_id = WidevineAppId();
  if (!IsWidevineEnabled(local_state_)) {
    // Turned off while the registration was in flight.
    cus_->UnregisterComponent(app_id);
    return;
  }

  // Nothing installed yet (first start, or turned back on): fetch now with
  // foreground priority instead of waiting for the first scheduled check.
  // MaybeThrottle() starts an on-demand update unless one ran in the last
  // OnDemandDelay() (30 minutes), so toggling the setting cannot flood the
  // server.
  const base::Version null_version(component_updater::kNullVersion);
  for (const component_updater::ComponentInfo& info : cus_->GetComponents()) {
    if (info.id != app_id) {
      continue;
    }
    if (!info.version.IsValid() || info.version == null_version) {
      cus_->MaybeThrottle(app_id, base::DoNothing());
    }
    return;
  }
}

}  // namespace orbverse::media
