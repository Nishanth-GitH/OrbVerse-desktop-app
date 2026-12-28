// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_NEW_TAB_PAGE_THIRD_PARTY_ORBVERSE_NTP_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_NEW_TAB_PAGE_THIRD_PARTY_ORBVERSE_NTP_HANDLER_H_

#include <string>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "base/task/cancelable_task_tracker.h"
#include "chrome/browser/ui/webui/new_tab_page_third_party/new_tab_page_third_party.mojom.h"
#include "components/sessions/core/tab_restore_service.h"
#include "components/sessions/core/tab_restore_service_observer.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/pending_remote.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "mojo/public/cpp/bindings/remote.h"

class GURL;
class Profile;

namespace content {
class WebContents;
}  // namespace content

namespace history {
class QueryResults;
}  // namespace history

// Data for the Orbverse new tab page (design/pictures/NewTab*.png): search
// with the default engine, local suggestions from history, recently closed
// tabs, saved tab groups and the shortcut switches. Everything is local to the
// profile; nothing here makes a network request (the search itself is a
// normal navigation to the engine's results page).
class OrbverseNtpHandler
    : public new_tab_page_third_party::mojom::OrbverseHandler,
      public sessions::TabRestoreServiceObserver {
 public:
  OrbverseNtpHandler(
      mojo::PendingReceiver<new_tab_page_third_party::mojom::OrbverseHandler>
          pending_handler,
      mojo::PendingRemote<new_tab_page_third_party::mojom::OrbversePage>
          pending_page,
      Profile* profile,
      content::WebContents* web_contents);
  OrbverseNtpHandler(const OrbverseNtpHandler&) = delete;
  OrbverseNtpHandler& operator=(const OrbverseNtpHandler&) = delete;
  ~OrbverseNtpHandler() override;

  // new_tab_page_third_party::mojom::OrbverseHandler:
  void Search(const std::string& query, bool ai_mode) override;
  void GetSuggestions(const std::string& query,
                      GetSuggestionsCallback callback) override;
  void OpenUrl(const std::string& url) override;
  void GetRecentlyClosed(GetRecentlyClosedCallback callback) override;
  void RestoreClosedTab(int32_t session_id) override;
  void GetSavedGroups(GetSavedGroupsCallback callback) override;
  void OpenSavedGroup(const std::string& id) override;
  void GetShortcutSettings(GetShortcutSettingsCallback callback) override;
  void SetShortcutsVisible(bool visible) override;
  void SetCustomLinksEnabled(bool enabled) override;
  void OpenImport() override;

  // sessions::TabRestoreServiceObserver:
  void TabRestoreServiceChanged(sessions::TabRestoreService* service) override;
  void TabRestoreServiceDestroyed(
      sessions::TabRestoreService* service) override;
  void TabRestoreServiceLoaded(sessions::TabRestoreService* service) override;

 private:
  void Navigate(const GURL& url);
  void OnHistoryQueried(GetSuggestionsCallback callback,
                        history::QueryResults results);

  raw_ptr<Profile> profile_;
  raw_ptr<content::WebContents> web_contents_;
  base::CancelableTaskTracker history_tracker_;
  base::ScopedObservation<sessions::TabRestoreService,
                          sessions::TabRestoreServiceObserver>
      tab_restore_observation_{this};

  // Last so that the page is disconnected before the rest goes away.
  mojo::Remote<new_tab_page_third_party::mojom::OrbversePage> page_;
  mojo::Receiver<new_tab_page_third_party::mojom::OrbverseHandler> receiver_;

  base::WeakPtrFactory<OrbverseNtpHandler> weak_ptr_factory_{this};
};

#endif  // CHROME_BROWSER_UI_WEBUI_NEW_TAB_PAGE_THIRD_PARTY_ORBVERSE_NTP_HANDLER_H_
