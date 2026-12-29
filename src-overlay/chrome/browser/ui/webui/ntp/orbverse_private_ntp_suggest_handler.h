// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_NTP_ORBVERSE_PRIVATE_NTP_SUGGEST_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_NTP_ORBVERSE_PRIVATE_NTP_SUGGEST_HANDLER_H_

#include <memory>
#include <string>

#include "base/memory/raw_ptr.h"
#include "base/values.h"
#include "components/omnibox/browser/autocomplete_controller.h"
#include "content/public/browser/web_ui_message_handler.h"

class Profile;

// Search suggestions for the prompt box of the private new tab page
// (incognito_tab.js, docs/FEATURES-EXTRAS-PLAN.md 6c). The same suggestions
// the private window's address bar shows, and nothing else: the controller
// only has the search provider, and its result is filtered to suggested
// searches, so no history, bookmarks or open tabs ever appear.
//
// The filter matters: ChromeAutocompleteProviderClient::GetHistoryService()
// uses EXPLICIT_ACCESS, which for a private profile returns the regular
// profile's history service, so SearchProvider can add past searches from
// normal browsing (kSearchHistory) and history-based "personalized"
// suggestions. Those rows are dropped here.
//
// Exposure is the same as typing in the private address bar: the default
// engine's suggest request, without the regular profile's cookies. It
// respects "Improve searches and browsing" (suggestions off = empty list).
// Nothing runs until the user types.
class OrbversePrivateNtpSuggestHandler
    : public content::WebUIMessageHandler,
      public AutocompleteController::Observer {
 public:
  explicit OrbversePrivateNtpSuggestHandler(Profile* profile);
  OrbversePrivateNtpSuggestHandler(const OrbversePrivateNtpSuggestHandler&) =
      delete;
  OrbversePrivateNtpSuggestHandler& operator=(
      const OrbversePrivateNtpSuggestHandler&) = delete;
  ~OrbversePrivateNtpSuggestHandler() override;

  // content::WebUIMessageHandler:
  void RegisterMessages() override;
  void OnJavascriptDisallowed() override;

  // AutocompleteController::Observer:
  void OnResultChanged(AutocompleteController* controller,
                       bool default_match_changed) override;

 private:
  // "orbverseQuerySuggest" [text]: answers with the WebUI event
  // "orbverse-suggestions" (text, [suggestion, ...]).
  void HandleQuerySuggest(const base::ListValue& args);
  void Stop();

  const raw_ptr<Profile> profile_;
  std::string query_;
  std::unique_ptr<AutocompleteController> controller_;
};

#endif  // CHROME_BROWSER_UI_WEBUI_NTP_ORBVERSE_PRIVATE_NTP_SUGGEST_HANDLER_H_
