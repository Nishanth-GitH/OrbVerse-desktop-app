// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/webui/orbverse/welcome/welcome_handler.h"

#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "base/memory/scoped_refptr.h"
#include "base/time/time.h"
#include "build/build_config.h"
#include "chrome/app/chrome_command_ids.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/orbverse/appearance/window_tint.h"
#include "chrome/browser/orbverse/default_browser/prompt_policy.h"
#include "chrome/browser/orbverse/security/orbverse_security_prefs.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/themes/theme_service_factory.h"
#include "chrome/common/pref_names.h"
#include "chrome/common/webui_url_constants.h"
#include "components/orbverse_adblock/core/pref_names.h"
#include "components/prefs/pref_service.h"
#include "components/universal_optout/prefs.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/page_navigator.h"
#include "content/public/browser/web_contents.h"
#include "content/public/common/referrer.h"
#include "ui/base/page_transition_types.h"
#include "ui/base/window_open_disposition.h"
#include "url/gurl.h"

#if BUILDFLAG(IS_WIN) && defined(ORBVERSE_TASKBAR_PIN_LAF)
#include "chrome/browser/shell_integration_win.h"
#include "chrome/browser/win/taskbar_manager.h"
#include "chrome/installer/util/install_util.h"
#include "chrome/installer/util/shell_util.h"
#endif

namespace orbverse::welcome {

namespace {

// dns_over_https.mode values (chrome/browser/net/secure_dns_config.h).
constexpr char kDohModeOff[] = "off";
constexpr char kDohModeAutomatic[] = "automatic";
// The Orbverse default provider (security/0004).
constexpr char kQuad9Template[] = "https://dns.quad9.net/dns-query";

// Orbverse's own Password Manager settings, with Chromium's "import
// passwords from a file" started at once (password_manager/router.ts,
// UrlParam.START_IMPORT).
constexpr char kPasswordFileImportUrl[] =
    "chrome://password-manager/settings?import=true";

// The row is hidden when this install can never be the default (a secondary
// install mode) or when a policy controls the default browser setting.
bool CanOfferDefaultBrowser() {
  PrefService* local_state = g_browser_process->local_state();
  return shell_integration::CanSetAsDefaultBrowser() &&
         !local_state->IsManagedPreference(
             prefs::kDefaultBrowserSettingEnabled);
}

// Where a privacy row's pref lives.
struct PrivacyPref {
  raw_ptr<PrefService> prefs;
  const char* name;
};

PrivacyPref GetPrivacyPref(Profile* profile, mojom::PrivacySetting setting) {
  PrefService* local_state = g_browser_process->local_state();
  PrefService* profile_prefs = profile->GetPrefs();
  switch (setting) {
    case mojom::PrivacySetting::kAdblock:
      return {local_state, orbverse_adblock::prefs::kEnabled};
    case mojom::PrivacySetting::kSecureDns:
      return {local_state, prefs::kDnsOverHttpsMode};
    case mojom::PrivacySetting::kFingerprinting:
      return {profile_prefs, orbverse::security::prefs::kFingerprintingLevel};
    case mojom::PrivacySetting::kStripTracking:
      return {profile_prefs, orbverse::security::prefs::kStripTrackingParams};
    case mojom::PrivacySetting::kGlobalPrivacyControl:
      return {profile_prefs, universal_optout::prefs::kUniversalOptOutEnabled};
  }
  return {local_state, orbverse_adblock::prefs::kEnabled};
}

bool IsPrivacySettingOn(const PrefService::Preference& pref,
                        mojom::PrivacySetting setting) {
  const base::Value* value = pref.GetValue();
  switch (setting) {
    case mojom::PrivacySetting::kSecureDns:
      // Automatic or secure, with Quad9 or another provider, counts as on.
      return value->is_string() && value->GetString() != kDohModeOff;
    case mojom::PrivacySetting::kFingerprinting:
      return value->is_int() &&
             value->GetInt() !=
                 orbverse::security::prefs::kFingerprintingLevelOff;
    default:
      return value->is_bool() && value->GetBool();
  }
}

}  // namespace

WelcomePageHandler::WelcomePageHandler(
    mojo::PendingRemote<mojom::Page> page,
    mojo::PendingReceiver<mojom::PageHandler> receiver,
    content::WebContents* web_contents)
    : page_(std::move(page)),
      receiver_(this, std::move(receiver)),
      web_contents_(web_contents),
      profile_(Profile::FromBrowserContext(web_contents->GetBrowserContext())) {
  if (ThemeService* theme_service =
          ThemeServiceFactory::GetForProfile(profile_)) {
    theme_observation_.Observe(theme_service);
  }
}

WelcomePageHandler::~WelcomePageHandler() {
  // An import that is still running finishes in the background.
  ImportJob::Detach(std::move(import_job_));
}

void WelcomePageHandler::GetDefaultBrowserState(
    GetDefaultBrowserStateCallback callback) {
  // The Welcome page counts as the first check of the one-time policy, so
  // the startup bubble waits its delay from here.
  orbverse::default_browser::RecordFirstCheck(g_browser_process->local_state(),
                                              base::Time::Now());
  base::MakeRefCounted<shell_integration::DefaultBrowserWorker>()
      ->StartCheckIsDefault(
          base::BindOnce(&WelcomePageHandler::OnDefaultBrowserState,
                         weak_ptr_factory_.GetWeakPtr(), std::move(callback)));
}

void WelcomePageHandler::MakeDefault(MakeDefaultCallback callback) {
  if (!CanOfferDefaultBrowser()) {
    std::move(callback).Run(nullptr);
    return;
  }
  // The user acted on the offer; do not ask again at a later startup.
  orbverse::default_browser::MarkPromptDone(g_browser_process->local_state());
  // On Windows this opens Settings (the Orbverse page on Windows 11, also for
  // the MSIX package: defaultbrowser/0004) and calls back once the http
  // association changed or the wait timed out.
  base::MakeRefCounted<shell_integration::DefaultBrowserWorker>()
      ->StartSetAsDefault(
          base::BindOnce(&WelcomePageHandler::OnDefaultBrowserState,
                         weak_ptr_factory_.GetWeakPtr(), std::move(callback)));
}

void WelcomePageHandler::StartBrowsing() {
  web_contents_->GetController().LoadURL(
      GURL(chrome::kChromeUINewTabURL), content::Referrer(),
      ui::PAGE_TRANSITION_AUTO_TOPLEVEL, std::string());
}

void WelcomePageHandler::GetAdblockEnabled(GetAdblockEnabledCallback callback) {
  std::move(callback).Run(g_browser_process->local_state()->GetBoolean(
      orbverse_adblock::prefs::kEnabled));
}

void WelcomePageHandler::SetAdblockEnabled(bool enabled) {
  SetPrivacySetting(mojom::PrivacySetting::kAdblock, enabled);
}

void WelcomePageHandler::GetImportSources(GetImportSourcesCallback callback) {
  detector_ = std::make_unique<ImportSourceDetector>();
  detector_->Detect(
      g_browser_process->GetApplicationLocale(),
      base::BindOnce(&WelcomePageHandler::OnImportSourcesDetected,
                     weak_ptr_factory_.GetWeakPtr(), std::move(callback)));
}

void WelcomePageHandler::OnImportSourcesDetected(
    GetImportSourcesCallback callback,
    std::vector<ImportSourceInfo> sources) {
  detector_.reset();
  sources_ = std::move(sources);
  std::vector<mojom::ImportSourcePtr> result;
  for (size_t i = 0; i < sources_.size(); ++i) {
    auto source = mojom::ImportSource::New();
    source->id = static_cast<int32_t>(i);
    source->browser_name = sources_[i].browser_name;
    source->profile_name = sources_[i].profile_name;
    source->items = FromImportItemBits(sources_[i].items);
    result.push_back(std::move(source));
  }
  std::move(callback).Run(std::move(result));
}

void WelcomePageHandler::StartImport(
    int32_t source_id,
    const std::vector<mojom::ImportItem>& items) {
  if (source_id < 0 || static_cast<size_t>(source_id) >= sources_.size()) {
    return;
  }
  if (import_job_ && !import_job_->finished()) {
    return;  // One import at a time.
  }
  const uint16_t bits = ToImportItemBits(items);
  if (!bits) {
    return;
  }
  import_job_ = std::make_unique<ImportJob>(
      profile_, source_id, sources_[static_cast<size_t>(source_id)], bits,
      base::BindRepeating(&WelcomePageHandler::OnImportProgress,
                          weak_ptr_factory_.GetWeakPtr()));
  import_job_->Start();
}

void WelcomePageHandler::OnImportProgress(mojom::ImportProgressPtr progress) {
  page_->OnImportProgress(std::move(progress));
}

void WelcomePageHandler::OpenPasswordFileImport() {
  web_contents_->OpenURL(
      content::OpenURLParams(GURL(kPasswordFileImportUrl), content::Referrer(),
                             WindowOpenDisposition::NEW_FOREGROUND_TAB,
                             ui::PAGE_TRANSITION_AUTO_TOPLEVEL,
                             /*is_renderer_initiated=*/false),
      /*navigation_handle_callback=*/{});
}

void WelcomePageHandler::GetAppearance(GetAppearanceCallback callback) {
  auto appearance = mojom::Appearance::New();
  appearance->color_scheme = mojom::ColorScheme::kSystem;
  appearance->window_tint = 0;
  if (ThemeService* theme_service =
          ThemeServiceFactory::GetForProfile(profile_)) {
    switch (theme_service->GetBrowserColorScheme()) {
      case ThemeService::BrowserColorScheme::kLight:
        appearance->color_scheme = mojom::ColorScheme::kLight;
        break;
      case ThemeService::BrowserColorScheme::kDark:
        appearance->color_scheme = mojom::ColorScheme::kDark;
        break;
      case ThemeService::BrowserColorScheme::kSystem:
        break;
    }
    appearance->window_tint =
        orbverse::appearance::GetWindowTint(*theme_service);
  }
  std::move(callback).Run(std::move(appearance));
}

void WelcomePageHandler::SetColorScheme(mojom::ColorScheme color_scheme) {
  ThemeService* theme_service = ThemeServiceFactory::GetForProfile(profile_);
  if (!theme_service) {
    return;
  }
  ThemeService::BrowserColorScheme scheme =
      ThemeService::BrowserColorScheme::kSystem;
  switch (color_scheme) {
    case mojom::ColorScheme::kLight:
      scheme = ThemeService::BrowserColorScheme::kLight;
      break;
    case mojom::ColorScheme::kDark:
      scheme = ThemeService::BrowserColorScheme::kDark;
      break;
    case mojom::ColorScheme::kSystem:
      break;
  }
  theme_service->SetBrowserColorScheme(scheme);
}

void WelcomePageHandler::SetWindowTint(int32_t window_tint) {
  if (ThemeService* theme_service =
          ThemeServiceFactory::GetForProfile(profile_)) {
    orbverse::appearance::SetWindowTint(*theme_service, window_tint);
  }
}

void WelcomePageHandler::GetPrivacyState(GetPrivacyStateCallback callback) {
  std::vector<mojom::PrivacyRowPtr> rows;
  for (mojom::PrivacySetting setting :
       {mojom::PrivacySetting::kAdblock, mojom::PrivacySetting::kSecureDns,
        mojom::PrivacySetting::kFingerprinting,
        mojom::PrivacySetting::kStripTracking,
        mojom::PrivacySetting::kGlobalPrivacyControl}) {
    const PrivacyPref location = GetPrivacyPref(profile_, setting);
    const PrefService::Preference* pref =
        location.prefs->FindPreference(location.name);
    if (!pref) {
      continue;  // Not in this build: the row is left out.
    }
    auto row = mojom::PrivacyRow::New();
    row->setting = setting;
    row->enabled = IsPrivacySettingOn(*pref, setting);
    row->managed = pref->IsManaged();
    rows.push_back(std::move(row));
  }
  std::move(callback).Run(std::move(rows));
}

void WelcomePageHandler::SetPrivacySetting(mojom::PrivacySetting setting,
                                           bool enabled) {
  const PrivacyPref location = GetPrivacyPref(profile_, setting);
  PrefService* service = location.prefs;
  const PrefService::Preference* pref = service->FindPreference(location.name);
  if (!pref || !pref->IsUserModifiable()) {
    return;  // Missing, or controlled by policy.
  }
  switch (setting) {
    case mojom::PrivacySetting::kSecureDns: {
      if (!enabled) {
        service->SetString(prefs::kDnsOverHttpsMode, kDohModeOff);
        return;
      }
      if (service->GetString(prefs::kDnsOverHttpsMode) != kDohModeOff) {
        return;  // Already on (maybe Strict, or another provider): kept.
      }
      // Back to the Orbverse default: automatic with Quad9 (security/0004).
      service->ClearPref(prefs::kDnsOverHttpsMode);
      if (service->GetString(prefs::kDnsOverHttpsMode) == kDohModeOff) {
        service->SetString(prefs::kDnsOverHttpsMode, kDohModeAutomatic);
      }
      if (service->GetString(prefs::kDnsOverHttpsTemplates).empty()) {
        service->ClearPref(prefs::kDnsOverHttpsTemplates);
        if (service->GetString(prefs::kDnsOverHttpsTemplates).empty()) {
          service->SetString(prefs::kDnsOverHttpsTemplates, kQuad9Template);
        }
      }
      return;
    }
    case mojom::PrivacySetting::kFingerprinting: {
      using orbverse::security::prefs::kFingerprintingLevel;
      using orbverse::security::prefs::kFingerprintingLevelOff;
      using orbverse::security::prefs::kFingerprintingLevelStandard;
      if (!enabled) {
        service->SetInteger(kFingerprintingLevel, kFingerprintingLevelOff);
      } else if (service->GetInteger(kFingerprintingLevel) ==
                 kFingerprintingLevelOff) {
        // Strict, if already chosen in Settings, is kept.
        service->SetInteger(kFingerprintingLevel, kFingerprintingLevelStandard);
      }
      return;
    }
    case mojom::PrivacySetting::kAdblock:
    case mojom::PrivacySetting::kStripTracking:
    case mojom::PrivacySetting::kGlobalPrivacyControl:
      // AdblockService, the query filter and the GPC header all watch their
      // pref and apply it at once.
      service->SetBoolean(location.name, enabled);
      return;
  }
}

void WelcomePageHandler::GetPinState(GetPinStateCallback callback) {
#if BUILDFLAG(IS_WIN) && defined(ORBVERSE_TASKBAR_PIN_LAF)
  // Only with Orbverse's own limited-access-feature token for
  // com.microsoft.windows.taskbar.pin (branding patch, build arg
  // orbverse_taskbar_pin_laf). ShouldOfferToPin() is false when Windows
  // won't allow pinning or Orbverse already is pinned.
  browser_util::ShouldOfferToPin(
      ShellUtil::GetBrowserModelId(InstallUtil::IsPerUserInstall()),
      browser_util::PinAppToTaskbarChannel::kFirstRunExperience,
      base::BindOnce(
          [](GetPinStateCallback callback, bool should_offer) {
            if (should_offer) {
              std::move(callback).Run(mojom::PinState::New(true, false));
              return;
            }
            // Not offered: already pinned (the row shows "Pinned"), or not
            // possible (the row is hidden).
            shell_integration::win::GetIsPinnedToTaskbarState(base::BindOnce(
                [](GetPinStateCallback callback, bool succeeded,
                   bool is_pinned) {
                  const bool pinned = succeeded && is_pinned;
                  std::move(callback).Run(mojom::PinState::New(pinned, pinned));
                },
                std::move(callback)));
          },
          std::move(callback)));
#else
  // Hidden until Orbverse has its own token from Microsoft
  // (docs/ONBOARDING-PLAN.md, "Pin to taskbar").
  std::move(callback).Run(mojom::PinState::New(false, false));
#endif
}

void WelcomePageHandler::PinToTaskbar(PinToTaskbarCallback callback) {
#if BUILDFLAG(IS_WIN) && defined(ORBVERSE_TASKBAR_PIN_LAF)
  // Windows shows its own confirmation; Orbverse can't pin on its own.
  browser_util::PinAppToTaskbar(
      ShellUtil::GetBrowserModelId(InstallUtil::IsPerUserInstall()),
      browser_util::PinAppToTaskbarChannel::kFirstRunExperience,
      std::move(callback));
#else
  std::move(callback).Run(false);
#endif
}

void WelcomePageHandler::GetShortcuts(GetShortcutsCallback callback) {
  std::vector<mojom::Shortcut> shortcuts;
  // Each chip mirrors how BrowserCommandController enables its command, so a
  // build without the feature (or a policy that turns it off) shows no chip.
#if defined(IDC_ORB_COMMAND_BAR)
  // Ctrl+K (extras/0001): enabled in every normal window.
  shortcuts.push_back(mojom::Shortcut::kCommandBar);
#endif
  // Ctrl+L and Alt+Shift+N are Chromium's own.
  shortcuts.push_back(mojom::Shortcut::kAddressBar);
  shortcuts.push_back(mojom::Shortcut::kSplitView);
#if defined(IDC_ORB_SCREENSHOT)
  // Ctrl+Shift+S (extras/0041): enabled unless the DisableScreenshots policy
  // is set.
  if (!profile_->GetPrefs()->GetBoolean(prefs::kDisableScreenshots)) {
    shortcuts.push_back(mojom::Shortcut::kScreenshot);
  }
#endif
  std::move(callback).Run(std::move(shortcuts));
}

void WelcomePageHandler::OnThemeChanged() {
  page_->OnThemeChanged();
}

void WelcomePageHandler::OnDefaultBrowserState(
    base::OnceCallback<void(mojom::DefaultBrowserStatePtr)> callback,
    shell_integration::DefaultWebClientState state) {
  if (state == shell_integration::IS_DEFAULT) {
    orbverse::default_browser::OnSeenAsDefault(g_browser_process->local_state(),
                                               base::Time::Now());
  }
  std::move(callback).Run(mojom::DefaultBrowserState::New(
      state == shell_integration::IS_DEFAULT, CanOfferDefaultBrowser()));
}

}  // namespace orbverse::welcome
