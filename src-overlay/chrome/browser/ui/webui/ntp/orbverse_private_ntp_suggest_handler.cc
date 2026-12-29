// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/webui/ntp/orbverse_private_ntp_suggest_handler.h"

#include <utility>

#include "base/functional/bind.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "chrome/browser/autocomplete/chrome_autocomplete_provider_client.h"
#include "chrome/browser/autocomplete/chrome_autocomplete_scheme_classifier.h"
#include "chrome/browser/profiles/profile.h"
#include "components/omnibox/browser/autocomplete_controller_config.h"
#include "components/omnibox/browser/autocomplete_enums.h"
#include "components/omnibox/browser/autocomplete_input.h"
#include "components/omnibox/browser/autocomplete_match.h"
#include "components/omnibox/browser/autocomplete_match_type.h"
#include "components/omnibox/browser/autocomplete_provider.h"
#include "components/omnibox/browser/autocomplete_result.h"
#include "content/public/browser/web_ui.h"
#include "third_party/metrics_proto/omnibox_event.pb.h"

namespace {

// Rows under the prompt box, after its first row (same as the regular NTP).
constexpr size_t kMaxSuggestions = 6;

// Suggested searches from the engine only. Not kSearchHistory (past searches
// from the regular profile), not kSearchSuggestPersonalized (history-based),
// not kSearchWhatYouTyped (the box's first row already offers the words).
bool IsAllowedType(AutocompleteMatch::Type type) {
  switch (type) {
    case omnibox::AutocompleteMatchType::kSearchSuggest:
    case omnibox::AutocompleteMatchType::kSearchSuggestEntity:
    case omnibox::AutocompleteMatchType::kSearchSuggestTail:
      return true;
    default:
      return false;
  }
}

}  // namespace

OrbversePrivateNtpSuggestHandler::OrbversePrivateNtpSuggestHandler(
    Profile* profile)
    : profile_(profile) {}

OrbversePrivateNtpSuggestHandler::~OrbversePrivateNtpSuggestHandler() {
  if (controller_) {
    controller_->RemoveObserver(this);
  }
}

void OrbversePrivateNtpSuggestHandler::RegisterMessages() {
  web_ui()->RegisterMessageCallback(
      "orbverseQuerySuggest",
      base::BindRepeating(&OrbversePrivateNtpSuggestHandler::HandleQuerySuggest,
                          base::Unretained(this)));
}

void OrbversePrivateNtpSuggestHandler::OnJavascriptDisallowed() {
  Stop();
}

void OrbversePrivateNtpSuggestHandler::HandleQuerySuggest(
    const base::ListValue& args) {
  AllowJavascript();
  const std::string* query =
      args.empty() ? nullptr : args.front().GetIfString();
  query_ = query ? *query : std::string();
  const std::u16string text = base::UTF8ToUTF16(query_);
  if (base::TrimWhitespace(text, base::TRIM_ALL).empty()) {
    Stop();
    FireWebUIListener("orbverse-suggestions", base::Value(query_),
                      base::Value(base::ListValue()));
    return;
  }
  if (!controller_) {
    // Search provider only: no history, bookmark, tab or shortcut sources.
    controller_ = std::make_unique<AutocompleteController>(
        std::make_unique<ChromeAutocompleteProviderClient>(profile_),
        AutocompleteControllerConfig{
            .provider_types =
                static_cast<int>(AutocompleteProvider::Type::kSearch)});
    controller_->AddObserver(this);
  }
  AutocompleteInput input(text, metrics::OmniboxEventProto::NTP_REALBOX,
                          ChromeAutocompleteSchemeClassifier(profile_));
  input.set_prevent_inline_autocomplete(true);
  controller_->Start(input);
}

void OrbversePrivateNtpSuggestHandler::Stop() {
  if (controller_) {
    controller_->Stop(AutocompleteStopReason::kClobbered);
  }
}

void OrbversePrivateNtpSuggestHandler::OnResultChanged(
    AutocompleteController* controller,
    bool default_match_changed) {
  if (!IsJavascriptAllowed()) {
    return;
  }
  base::ListValue rows;
  for (const AutocompleteMatch& match : controller->result()) {
    if (rows.size() >= kMaxSuggestions) {
      break;
    }
    if (!IsAllowedType(match.type) || match.contents.empty()) {
      continue;
    }
    rows.Append(base::UTF16ToUTF8(match.contents));
  }
  FireWebUIListener("orbverse-suggestions", base::Value(query_),
                    base::Value(std::move(rows)));
}
