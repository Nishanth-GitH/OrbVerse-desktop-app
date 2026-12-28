// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_HANDLER_H_

#include <string>

#include "base/memory/weak_ptr.h"
#include "base/values.h"
#include "chrome/browser/shell_integration.h"
#include "content/public/browser/web_ui_message_handler.h"

namespace orbverse::welcome {

// chrome.send bridge of chrome://welcome:
//   getDefaultBrowserState() -> {isDefault, canBeDefault}
//   makeDefault() -> opens Windows Settings (the system decides; Orbverse can
//       never set itself as default), resolves with the state once the user
//       is back or Settings reported a change;
//   startBrowsing() -> replaces the page with a new tab page;
//   getAdblockEnabled() -> bool, setAdblockEnabled(bool): the "Block ads and
//       trackers" row, the ad blocker's global switch (local state
//       orbverse.adblock.enabled, the same pref as Settings, Privacy, Ad
//       blocker; docs/ADBLOCK-PLAN.md 4.1).
// Pressing "Make default" here uses up the later one-time startup bubble
// (chrome/browser/orbverse/default_browser/prompt_policy.h).
class WelcomeHandler : public content::WebUIMessageHandler {
 public:
  WelcomeHandler();
  WelcomeHandler(const WelcomeHandler&) = delete;
  WelcomeHandler& operator=(const WelcomeHandler&) = delete;
  ~WelcomeHandler() override;

  // content::WebUIMessageHandler:
  void RegisterMessages() override;
  void OnJavascriptDisallowed() override;

 private:
  void HandleGetDefaultBrowserState(const base::ListValue& args);
  void HandleMakeDefault(const base::ListValue& args);
  void HandleStartBrowsing(const base::ListValue& args);
  void HandleGetAdblockEnabled(const base::ListValue& args);
  void HandleSetAdblockEnabled(const base::ListValue& args);

  void OnDefaultBrowserState(std::string callback_id,
                             shell_integration::DefaultWebClientState state);

  base::WeakPtrFactory<WelcomeHandler> weak_ptr_factory_{this};
};

}  // namespace orbverse::welcome

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_HANDLER_H_
