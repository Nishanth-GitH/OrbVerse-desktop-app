// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/webui/new_tab_page_third_party/orbverse_ntp_handler.h"

#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "base/containers/span.h"
#include "base/functional/bind.h"
#include "base/strings/strcat.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "base/time/time.h"
#include "base/uuid.h"
#include "chrome/browser/autocomplete/chrome_autocomplete_provider_client.h"
#include "chrome/browser/autocomplete/chrome_autocomplete_scheme_classifier.h"
#include "chrome/browser/new_tab_page/prefs/ntp_pref_names.h"
#include "chrome/browser/orbverse/ntp/ntp_prefs.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/search_engines/template_url_service_factory.h"
#include "chrome/browser/sessions/tab_restore_service_factory.h"
#include "chrome/browser/tab_group_sync/tab_group_sync_service_factory.h"
#include "chrome/browser/ui/browser_live_tab_context.h"
#include "chrome/browser/ui/tabs/saved_tab_groups/saved_tab_group_utils.h"
#include "chrome/browser/ui/webui/webui_embedding_context.h"
#include "chrome/common/webui_url_constants.h"
#include "components/omnibox/browser/autocomplete_controller_config.h"
#include "components/omnibox/browser/autocomplete_enums.h"
#include "components/omnibox/browser/autocomplete_input.h"
#include "components/omnibox/browser/autocomplete_match.h"
#include "components/omnibox/browser/autocomplete_match_type.h"
#include "components/omnibox/browser/autocomplete_provider.h"
#include "components/omnibox/browser/autocomplete_result.h"
#include "components/prefs/pref_change_registrar.h"
#include "components/prefs/pref_service.h"
#include "components/saved_tab_groups/public/saved_tab_group.h"
#include "components/saved_tab_groups/public/tab_group_sync_service.h"
#include "components/saved_tab_groups/public/types.h"
#include "components/search_engines/template_url.h"
#include "components/search_engines/template_url_service.h"
#include "components/sessions/core/session_id.h"
#include "components/sessions/core/tab_restore_types.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/page_navigator.h"
#include "content/public/browser/web_contents.h"
#include "net/base/mime_util.h"
#include "net/base/url_util.h"
#include "net/http/http_request_headers.h"
#include "services/network/public/cpp/resource_request_body.h"
#include "third_party/metrics_proto/omnibox_event.pb.h"
#include "ui/base/mojom/window_open_disposition.mojom-shared.h"
#include "ui/base/page_transition_types.h"
#include "url/gurl.h"
#include "url/url_constants.h"

namespace {

// Rows in "Recently closed" and "Tab groups" (design/source/src/newtab.js
// shows at most four of each).
constexpr size_t kMaxListRows = 4;
// Suggestions under the prompt box, after its first row.
constexpr int kMaxSuggestions = 6;
// Google's results page; with udm=50 it is AI Mode.
constexpr char kGoogleSearchUrl[] = "https://www.google.com/search";
// The prompt box modes (docs/NTP-PROMPT-BOX.md "Modes"). Kept here, in an
// overlay file, because overlay files are not on ungoogled-chromium's
// domain_substitution.list (scripts/test_ntp_modes.py checks that these stay
// real Google hosts and that this file never gets on the list).
//
// Image mode without a picture, or when the picture cannot be sent: the
// Lens home page, where the person drops the picture.
constexpr char kGoogleLensUrl[] = "https://lens.google.com/";
// Image mode: the address Chromium itself posts a picture to for "Search
// image with Google Lens" (search_terms_data.cc GoogleBaseSearchByImageURL
// with kLensStandalone, "https://lens.google.com/v3/", plus "upload" from the
// Google engine's image_url). Not a documented API: Google can change it, in
// which case Lens shows its own error page and the person can drop the
// picture there.
constexpr char kGoogleLensUploadUrl[] = "https://lens.google.com/v3/upload";
// Create image and Canvas: Gemini with the prompt filled in. This is the
// address Chromium 159's own "@gemini" address bar shortcut uses
// (components/search_engines/template_url_starter_pack_data.cc:
// "https://gemini.google.com/app?q={searchTerms}").
constexpr char kGeminiAppUrl[] = "https://gemini.google.com/app";
// Gemini cannot be told to make a picture or open Canvas from the address,
// so the request says it. English, as Gemini reads it in any language.
constexpr char kGeminiCreateImagePrefix[] = "Create an image: ";
constexpr char kGeminiCanvasPrefix[] = "Use Canvas for this: ";
// The picture the page sends for Lens: a JPEG it drew again at most this
// many pixels a side (LENS_MAX_SIDE in orbverse_ntp.ts), so a few hundred
// KB; anything bigger is refused rather than sent.
constexpr int kLensMaxImageSide = 1000;
constexpr size_t kLensMaxImageBytes = 4 * 1024 * 1024;

bool IsJpeg(base::span<const uint8_t> bytes) {
  return bytes.size() > 3 && bytes[0] == 0xFF && bytes[1] == 0xD8 &&
         bytes[2] == 0xFF;
}

BrowserWindowInterface* BrowserFor(content::WebContents* contents) {
  if (tabs::TabInterface* tab = tabs::TabInterface::MaybeGetFromContents(
          contents)) {
    return tab->GetBrowserWindowInterface();
  }
  return webui::GetBrowserWindowInterface(contents);
}

}  // namespace

OrbverseNtpHandler::OrbverseNtpHandler(
    mojo::PendingReceiver<new_tab_page_third_party::mojom::OrbverseHandler>
        pending_handler,
    mojo::PendingRemote<new_tab_page_third_party::mojom::OrbversePage>
        pending_page,
    Profile* profile,
    content::WebContents* web_contents)
    : profile_(profile),
      web_contents_(web_contents),
      page_(std::move(pending_page)),
      receiver_(this, std::move(pending_handler)) {
  if (sessions::TabRestoreService* service =
          TabRestoreServiceFactory::GetForProfile(profile_)) {
    tab_restore_observation_.Observe(service);
    if (!service->IsLoaded()) {
      service->LoadTabsFromLastSession();
    }
  }
  // Settings > Appearance > New tab page, Customise in another tab: the page
  // follows (webui/0018).
  pref_change_registrar_.Init(profile_->GetPrefs());
  const base::RepeatingClosure page_settings_changed = base::BindRepeating(
      &OrbverseNtpHandler::OnPageSettingsPrefChanged, base::Unretained(this));
  for (const char* pref :
       {orbverse::ntp::kLogoVisible, orbverse::ntp::kSearchBoxVisible,
        orbverse::ntp::kRecentlyClosedVisible, orbverse::ntp::kTabGroupsVisible,
        orbverse::ntp::kBackground}) {
    pref_change_registrar_.Add(pref, page_settings_changed);
  }
  const base::RepeatingClosure shortcut_settings_changed = base::BindRepeating(
      &OrbverseNtpHandler::OnShortcutPrefChanged, base::Unretained(this));
  pref_change_registrar_.Add(ntp_prefs::kNtpShortcutsVisible,
                             shortcut_settings_changed);
  pref_change_registrar_.Add(ntp_prefs::kNtpCustomLinksVisible,
                             shortcut_settings_changed);
}

OrbverseNtpHandler::~OrbverseNtpHandler() {
  if (autocomplete_controller_) {
    autocomplete_controller_->RemoveObserver(this);
  }
}

void OrbverseNtpHandler::Search(const std::string& query, bool ai_mode) {
  const std::u16string terms =
      base::CollapseWhitespace(base::UTF8ToUTF16(query), false);
  if (terms.empty()) {
    return;
  }
  StopAutocomplete();
  if (ai_mode) {
    // Google's AI Mode page (docs/NTP-PROMPT-BOX.md, approved 2026-12-28): a
    // plain navigation, whatever the default engine is. Chromium's own AI
    // Mode entry points stay off (search/0003).
    GURL ai_url = net::AppendOrReplaceQueryParameter(
        GURL(kGoogleSearchUrl), "q", base::UTF16ToUTF8(terms));
    ai_url = net::AppendOrReplaceQueryParameter(ai_url, "udm", "50");
    Navigate(ai_url);
    return;
  }
  TemplateURLService* service =
      TemplateURLServiceFactory::GetForProfile(profile_);
  if (!service) {
    return;
  }
  const TemplateURL* engine = service->GetDefaultSearchProvider();
  if (!engine ||
      !engine->url_ref().SupportsReplacement(service->search_terms_data())) {
    return;
  }
  const GURL url(engine->url_ref().ReplaceSearchTerms(
      TemplateURLRef::SearchTermsArgs(terms), service->search_terms_data()));
  if (url.is_valid()) {
    Navigate(url);
  }
}

void OrbverseNtpHandler::OpenTool(
    new_tab_page_third_party::mojom::OrbverseTool tool,
    const std::string& query) {
  // The page only says which item was picked (mojo rejects unknown enum
  // values); the addresses are built here. Each item hands off to a Google
  // page in this tab; Orbverse uploads nothing itself.
  using new_tab_page_third_party::mojom::OrbverseTool;
  StopAutocomplete();
  GURL url;
  switch (tool) {
    case OrbverseTool::kAddImages:
      // Image mode without a picture, or the fallback when it could not be
      // sent (SearchImageWithLens): Lens's own page takes a dropped picture.
      url = GURL(kGoogleLensUrl);
      break;
    case OrbverseTool::kAddFiles: {
      // File mode: AI Mode with the question. A link cannot carry a file
      // and Orbverse uploads none itself, so the person attaches it again on
      // Google's page (the box's hint says so).
      url = net::AppendOrReplaceQueryParameter(GURL(kGoogleSearchUrl), "udm",
                                               "50");
      const std::u16string terms =
          base::CollapseWhitespace(base::UTF8ToUTF16(query), false);
      if (!terms.empty()) {
        url = net::AppendOrReplaceQueryParameter(url, "q",
                                                 base::UTF16ToUTF8(terms));
      }
      break;
    }
    case OrbverseTool::kCreateImages:
    case OrbverseTool::kCanvas: {
      // Gemini with the prompt filled in (q=, as Chromium's "@gemini"
      // shortcut); it needs a Google sign-in on gemini.google.com.
      url = GURL(kGeminiAppUrl);
      const std::u16string terms =
          base::CollapseWhitespace(base::UTF8ToUTF16(query), false);
      if (!terms.empty()) {
        url = net::AppendOrReplaceQueryParameter(
            url, "q",
            base::StrCat({tool == OrbverseTool::kCanvas
                              ? kGeminiCanvasPrefix
                              : kGeminiCreateImagePrefix,
                          base::UTF16ToUTF8(terms)}));
      }
      break;
    }
  }
  if (url.is_valid()) {
    Navigate(url);
  }
}

void OrbverseNtpHandler::SearchImageWithLens(
    const std::vector<uint8_t>& image,
    int32_t width,
    int32_t height,
    const std::string& query,
    SearchImageWithLensCallback callback) {
  // Image mode (docs/NTP-PROMPT-BOX.md "Modes"): the picture and the question
  // go to Google Lens only, only now (after Enter), as a form post in this
  // tab, the way CoreTabHelper::PostContentToURL sends a picture for "Search
  // image with Google Lens". Nothing is written to disk and nothing is sent
  // anywhere else. The page re-encoded the picture as a JPEG of at most
  // kLensMaxImageSide pixels a side; anything else is refused, and the page
  // then opens the Lens home page instead.
  if (image.empty() || image.size() > kLensMaxImageBytes || !IsJpeg(image) ||
      width <= 0 || height <= 0 || width > kLensMaxImageSide ||
      height > kLensMaxImageSide) {
    std::move(callback).Run(false);
    return;
  }
  StopAutocomplete();

  // The same query parameters Chromium adds for a context-menu Lens search
  // (lens_url_utils.cc: entry point "ccm", desktop full-page rendering "df",
  // start time), minus the Chromium-surface marker (s=4), which asks Lens for
  // the side-panel integration Orbverse does not have, and the latency logs.
  // The question goes in q=, the parameter Lens uses for the text of a
  // picture-plus-text search (lens_url_utils.h kTextQueryParameterKey).
  GURL url(kGoogleLensUploadUrl);
  url = net::AppendOrReplaceQueryParameter(url, "ep", "ccm");
  url = net::AppendOrReplaceQueryParameter(url, "re", "df");
  url = net::AppendOrReplaceQueryParameter(
      url, "st",
      base::NumberToString(base::Time::Now().InMillisecondsSinceUnixEpoch()));
  const std::u16string terms =
      base::CollapseWhitespace(base::UTF8ToUTF16(query), false);
  if (!terms.empty()) {
    url = net::AppendOrReplaceQueryParameter(url, "q",
                                             base::UTF16ToUTF8(terms));
  }

  // The form Chromium posts (TemplateURLRef::EncodeFormData with the Google
  // engine's image_url_post_params): the picture as encoded_image, and its
  // size. No page address (image_url) and no source marker.
  const std::string boundary = net::GenerateMimeMultipartBoundary();
  const std::string size = base::StrCat(
      {base::NumberToString(width), ",", base::NumberToString(height)});
  std::string body;
  net::AddMultipartValueForUpload(
      "encoded_image", std::string(image.begin(), image.end()), boundary,
      "image/jpeg", &body);
  net::AddMultipartValueForUpload("original_width", base::NumberToString(width),
                                  boundary, std::string(), &body);
  net::AddMultipartValueForUpload("original_height",
                                  base::NumberToString(height), boundary,
                                  std::string(), &body);
  net::AddMultipartValueForUpload("processed_image_dimensions", size, boundary,
                                  std::string(), &body);
  net::AddMultipartFinalDelimiterForUpload(boundary, &body);

  content::OpenURLParams params(url, content::Referrer(),
                                ui::mojom::WindowOpenDisposition::kCurrentTab,
                                ui::PAGE_TRANSITION_GENERATED,
                                /*is_renderer_initiated=*/false);
  params.post_data = network::ResourceRequestBody::CreateFromCopyOfBytes(
      base::as_byte_span(body));
  params.extra_headers = base::StrCat(
      {net::HttpRequestHeaders::kContentType,
       ": multipart/form-data; boundary=", boundary, "\r\n"});
  // Reply before navigating: the navigation replaces this page and its
  // handler.
  std::move(callback).Run(true);
  web_contents_->OpenURL(params, /*navigation_handle_callback=*/{});
}

void OrbverseNtpHandler::QueryAutocomplete(const std::string& query) {
  autocomplete_query_ = query;
  const std::u16string text = base::UTF8ToUTF16(query);
  if (base::TrimWhitespace(text, base::TRIM_ALL).empty()) {
    StopAutocomplete();
    return;
  }
  if (!autocomplete_controller_) {
    // The address bar's sources minus the ones that make no sense under the
    // prompt box: search suggestions (SearchProvider respects the
    // "Improve searches and browsing" suggestions setting and the default
    // engine), history and bookmarks.
    autocomplete_controller_ = std::make_unique<AutocompleteController>(
        std::make_unique<ChromeAutocompleteProviderClient>(profile_),
        AutocompleteControllerConfig{
            .provider_types =
                static_cast<int>(AutocompleteProvider::Type::kSearch) |
                static_cast<int>(AutocompleteProvider::Type::kHistoryQuick) |
                static_cast<int>(AutocompleteProvider::Type::kHistoryUrl) |
                static_cast<int>(AutocompleteProvider::Type::kBookmark)});
    autocomplete_controller_->AddObserver(this);
  }
  AutocompleteInput input(text, metrics::OmniboxEventProto::NTP_REALBOX,
                          ChromeAutocompleteSchemeClassifier(profile_));
  input.set_prevent_inline_autocomplete(true);
  autocomplete_controller_->Start(input);
}

void OrbverseNtpHandler::StopAutocomplete() {
  if (autocomplete_controller_) {
    autocomplete_controller_->Stop(AutocompleteStopReason::kClobbered);
  }
}

void OrbverseNtpHandler::GetSearchEngineName(
    GetSearchEngineNameCallback callback) {
  std::u16string name;
  if (TemplateURLService* service =
          TemplateURLServiceFactory::GetForProfile(profile_)) {
    if (const TemplateURL* engine = service->GetDefaultSearchProvider()) {
      name = engine->short_name();
    }
  }
  std::move(callback).Run(base::UTF16ToUTF8(name));
}

void OrbverseNtpHandler::OnResultChanged(AutocompleteController* controller,
                                         bool default_match_changed) {
  std::vector<new_tab_page_third_party::mojom::OrbverseSuggestionPtr> rows;
  for (const AutocompleteMatch& match : controller->result()) {
    if (rows.size() >= static_cast<size_t>(kMaxSuggestions)) {
      break;
    }
    auto row = new_tab_page_third_party::mojom::OrbverseSuggestion::New();
    if (match.type == AutocompleteMatch::Type::kSearchWhatYouTyped ||
        match.type == AutocompleteMatch::Type::kUrlWhatYouTyped) {
      // The first row of the box already offers what was typed.
      continue;
    }
    if (AutocompleteMatch::IsSearchType(match.type)) {
      row->kind = "search";
      row->text = base::UTF16ToUTF8(match.contents);
    } else if (match.destination_url.SchemeIsHTTPOrHTTPS()) {
      row->kind = "history";
      row->title = base::UTF16ToUTF8(match.description);
      row->url = match.destination_url.spec();
    } else {
      continue;
    }
    rows.push_back(std::move(row));
  }
  page_->SuggestionsChanged(autocomplete_query_, std::move(rows));
}

void OrbverseNtpHandler::OpenUrl(const std::string& url) {
  const GURL target(url);
  if (target.is_valid() && target.SchemeIsHTTPOrHTTPS()) {
    Navigate(target);
  }
}

void OrbverseNtpHandler::Navigate(const GURL& url) {
  web_contents_->OpenURL(
      content::OpenURLParams(url, content::Referrer(),
                             ui::mojom::WindowOpenDisposition::kCurrentTab,
                             ui::PAGE_TRANSITION_GENERATED,
                             /*is_renderer_initiated=*/false),
      /*navigation_handle_callback=*/{});
}

void OrbverseNtpHandler::GetRecentlyClosed(
    GetRecentlyClosedCallback callback) {
  std::vector<new_tab_page_third_party::mojom::OrbverseClosedTabPtr> tabs;
  // Each address once, the most recently closed (entries are newest first);
  // the same page closed several times used to fill the list.
  std::set<GURL> seen_urls;
  sessions::TabRestoreService* service =
      TabRestoreServiceFactory::GetForProfile(profile_);
  if (service) {
    for (const auto& entry : service->entries()) {
      if (tabs.size() >= kMaxListRows) {
        break;
      }
      if (entry->type != sessions::tab_restore::Type::TAB) {
        continue;
      }
      const auto& tab = static_cast<const sessions::tab_restore::Tab&>(*entry);
      if (tab.navigations.empty()) {
        continue;
      }
      const sessions::SerializedNavigationEntry& nav =
          tab.navigations[tab.normalized_navigation_index()];
      if (!nav.virtual_url().SchemeIsHTTPOrHTTPS()) {
        continue;
      }
      if (!seen_urls.insert(nav.virtual_url().GetWithoutRef()).second) {
        continue;
      }
      auto row = new_tab_page_third_party::mojom::OrbverseClosedTab::New();
      row->session_id = entry->id.id();
      row->title = base::UTF16ToUTF8(nav.title());
      row->url = nav.virtual_url().spec();
      tabs.push_back(std::move(row));
    }
  }
  std::move(callback).Run(std::move(tabs));
}

void OrbverseNtpHandler::RestoreClosedTab(int32_t session_id) {
  sessions::TabRestoreService* service =
      TabRestoreServiceFactory::GetForProfile(profile_);
  if (!service) {
    return;
  }
  service->RestoreEntryById(
      BrowserLiveTabContext::FindContextForWebContents(web_contents_),
      SessionID::FromSerializedValue(session_id),
      ui::mojom::WindowOpenDisposition::kCurrentTab);
}

void OrbverseNtpHandler::GetSavedGroups(GetSavedGroupsCallback callback) {
  std::vector<new_tab_page_third_party::mojom::OrbverseSavedGroupPtr> groups;
  if (tab_groups::TabGroupSyncService* service =
          tab_groups::TabGroupSyncServiceFactory::GetForProfile(profile_)) {
    for (const tab_groups::SavedTabGroup& group : service->GetAllGroups()) {
      if (groups.size() >= kMaxListRows) {
        break;
      }
      if (group.saved_tabs().empty()) {
        continue;
      }
      auto row = new_tab_page_third_party::mojom::OrbverseSavedGroup::New();
      row->id = group.saved_guid().AsLowercaseString();
      row->title = base::UTF16ToUTF8(group.title());
      row->color = static_cast<int32_t>(group.color());
      row->tab_count = static_cast<int32_t>(group.saved_tabs().size());
      groups.push_back(std::move(row));
    }
  }
  std::move(callback).Run(std::move(groups));
}

void OrbverseNtpHandler::OpenSavedGroup(const std::string& id) {
  const base::Uuid uuid = base::Uuid::ParseLowercase(id);
  tab_groups::TabGroupSyncService* service =
      tab_groups::TabGroupSyncServiceFactory::GetForProfile(profile_);
  BrowserWindowInterface* browser = BrowserFor(web_contents_);
  if (!uuid.is_valid() || !service || !browser) {
    return;
  }
  const std::optional<tab_groups::SavedTabGroup> group =
      service->GetGroup(uuid);
  if (!group || group->saved_tabs().empty()) {
    return;
  }
  tab_groups::SavedTabGroupUtils::OpenSavedTabGroup(
      browser, group->saved_guid(),
      tab_groups::OpeningSource::kOpenedFromRevisitUi, service);
}

void OrbverseNtpHandler::GetShortcutSettings(
    GetShortcutSettingsCallback callback) {
  const PrefService* prefs = profile_->GetPrefs();
  std::move(callback).Run(
      prefs->GetBoolean(ntp_prefs::kNtpShortcutsVisible),
      prefs->GetBoolean(ntp_prefs::kNtpCustomLinksVisible));
}

void OrbverseNtpHandler::SetShortcutsVisible(bool visible) {
  // MostVisitedPrefObserver (new_tab_page_third_party_ui.cc) passes this on
  // to the shortcuts.
  profile_->GetPrefs()->SetBoolean(ntp_prefs::kNtpShortcutsVisible, visible);
}

void OrbverseNtpHandler::SetCustomLinksEnabled(bool enabled) {
  profile_->GetPrefs()->SetBoolean(ntp_prefs::kNtpCustomLinksVisible, enabled);
}

void OrbverseNtpHandler::SetPageSettings(
    new_tab_page_third_party::mojom::OrbversePageSettingsPtr settings) {
  if (!settings) {
    return;
  }
  PrefService* prefs = profile_->GetPrefs();
  prefs->SetBoolean(orbverse::ntp::kLogoVisible, settings->logo);
  prefs->SetBoolean(orbverse::ntp::kSearchBoxVisible, settings->search_box);
  prefs->SetBoolean(orbverse::ntp::kRecentlyClosedVisible,
                    settings->recently_closed);
  prefs->SetBoolean(orbverse::ntp::kTabGroupsVisible, settings->tab_groups);
  // Only the known names; anything else from the renderer is ignored.
  if (orbverse::ntp::IsValidBackground(settings->background)) {
    prefs->SetString(orbverse::ntp::kBackground, settings->background);
  }
  prefs->SetBoolean(orbverse::ntp::kLocalSettingsMigrated, true);
}

void OrbverseNtpHandler::OnPageSettingsPrefChanged() {
  const PrefService* prefs = profile_->GetPrefs();
  auto settings = new_tab_page_third_party::mojom::OrbversePageSettings::New();
  settings->logo = prefs->GetBoolean(orbverse::ntp::kLogoVisible);
  settings->search_box = prefs->GetBoolean(orbverse::ntp::kSearchBoxVisible);
  settings->recently_closed =
      prefs->GetBoolean(orbverse::ntp::kRecentlyClosedVisible);
  settings->tab_groups = prefs->GetBoolean(orbverse::ntp::kTabGroupsVisible);
  settings->background = prefs->GetString(orbverse::ntp::kBackground);
  page_->PageSettingsChanged(std::move(settings));
}

void OrbverseNtpHandler::OnShortcutPrefChanged() {
  const PrefService* prefs = profile_->GetPrefs();
  page_->ShortcutSettingsChanged(
      prefs->GetBoolean(ntp_prefs::kNtpShortcutsVisible),
      prefs->GetBoolean(ntp_prefs::kNtpCustomLinksVisible));
}

void OrbverseNtpHandler::OpenImport() {
  web_contents_->OpenURL(
      content::OpenURLParams(
          GURL(std::string(chrome::kChromeUISettingsURL) +
               chrome::kImportDataSubPage),
          content::Referrer(),
          ui::mojom::WindowOpenDisposition::kNewForegroundTab,
          ui::PAGE_TRANSITION_LINK, /*is_renderer_initiated=*/false),
      /*navigation_handle_callback=*/{});
}

void OrbverseNtpHandler::TabRestoreServiceChanged(
    sessions::TabRestoreService* service) {
  page_->ListsChanged();
}

void OrbverseNtpHandler::TabRestoreServiceDestroyed(
    sessions::TabRestoreService* service) {
  tab_restore_observation_.Reset();
}

void OrbverseNtpHandler::TabRestoreServiceLoaded(
    sessions::TabRestoreService* service) {
  page_->ListsChanged();
}
