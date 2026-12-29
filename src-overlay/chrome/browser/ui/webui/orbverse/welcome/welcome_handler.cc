// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/webui/orbverse/welcome/welcome_handler.h"

#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "base/memory/scoped_refptr.h"
#include "base/time/time.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/orbverse/default_browser/prompt_policy.h"
#include "chrome/common/pref_names.h"
#include "chrome/common/webui_url_constants.h"
#include "components/orbverse_adblock/core/pref_names.h"
#include "components/prefs/pref_service.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/web_contents.h"
#include "content/public/common/referrer.h"
#include "ui/base/page_transition_types.h"
#include "url/gurl.h"

namespace orbverse::welcome {

namespace {

// The row is hidden when this install can never be the default (a secondary
// install mode) or when a policy controls the default browser setting.
bool CanOfferDefaultBrowser() {
  PrefService* local_state = g_browser_process->local_state();
  return shell_integration::CanSetAsDefaultBrowser() &&
         !local_state->IsManagedPreference(
             prefs::kDefaultBrowserSettingEnabled);
}

}  // namespace

WelcomePageHandler::WelcomePageHandler(
    mojo::PendingReceiver<mojom::PageHandler> receiver,
    content::WebContents* web_contents)
    : receiver_(this, std::move(receiver)), web_contents_(web_contents) {}

WelcomePageHandler::~WelcomePageHandler() = default;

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

void WelcomePageHandler::GetAdblockEnabled(
    GetAdblockEnabledCallback callback) {
  std::move(callback).Run(g_browser_process->local_state()->GetBoolean(
      orbverse_adblock::prefs::kEnabled));
}

void WelcomePageHandler::SetAdblockEnabled(bool enabled) {
  // AdblockService watches the pref and applies it at once.
  g_browser_process->local_state()->SetBoolean(
      orbverse_adblock::prefs::kEnabled, enabled);
}

void WelcomePageHandler::OnDefaultBrowserState(
    base::OnceCallback<void(mojom::DefaultBrowserStatePtr)> callback,
    shell_integration::DefaultWebClientState state) {
  if (state == shell_integration::IS_DEFAULT) {
    orbverse::default_browser::OnSeenAsDefault(
        g_browser_process->local_state(), base::Time::Now());
  }
  std::move(callback).Run(mojom::DefaultBrowserState::New(
      state == shell_integration::IS_DEFAULT, CanOfferDefaultBrowser()));
}

}  // namespace orbverse::welcome
