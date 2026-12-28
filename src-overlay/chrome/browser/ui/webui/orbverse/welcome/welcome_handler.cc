// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/webui/orbverse/welcome/welcome_handler.h"

#include <utility>

#include "base/check_op.h"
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
#include "content/public/browser/web_ui.h"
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

WelcomeHandler::WelcomeHandler() = default;

WelcomeHandler::~WelcomeHandler() = default;

void WelcomeHandler::RegisterMessages() {
  web_ui()->RegisterMessageCallback(
      "getDefaultBrowserState",
      base::BindRepeating(&WelcomeHandler::HandleGetDefaultBrowserState,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "makeDefault", base::BindRepeating(&WelcomeHandler::HandleMakeDefault,
                                         base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "startBrowsing",
      base::BindRepeating(&WelcomeHandler::HandleStartBrowsing,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "getAdblockEnabled",
      base::BindRepeating(&WelcomeHandler::HandleGetAdblockEnabled,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "setAdblockEnabled",
      base::BindRepeating(&WelcomeHandler::HandleSetAdblockEnabled,
                          base::Unretained(this)));
}

void WelcomeHandler::OnJavascriptDisallowed() {
  weak_ptr_factory_.InvalidateWeakPtrs();
}

void WelcomeHandler::HandleGetDefaultBrowserState(
    const base::ListValue& args) {
  AllowJavascript();
  CHECK_EQ(args.size(), 1U);
  std::string callback_id = args[0].GetString();

  // The Welcome page counts as the first check of the one-time policy, so
  // the startup bubble waits its delay from here.
  orbverse::default_browser::RecordFirstCheck(g_browser_process->local_state(),
                                              base::Time::Now());

  base::MakeRefCounted<shell_integration::DefaultBrowserWorker>()
      ->StartCheckIsDefault(base::BindOnce(
          &WelcomeHandler::OnDefaultBrowserState,
          weak_ptr_factory_.GetWeakPtr(), std::move(callback_id)));
}

void WelcomeHandler::HandleMakeDefault(const base::ListValue& args) {
  AllowJavascript();
  CHECK_EQ(args.size(), 1U);
  std::string callback_id = args[0].GetString();

  if (!CanOfferDefaultBrowser()) {
    ResolveJavascriptCallback(base::Value(callback_id), base::Value());
    return;
  }

  // The user acted on the offer; do not ask again at a later startup.
  orbverse::default_browser::MarkPromptDone(g_browser_process->local_state());

  // On Windows this opens Settings (the Orbverse page on Windows 11, also for
  // the MSIX package: defaultbrowser/0004) and calls back once the http
  // association changed or the wait timed out.
  base::MakeRefCounted<shell_integration::DefaultBrowserWorker>()
      ->StartSetAsDefault(base::BindOnce(
          &WelcomeHandler::OnDefaultBrowserState,
          weak_ptr_factory_.GetWeakPtr(), std::move(callback_id)));
}

void WelcomeHandler::HandleStartBrowsing(const base::ListValue& args) {
  AllowJavascript();
  CHECK_EQ(args.size(), 1U);
  ResolveJavascriptCallback(args[0], base::Value());
  content::WebContents* web_contents = web_ui()->GetWebContents();
  web_contents->GetController().LoadURL(
      GURL(chrome::kChromeUINewTabURL), content::Referrer(),
      ui::PAGE_TRANSITION_AUTO_TOPLEVEL, std::string());
}

void WelcomeHandler::HandleGetAdblockEnabled(const base::ListValue& args) {
  AllowJavascript();
  CHECK_EQ(args.size(), 1U);
  ResolveJavascriptCallback(
      args[0], base::Value(g_browser_process->local_state()->GetBoolean(
                   orbverse_adblock::prefs::kEnabled)));
}

void WelcomeHandler::HandleSetAdblockEnabled(const base::ListValue& args) {
  // [callbackId, enabled]
  AllowJavascript();
  CHECK_EQ(args.size(), 2U);
  if (args[1].is_bool()) {
    // AdblockService watches the pref and applies it at once.
    g_browser_process->local_state()->SetBoolean(
        orbverse_adblock::prefs::kEnabled, args[1].GetBool());
  }
  ResolveJavascriptCallback(args[0], base::Value());
}

void WelcomeHandler::OnDefaultBrowserState(
    std::string callback_id,
    shell_integration::DefaultWebClientState state) {
  if (!IsJavascriptAllowed()) {
    return;
  }
  if (state == shell_integration::IS_DEFAULT) {
    orbverse::default_browser::OnSeenAsDefault(
        g_browser_process->local_state(), base::Time::Now());
  }
  base::DictValue result;
  result.Set("isDefault", state == shell_integration::IS_DEFAULT);
  result.Set("canBeDefault", CanOfferDefaultBrowser());
  ResolveJavascriptCallback(base::Value(callback_id),
                            base::Value(std::move(result)));
}

}  // namespace orbverse::welcome
