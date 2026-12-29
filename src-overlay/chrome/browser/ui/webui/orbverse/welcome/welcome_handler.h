// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_HANDLER_H_

#include <memory>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "chrome/browser/shell_integration.h"
#include "chrome/browser/themes/theme_service.h"
#include "chrome/browser/themes/theme_service_observer.h"
#include "chrome/browser/ui/webui/orbverse/welcome/welcome.mojom.h"
#include "chrome/browser/ui/webui/orbverse/welcome/welcome_import.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/pending_remote.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "mojo/public/cpp/bindings/remote.h"

class Profile;

namespace content {
class WebContents;
}  // namespace content

namespace orbverse::welcome {

// Mojo handler of chrome://welcome (welcome.mojom), the six-step first-run
// onboarding (docs/ONBOARDING-PLAN.md). Pressing "Make default" here uses up
// the later one-time startup bubble
// (chrome/browser/orbverse/default_browser/prompt_policy.h). Every setting it
// writes is the same pref Settings uses; the page never writes prefs itself.
class WelcomePageHandler : public mojom::PageHandler,
                           public ThemeServiceObserver {
 public:
  WelcomePageHandler(mojo::PendingRemote<mojom::Page> page,
                     mojo::PendingReceiver<mojom::PageHandler> receiver,
                     content::WebContents* web_contents);
  WelcomePageHandler(const WelcomePageHandler&) = delete;
  WelcomePageHandler& operator=(const WelcomePageHandler&) = delete;
  ~WelcomePageHandler() override;

  // mojom::PageHandler:
  void GetDefaultBrowserState(GetDefaultBrowserStateCallback callback) override;
  void MakeDefault(MakeDefaultCallback callback) override;
  void StartBrowsing() override;
  void GetAdblockEnabled(GetAdblockEnabledCallback callback) override;
  void SetAdblockEnabled(bool enabled) override;
  void GetImportSources(GetImportSourcesCallback callback) override;
  void StartImport(int32_t source_id,
                   const std::vector<mojom::ImportItem>& items) override;
  void OpenPasswordFileImport() override;
  void GetAppearance(GetAppearanceCallback callback) override;
  void SetColorScheme(mojom::ColorScheme color_scheme) override;
  void SetWindowTint(int32_t window_tint) override;
  void GetPrivacyState(GetPrivacyStateCallback callback) override;
  void SetPrivacySetting(mojom::PrivacySetting setting, bool enabled) override;
  void GetPinState(GetPinStateCallback callback) override;
  void PinToTaskbar(PinToTaskbarCallback callback) override;
  void GetShortcuts(GetShortcutsCallback callback) override;

  // ThemeServiceObserver:
  void OnThemeChanged() override;

 private:
  void OnDefaultBrowserState(
      base::OnceCallback<void(mojom::DefaultBrowserStatePtr)> callback,
      shell_integration::DefaultWebClientState state);
  void OnImportSourcesDetected(GetImportSourcesCallback callback,
                               std::vector<ImportSourceInfo> sources);
  void OnImportProgress(mojom::ImportProgressPtr progress);

  mojo::Remote<mojom::Page> page_;
  mojo::Receiver<mojom::PageHandler> receiver_;
  raw_ptr<content::WebContents> web_contents_;
  raw_ptr<Profile> profile_;
  std::unique_ptr<ImportSourceDetector> detector_;
  std::vector<ImportSourceInfo> sources_;
  std::unique_ptr<ImportJob> import_job_;
  base::ScopedObservation<ThemeService, ThemeServiceObserver>
      theme_observation_{this};
  base::WeakPtrFactory<WelcomePageHandler> weak_ptr_factory_{this};
};

}  // namespace orbverse::welcome

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_HANDLER_H_
