// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_NEW_TAB_PAGE_THIRD_PARTY_ORBVERSE_NTP_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_NEW_TAB_PAGE_THIRD_PARTY_ORBVERSE_NTP_HANDLER_H_

#include <memory>
#include <string>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "chrome/browser/ui/webui/new_tab_page_third_party/new_tab_page_third_party.mojom.h"
#include "components/omnibox/browser/autocomplete_controller.h"
#include "components/prefs/pref_change_registrar.h"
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

// Data for the Orbverse new tab page (design/pictures/NewTab*.png): search
// with the default engine, local suggestions from history, recently closed
// tabs, saved tab groups and the shortcut switches. Everything is local to the
// profile; nothing here makes a network request (the search itself is a
// normal navigation to the engine's results page).
class OrbverseNtpHandler
    : public new_tab_page_third_party::mojom::OrbverseHandler,
      public sessions::TabRestoreServiceObserver,
      public AutocompleteController::Observer {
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
  void OpenTool(new_tab_page_third_party::mojom::OrbverseTool tool,
                const std::string& query) override;
  void SearchImageWithLens(const std::vector<uint8_t>& image,
                           int32_t width,
                           int32_t height,
                           const std::string& query,
                           SearchImageWithLensCallback callback) override;
  void QueryAutocomplete(const std::string& query) override;
  void StopAutocomplete() override;
  void GetSearchEngineName(GetSearchEngineNameCallback callback) override;
  void OpenUrl(const std::string& url) override;
  void GetRecentlyClosed(GetRecentlyClosedCallback callback) override;
  void RestoreClosedTab(int32_t session_id) override;
  void GetSavedGroups(GetSavedGroupsCallback callback) override;
  void OpenSavedGroup(const std::string& id) override;
  void GetShortcutSettings(GetShortcutSettingsCallback callback) override;
  void SetShortcutsVisible(bool visible) override;
  void SetCustomLinksEnabled(bool enabled) override;
  void OpenImport() override;
  void SetPageSettings(
      new_tab_page_third_party::mojom::OrbversePageSettingsPtr settings)
      override;

  // sessions::TabRestoreServiceObserver:
  void TabRestoreServiceChanged(sessions::TabRestoreService* service) override;
  void TabRestoreServiceDestroyed(
      sessions::TabRestoreService* service) override;
  void TabRestoreServiceLoaded(sessions::TabRestoreService* service) override;

  // AutocompleteController::Observer:
  void OnResultChanged(AutocompleteController* controller,
                       bool default_match_changed) override;

 private:
  void Navigate(const GURL& url);
  // Prefs of Settings > Appearance > New tab page changed: tell the page.
  void OnPageSettingsPrefChanged();
  void OnShortcutPrefChanged();

  raw_ptr<Profile> profile_;
  raw_ptr<content::WebContents> web_contents_;
  // Search suggestions (when the suggestions setting is on), history and
  // bookmarks, as the address bar would give them; created on first use.
  std::unique_ptr<AutocompleteController> autocomplete_controller_;
  std::string autocomplete_query_;
  base::ScopedObservation<sessions::TabRestoreService,
                          sessions::TabRestoreServiceObserver>
      tab_restore_observation_{this};
  PrefChangeRegistrar pref_change_registrar_;

  // Last so that the page is disconnected before the rest goes away.
  mojo::Remote<new_tab_page_third_party::mojom::OrbversePage> page_;
  mojo::Receiver<new_tab_page_third_party::mojom::OrbverseHandler> receiver_;

  base::WeakPtrFactory<OrbverseNtpHandler> weak_ptr_factory_{this};
};

#endif  // CHROME_BROWSER_UI_WEBUI_NEW_TAB_PAGE_THIRD_PARTY_ORBVERSE_NTP_HANDLER_H_
