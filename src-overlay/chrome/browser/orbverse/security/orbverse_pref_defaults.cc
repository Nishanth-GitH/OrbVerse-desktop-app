// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/security/orbverse_pref_defaults.h"

#include <string_view>
#include <utility>

#include "base/logging.h"
#include "base/time/time.h"
#include "base/values.h"
#include "build/build_config.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "chrome/browser/orbverse/security/orbverse_security_prefs.h"
#include "chrome/common/pref_names.h"
#include "components/content_settings/core/common/pref_names.h"
#include "components/password_manager/core/common/password_manager_pref_names.h"
#include "components/pref_registry/pref_registry_syncable.h"
#include "components/prefs/pref_registry_simple.h"
#include "components/prefs/pref_store.h"
#include "components/universal_optout/prefs.h"
#include "third_party/blink/public/common/peerconnection/webrtc_ip_handling_policy.h"

namespace orbverse::security {

namespace {

// Like PrefRegistry::SetDefaultPrefValue(), but never crashes a release build
// if upstream renames or stops registering a pref: it logs and skips instead
// (SetDefaultPrefValue only DCHECKs, then dereferences).
void SetDefaultIfRegistered(PrefRegistry* registry,
                            std::string_view name,
                            base::Value value) {
  const base::Value* current = nullptr;
  if (!registry->defaults()->GetValue(name, &current) || !current) {
    LOG(ERROR) << "Orbverse: pref not registered, default not changed: "
               << name;
    return;
  }
  if (current->type() != value.type()) {
    LOG(ERROR) << "Orbverse: pref type changed, default not changed: " << name;
    return;
  }
  registry->SetDefaultPrefValue(name, std::move(value));
}

}  // namespace

void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry) {
  registry->RegisterBooleanPref(prefs::kDangerousDownloadWarnings, true);
  registry->RegisterBooleanPref(prefs::kStripTrackingParams, true);
  registry->RegisterBooleanPref(prefs::kStripUtmParams, false);
  registry->RegisterIntegerPref(prefs::kFingerprintingLevel,
                                prefs::kFingerprintingLevelStandard);
  registry->RegisterBooleanPref(prefs::kEnhancedSecurityStrict, false);
  registry->RegisterBooleanPref(prefs::kSafetyListsEnabled, true);
  registry->RegisterBooleanPref(prefs::kBreachCheckEnabled, true);
  registry->RegisterBooleanPref(prefs::kClearOnExitCookies, false);
  registry->RegisterBooleanPref(prefs::kClearOnExitHistory, false);
  registry->RegisterBooleanPref(prefs::kClearOnExitCache, false);
  registry->RegisterListPref(prefs::kForgetOnCloseSites);
  // The shared per-site "Protections for this site" setting.
  orbverse::protections::RegisterProfilePrefs(registry);
}

void RegisterLocalStatePrefs(PrefRegistrySimple* registry) {
  registry->RegisterTimePref(prefs::kBuildAgeWarningLastShown, base::Time());
}

// Orbverse safe defaults (docs/SECURITY-SPEED-PLAN.md §0, §13, SEC-D0). Each
// line: pref, Orbverse default, ungoogled/Chromium default it replaces.
void OverrideProfilePrefDefaults(user_prefs::PrefRegistrySyncable* registry) {
  // Passwords (C5): offer to save passwords. ungoogled: false. Stored with
  // OSCrypt (DPAPI on Windows). Auto sign-in stays off (ungoogled default).
  SetDefaultIfRegistered(registry,
                         password_manager::prefs::kCredentialsEnableService,
                         base::Value(true));

#if BUILDFLAG(IS_WIN) || BUILDFLAG(IS_MAC)
  // Passwords (§13.2, owner decision O4, plan recommendation): ask for
  // Windows Hello (or the device PIN) before filling a saved password.
  // Chromium only applies it when the device can authenticate.
  SetDefaultIfRegistered(
      registry, password_manager::prefs::kBiometricAuthenticationBeforeFilling,
      base::Value(true));
#endif

  // WebRTC (C6): hide local addresses and non-default interfaces but keep
  // UDP, so calls (Meet, Teams, Discord, WhatsApp Web) work without a proxy.
  // ungoogled: disable_non_proxied_udp. Chromium: default.
  SetDefaultIfRegistered(
      registry, ::prefs::kWebRTCIPHandlingPolicy,
      base::Value(blink::kWebRTCIPHandlingDefaultPublicInterfaceOnly));

  // Notifications (§10): quiet permission prompt (bell chip in the address
  // bar instead of a bubble). CPSS (Google's prediction service) is
  // unreachable in this build and can't be on together with the quiet UI.
  SetDefaultIfRegistered(registry, ::prefs::kEnableQuietNotificationPermissionUi,
                         base::Value(true));
  SetDefaultIfRegistered(registry, ::prefs::kEnableNotificationCPSS,
                         base::Value(false));
  SetDefaultIfRegistered(registry, ::prefs::kEnableGeolocationCPSS,
                         base::Value(false));

  // Downloads (C3, D3): don't ask where to save each file. ungoogled: true,
  // which also counted as user approval and suppressed every danger warning.
  SetDefaultIfRegistered(registry, ::prefs::kPromptForDownload,
                         base::Value(false));

  // Global Privacy Control (A3): send `Sec-GPC: 1` and expose
  // navigator.globalPrivacyControl = true. Chromium 159 implements both and
  // reads this profile setting (Settings > Privacy and security, and the
  // Chromium row on the Third-party cookies page); Orbverse turns the setting
  // on by default (patch orbverse/security/0021 enables the feature flags).
  // Chromium: false. A one-header, no-request-cost signal.
  SetDefaultIfRegistered(registry,
                         universal_optout::prefs::kUniversalOptOutEnabled,
                         base::Value(true));

  // Enhanced security "Balanced" (C4, E2): V8 optimisers off on sites the
  // user is not familiar with. ungoogled: false. Read through
  // site_protection::ComputeDefaultJavascriptOptimizerSetting(), which
  // Orbverse patches to honour this default.
  SetDefaultIfRegistered(
      registry, ::prefs::kJavascriptOptimizerBlockedForUnfamiliarSites,
      base::Value(true));
}

}  // namespace orbverse::security
