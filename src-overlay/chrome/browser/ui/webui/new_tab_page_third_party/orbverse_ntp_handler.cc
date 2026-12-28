// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/webui/new_tab_page_third_party/orbverse_ntp_handler.h"

#include <optional>
#include <utility>

#include "base/functional/bind.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "base/uuid.h"
#include "chrome/browser/history/history_service_factory.h"
#include "chrome/browser/new_tab_page/prefs/ntp_pref_names.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/search_engines/template_url_service_factory.h"
#include "chrome/browser/sessions/tab_restore_service_factory.h"
#include "chrome/browser/tab_group_sync/tab_group_sync_service_factory.h"
#include "chrome/browser/ui/browser_live_tab_context.h"
#include "chrome/browser/ui/tabs/saved_tab_groups/saved_tab_group_utils.h"
#include "chrome/browser/ui/webui/webui_embedding_context.h"
#include "chrome/common/webui_url_constants.h"
#include "components/history/core/browser/history_service.h"
#include "components/history/core/browser/history_types.h"
#include "components/keyed_service/core/service_access_type.h"
#include "components/prefs/pref_service.h"
#include "components/saved_tab_groups/public/saved_tab_group.h"
#include "components/saved_tab_groups/public/tab_group_sync_service.h"
#include "components/saved_tab_groups/public/types.h"
#include "components/search_engines/search_engine_type.h"
#include "components/search_engines/template_url.h"
#include "components/search_engines/template_url_service.h"
#include "components/sessions/core/session_id.h"
#include "components/sessions/core/tab_restore_types.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/page_navigator.h"
#include "content/public/browser/web_contents.h"
#include "net/base/url_util.h"
#include "ui/base/mojom/window_open_disposition.mojom-shared.h"
#include "ui/base/page_transition_types.h"
#include "url/gurl.h"
#include "url/url_constants.h"

namespace {

// Rows in "Recently closed" and "Tab groups" (design/source/src/newtab.js
// shows at most four of each).
constexpr size_t kMaxListRows = 4;
// Suggestions under the search box.
constexpr int kMaxSuggestions = 6;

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
}

OrbverseNtpHandler::~OrbverseNtpHandler() = default;

void OrbverseNtpHandler::Search(const std::string& query, bool ai_mode) {
  const std::u16string terms =
      base::CollapseWhitespace(base::UTF8ToUTF16(query), false);
  if (terms.empty()) {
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
  GURL url(engine->url_ref().ReplaceSearchTerms(
      TemplateURLRef::SearchTermsArgs(terms), service->search_terms_data()));
  // AI mode: Google's AI Mode is its results page with udm=50. Other
  // engines have no such page here, so they get their normal results.
  if (ai_mode && url.is_valid() &&
      engine->GetEngineType(service->search_terms_data()) ==
          SEARCH_ENGINE_GOOGLE) {
    url = net::AppendOrReplaceQueryParameter(url, "udm", "50");
  }
  if (url.is_valid()) {
    Navigate(url);
  }
}

void OrbverseNtpHandler::GetSuggestions(const std::string& query,
                                        GetSuggestionsCallback callback) {
  history::HistoryService* history = HistoryServiceFactory::GetForProfile(
      profile_, ServiceAccessType::EXPLICIT_ACCESS);
  const std::u16string text =
      base::CollapseWhitespace(base::UTF8ToUTF16(query), false);
  if (!history || text.empty()) {
    std::move(callback).Run({});
    return;
  }
  history::QueryOptions options;
  options.max_count = kMaxSuggestions;
  options.duplicate_policy = history::QueryOptions::REMOVE_ALL_DUPLICATES;
  history_tracker_.TryCancelAll();
  history->QueryHistory(
      text, options,
      base::BindOnce(&OrbverseNtpHandler::OnHistoryQueried,
                     weak_ptr_factory_.GetWeakPtr(), std::move(callback)),
      &history_tracker_);
}

void OrbverseNtpHandler::OnHistoryQueried(GetSuggestionsCallback callback,
                                          history::QueryResults results) {
  std::vector<new_tab_page_third_party::mojom::OrbverseSuggestionPtr> rows;
  for (const history::URLResult& result : results) {
    if (!result.url().SchemeIsHTTPOrHTTPS()) {
      continue;
    }
    auto row = new_tab_page_third_party::mojom::OrbverseSuggestion::New();
    row->title = base::UTF16ToUTF8(result.title());
    row->url = result.url().spec();
    rows.push_back(std::move(row));
  }
  std::move(callback).Run(std::move(rows));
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
