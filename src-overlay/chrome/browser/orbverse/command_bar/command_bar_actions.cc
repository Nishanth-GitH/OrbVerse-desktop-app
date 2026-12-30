// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/command_bar/command_bar_actions.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "base/time/time.h"
#include "chrome/app/chrome_command_ids.h"
#include "chrome/app/vector_icons/vector_icons.h"
#include "chrome/browser/content_settings/host_content_settings_map_factory.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "chrome/browser/orbverse/security/forget_on_close/forget_on_close.h"
#include "chrome/browser/orbverse/speed/keep_awake.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/themes/theme_service.h"
#include "chrome/browser/themes/theme_service_factory.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/tabs/vertical_tab_strip_state_controller.h"
#include "chrome/grit/generated_resources.h"
#include "components/content_settings/core/browser/host_content_settings_map.h"
#include "components/content_settings/core/common/content_settings.h"
#include "components/content_settings/core/common/content_settings_pattern.h"
#include "components/content_settings/core/common/content_settings_types.h"
#include "components/tabs/public/tab_interface.h"
#include "components/vector_icons/vector_icons.h"
#include "content/public/browser/browser_context.h"
#include "content/public/browser/browsing_data_filter_builder.h"
#include "content/public/browser/browsing_data_remover.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/reload_type.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/l10n/l10n_util.h"
#include "url/gurl.h"

namespace orbverse::command_bar {

namespace {

// clang-format off
// Order = order within the Actions section when scores tie.
//
// Screenshot rows (lane C, extras/0041, docs/FEATURES-EXTRAS-PLAN.md 4):
// IDC_ORB_SCREENSHOT 55660 (capture bar, Ctrl+Shift+S) and the three direct
// modes 55661-55663. kCommand rows: IsActionAvailable() follows the
// commands' enabled state (off under the DisableScreenshots policy).
const Action kActions[] = {
    {"new_tab", IDS_ORBVERSE_CMDBAR_ACTION_NEW_TAB, 0, "open blank page",
     &vector_icons::kOrbversePlusIcon, ActionHandler::kCommand, IDC_NEW_TAB},
    {"new_window", IDS_ORBVERSE_CMDBAR_ACTION_NEW_WINDOW, 0, "open",
     &vector_icons::kOrbverseAppWindowIcon, ActionHandler::kCommand,
     IDC_NEW_WINDOW},
    {"new_private_window", IDS_ORBVERSE_CMDBAR_ACTION_NEW_PRIVATE_WINDOW, 0,
     "incognito private secret", &vector_icons::kOrbverseHatGlassesIcon,
     ActionHandler::kCommand, IDC_NEW_INCOGNITO_WINDOW},
    {"reopen_closed_tab", IDS_ORBVERSE_CMDBAR_ACTION_REOPEN_TAB, 0,
     "restore undo closed", &vector_icons::kOrbverseRotateCwIcon,
     ActionHandler::kCommand, IDC_RESTORE_TAB},
    {"close_tab", IDS_ORBVERSE_CMDBAR_ACTION_CLOSE_TAB, 0, "",
     &vector_icons::kOrbverseXIcon, ActionHandler::kCommand, IDC_CLOSE_TAB},
    {"close_other_tabs", IDS_ORBVERSE_CMDBAR_ACTION_CLOSE_OTHER_TABS, 0, "",
     &vector_icons::kOrbverseXIcon, ActionHandler::kCommand,
     IDC_WINDOW_CLOSE_OTHER_TABS},
    {"close_tabs_to_right", IDS_ORBVERSE_CMDBAR_ACTION_CLOSE_TABS_RIGHT, 0, "",
     &vector_icons::kOrbverseXIcon, ActionHandler::kCommand,
     IDC_WINDOW_CLOSE_TABS_TO_RIGHT},
    {"duplicate_tab", IDS_ORBVERSE_CMDBAR_ACTION_DUPLICATE_TAB, 0,
     "copy clone", &vector_icons::kOrbverseCopyIcon, ActionHandler::kCommand,
     IDC_DUPLICATE_TAB},
    {"pin_tab", IDS_ORBVERSE_CMDBAR_ACTION_PIN_TAB,
     IDS_ORBVERSE_CMDBAR_ACTION_UNPIN_TAB, "pinned",
     &vector_icons::kOrbverseListTreeIcon, ActionHandler::kCommand,
     IDC_WINDOW_PIN_TAB},
    {"mute_site", IDS_ORBVERSE_CMDBAR_ACTION_MUTE_SITE,
     IDS_ORBVERSE_CMDBAR_ACTION_UNMUTE_SITE, "sound audio silence quiet",
     &vector_icons::kOrbverseMinusIcon, ActionHandler::kCommand,
     IDC_WINDOW_MUTE_SITE},
    {"bookmark_tab", IDS_ORBVERSE_CMDBAR_ACTION_BOOKMARK_TAB, 0,
     "star favourite favorite save", &vector_icons::kOrbverseStarIcon,
     ActionHandler::kCommand, IDC_BOOKMARK_THIS_TAB},
    {"clear_browsing_data", IDS_ORBVERSE_CMDBAR_ACTION_CLEAR_BROWSING_DATA, 0,
     "delete erase history cookies cache", &vector_icons::kOrbverseTrash2Icon,
     ActionHandler::kCommand, IDC_CLEAR_BROWSING_DATA},
    {"clear_site_data", IDS_ORBVERSE_CMDBAR_ACTION_CLEAR_SITE_DATA, 0,
     "delete erase cookies storage cache reset",
     &vector_icons::kOrbverseTrash2Icon, ActionHandler::kClearSiteData, 0},
    {"site_protections", IDS_ORBVERSE_CMDBAR_ACTION_PROTECTIONS_OFF,
     IDS_ORBVERSE_CMDBAR_ACTION_PROTECTIONS_ON,
     "shield ads trackers adblock block allow",
     &vector_icons::kOrbverseLockIcon, ActionHandler::kCommand,
     IDC_ORB_TOGGLE_SITE_PROTECTIONS},
    {"forget_site", IDS_ORBVERSE_CMDBAR_ACTION_FORGET_SITE,
     IDS_ORBVERSE_CMDBAR_ACTION_STOP_FORGETTING_SITE,
     "delete cookies close exit", &vector_icons::kOrbverseLogOutIcon,
     ActionHandler::kForgetSite, 0},
    {"keep_awake", IDS_ORBVERSE_CMDBAR_ACTION_KEEP_AWAKE,
     IDS_ORBVERSE_CMDBAR_ACTION_LET_SLEEP, "sleep memory saver active discard",
     &vector_icons::kOrbverseActivityIcon, ActionHandler::kKeepAwake, 0},
    {"new_workspace", IDS_ORBVERSE_CMDBAR_ACTION_NEW_WORKSPACE, 0, "space",
     &vector_icons::kOrbverseLayersIcon, ActionHandler::kCommand,
     IDC_ORB_WORKSPACE_NEW},
    {"manage_workspaces", IDS_ORBVERSE_CMDBAR_ACTION_MANAGE_WORKSPACES, 0,
     "spaces edit", &vector_icons::kOrbverseLayersIcon,
     ActionHandler::kCommand, IDC_ORB_WORKSPACES_MANAGE},
    {"next_workspace", IDS_ORBVERSE_CMDBAR_ACTION_NEXT_WORKSPACE, 0,
     "switch space", &vector_icons::kOrbverseArrowRightIcon,
     ActionHandler::kCommand, IDC_ORB_WORKSPACE_NEXT},
    {"split_view", IDS_ORBVERSE_CMDBAR_ACTION_SPLIT_VIEW, 0,
     "side by side two tabs", &vector_icons::kOrbverseColumns2Icon,
     ActionHandler::kCommand, IDC_NEW_SPLIT_TAB},
    // Split view actions (lane B, extras/0020): shown only while the active
    // tab is split.
    {"split_swap", IDS_ORBVERSE_SPLIT_ACTION_SWAP, 0,
     "split reverse switch sides", &vector_icons::kOrbverseArrowLeftRightIcon,
     ActionHandler::kCommand, IDC_ORB_SPLIT_SWAP},
    {"split_separate", IDS_ORBVERSE_SPLIT_ACTION_SEPARATE, 0,
     "split unsplit end", &vector_icons::kOrbverseAppWindowIcon,
     ActionHandler::kCommand, IDC_ORB_SPLIT_SEPARATE},
    {"split_close_other_side", IDS_ORBVERSE_SPLIT_ACTION_CLOSE_OTHER_SIDE, 0,
     "split close", &vector_icons::kOrbverseXIcon, ActionHandler::kCommand,
     IDC_ORB_SPLIT_CLOSE_OTHER_SIDE},
    {"split_focus_other_side", IDS_ORBVERSE_SPLIT_ACTION_FOCUS_OTHER_SIDE, 0,
     "split switch focus", &vector_icons::kOrbverseColumns2Icon,
     ActionHandler::kCommand, IDC_ORB_SPLIT_FOCUS_OTHER_SIDE},
    {"split_equal_sizes", IDS_ORBVERSE_SPLIT_ACTION_EQUAL_SIZES, 0,
     "split resize half even", &vector_icons::kOrbverseFoldHorizontalIcon,
     ActionHandler::kCommand, IDC_ORB_SPLIT_EQUAL_SIZES},
    {"reading_mode", IDS_ORBVERSE_CMDBAR_ACTION_READING_MODE, 0,
     "reader article read", &vector_icons::kOrbverseBookOpenIcon,
     ActionHandler::kCommand, IDC_SHOW_READING_MODE_KEYBOARD},
    {"take_screenshot", IDS_ORBVERSE_CMDBAR_ACTION_SCREENSHOT, 0,
     "screenshot capture snip picture image copy save",
     &vector_icons::kOrbverseCameraIcon, ActionHandler::kCommand,
     IDC_ORB_SCREENSHOT},
    {"screenshot_visible", IDS_ORBVERSE_CMDBAR_ACTION_SCREENSHOT_VISIBLE, 0,
     "screenshot capture snip visible area window",
     &vector_icons::kOrbverseAppWindowIcon, ActionHandler::kCommand,
     IDC_ORB_SCREENSHOT_VISIBLE},
    {"screenshot_full_page", IDS_ORBVERSE_CMDBAR_ACTION_SCREENSHOT_FULL_PAGE,
     0, "screenshot capture snip full whole page long scrolling",
     &vector_icons::kOrbverseScrollTextIcon, ActionHandler::kCommand,
     IDC_ORB_SCREENSHOT_FULL_PAGE},
    {"screenshot_selection", IDS_ORBVERSE_CMDBAR_ACTION_SCREENSHOT_SELECTION,
     0, "screenshot capture snip selection region area crop",
     &vector_icons::kOrbverseSquareDashedMousePointerIcon,
     ActionHandler::kCommand, IDC_ORB_SCREENSHOT_SELECTION},
    {"search_tabs", IDS_ORBVERSE_CMDBAR_ACTION_SEARCH_TABS, 0, "find list",
     &vector_icons::kOrbverseListTreeIcon, ActionHandler::kCommand,
     IDC_TAB_SEARCH},
    {"show_history", IDS_ORBVERSE_CMDBAR_ACTION_HISTORY, 0, "visited",
     &vector_icons::kOrbverseHistoryIcon, ActionHandler::kCommand,
     IDC_SHOW_HISTORY},
    // Tab archive (docs/TAB-ARCHIVE.md, patch archive/0003): enabled in
    // normal windows of regular profiles only.
    {"open_tab_archive", IDS_ORB_TAB_ARCHIVE_CMDBAR, 0,
     "archived idle closed tabs restore reopen",
     &vector_icons::kOrbverseArchiveIcon, ActionHandler::kCommand,
     IDC_ORB_TAB_ARCHIVE},
    {"show_downloads", IDS_ORBVERSE_CMDBAR_ACTION_DOWNLOADS, 0, "files",
     &vector_icons::kOrbverseDownloadIcon, ActionHandler::kCommand,
     IDC_SHOW_DOWNLOADS},
    {"show_bookmarks", IDS_ORBVERSE_CMDBAR_ACTION_BOOKMARKS, 0,
     "favourites favorites manager", &vector_icons::kOrbverseBookmarkIcon,
     ActionHandler::kCommand, IDC_SHOW_BOOKMARK_MANAGER},
    {"show_passwords", IDS_ORBVERSE_CMDBAR_ACTION_PASSWORDS, 0,
     "password manager logins keys", &vector_icons::kOrbverseKeyRoundIcon,
     ActionHandler::kCommand, IDC_SHOW_PASSWORD_MANAGER},
    {"manage_extensions", IDS_ORBVERSE_CMDBAR_ACTION_EXTENSIONS, 0,
     "addons add-ons plugins", &vector_icons::kOrbversePuzzleIcon,
     ActionHandler::kCommand, IDC_MANAGE_EXTENSIONS},
    {"open_settings", IDS_ORBVERSE_CMDBAR_ACTION_SETTINGS, 0,
     "preferences options", &vector_icons::kOrbverseSettingsIcon,
     ActionHandler::kCommand, IDC_OPTIONS},
    {"task_manager", IDS_ORBVERSE_CMDBAR_ACTION_TASK_MANAGER, 0,
     "processes memory cpu", &vector_icons::kOrbverseActivityIcon,
     ActionHandler::kCommand, IDC_TASK_MANAGER},
    {"zoom_in", IDS_ORBVERSE_CMDBAR_ACTION_ZOOM_IN, 0, "bigger larger",
     &vector_icons::kOrbverseZoomInIcon, ActionHandler::kCommand,
     IDC_ZOOM_PLUS},
    {"zoom_out", IDS_ORBVERSE_CMDBAR_ACTION_ZOOM_OUT, 0, "smaller",
     &vector_icons::kOrbverseMinusIcon, ActionHandler::kCommand,
     IDC_ZOOM_MINUS},
    {"zoom_reset", IDS_ORBVERSE_CMDBAR_ACTION_ZOOM_RESET, 0,
     "actual size 100 normal", &vector_icons::kOrbverseZoomInIcon,
     ActionHandler::kCommand, IDC_ZOOM_NORMAL},
    {"find", IDS_ORBVERSE_CMDBAR_ACTION_FIND, 0, "search text",
     &vector_icons::kOrbverseSearchIcon, ActionHandler::kCommand, IDC_FIND},
    {"print", IDS_ORBVERSE_CMDBAR_ACTION_PRINT, 0, "pdf paper",
     &vector_icons::kOrbversePrinterIcon, ActionHandler::kCommand, IDC_PRINT},
    {"fullscreen", IDS_ORBVERSE_CMDBAR_ACTION_FULLSCREEN, 0, "f11 maximise",
     &vector_icons::kOrbverseMaximizeIcon, ActionHandler::kCommand,
     IDC_FULLSCREEN},
    {"developer_tools", IDS_ORBVERSE_CMDBAR_ACTION_DEVTOOLS, 0,
     "inspect console devtools", &vector_icons::kOrbverseTerminalIcon,
     ActionHandler::kCommand, IDC_DEV_TOOLS_TOGGLE},
    {"theme_dark", IDS_ORBVERSE_CMDBAR_ACTION_THEME_DARK, 0,
     "dark mode night appearance theme", &kOrbverseMoonIcon,
     ActionHandler::kThemeDark, 0},
    {"theme_light", IDS_ORBVERSE_CMDBAR_ACTION_THEME_LIGHT, 0,
     "light mode day appearance theme", &kOrbverseMoonIcon,
     ActionHandler::kThemeLight, 0},
    {"theme_system", IDS_ORBVERSE_CMDBAR_ACTION_THEME_SYSTEM, 0,
     "system auto automatic appearance theme dark light", &kOrbverseMoonIcon,
     ActionHandler::kThemeSystem, 0},
    {"vertical_tabs", IDS_ORBVERSE_CMDBAR_ACTION_TABS_ON_SIDE,
     IDS_ORBVERSE_CMDBAR_ACTION_TABS_ON_TOP, "vertical sidebar horizontal",
     &vector_icons::kOrbversePanelLeftIcon, ActionHandler::kCommand,
     IDC_TOGGLE_VERTICAL_TABS},
};
// clang-format on

// Empty state "suggested" rows (plan 1.2). Lane C adds "take_screenshot".
constexpr const char* kSuggestedActionIds[] = {"split_view", "reading_mode",
                                               "take_screenshot"};

content::WebContents* ActiveContents(BrowserWindowInterface* browser) {
  TabStripModel* model = browser ? browser->GetTabStripModel() : nullptr;
  return model ? model->GetActiveWebContents() : nullptr;
}

GURL ActiveUrl(BrowserWindowInterface* browser) {
  content::WebContents* contents = ActiveContents(browser);
  return contents ? contents->GetLastCommittedURL() : GURL();
}

bool IsWebPage(const GURL& url) {
  return url.is_valid() && url.SchemeIsHTTPOrHTTPS() && !url.host().empty();
}

ThemeService* GetThemeService(BrowserWindowInterface* browser) {
  Profile* profile = browser ? browser->GetProfile() : nullptr;
  return profile ? ThemeServiceFactory::GetForProfile(profile) : nullptr;
}

std::optional<ThemeService::BrowserColorScheme> SchemeFor(
    ActionHandler handler) {
  switch (handler) {
    case ActionHandler::kThemeDark:
      return ThemeService::BrowserColorScheme::kDark;
    case ActionHandler::kThemeLight:
      return ThemeService::BrowserColorScheme::kLight;
    case ActionHandler::kThemeSystem:
      return ThemeService::BrowserColorScheme::kSystem;
    default:
      return std::nullopt;
  }
}

// Same as the page-info "Forget this site when I close it" row
// (orbverse_forget_site_row_view.cc): the site's cookies also become
// "delete when Orbverse closes", so a browser exit forgets it too.
void SetCookiesSessionOnly(content::BrowserContext* context,
                           const GURL& url,
                           bool session_only) {
  HostContentSettingsMap* map =
      HostContentSettingsMapFactory::GetForProfile(context);
  const std::string site = orbverse::protections::GetSiteKey(url);
  if (!map || site.empty()) {
    return;
  }
  ContentSettingsPattern pattern =
      ContentSettingsPattern::FromString("[*.]" + site);
  if (!pattern.IsValid()) {
    pattern = ContentSettingsPattern::FromString(site);
  }
  if (!pattern.IsValid()) {
    return;
  }
  if (!session_only &&
      map->GetContentSetting(url, url, ContentSettingsType::COOKIES) !=
          CONTENT_SETTING_SESSION_ONLY) {
    return;  // The user chose something else since; leave it.
  }
  map->SetContentSettingCustomScope(
      pattern, ContentSettingsPattern::Wildcard(), ContentSettingsType::COOKIES,
      session_only ? CONTENT_SETTING_SESSION_ONLY : CONTENT_SETTING_DEFAULT);
}

// Reloads the tab once the site's data is gone, then deletes itself.
class ReloadWhenRemoved : public content::BrowsingDataRemover::Observer {
 public:
  ReloadWhenRemoved(content::BrowsingDataRemover* remover,
                    base::WeakPtr<content::WebContents> contents)
      : contents_(std::move(contents)) {
    observation_.Observe(remover);
  }
  ReloadWhenRemoved(const ReloadWhenRemoved&) = delete;
  ReloadWhenRemoved& operator=(const ReloadWhenRemoved&) = delete;
  ~ReloadWhenRemoved() override = default;

  // content::BrowsingDataRemover::Observer:
  void OnBrowsingDataRemoverDone(uint64_t failed_data_types) override {
    if (contents_) {
      contents_->GetController().Reload(content::ReloadType::NORMAL,
                                        /*check_for_repost=*/true);
    }
    delete this;
  }

 private:
  base::WeakPtr<content::WebContents> contents_;
  base::ScopedObservation<content::BrowsingDataRemover,
                          content::BrowsingDataRemover::Observer>
      observation_{this};
};

void ClearSiteData(BrowserWindowInterface* browser) {
  content::WebContents* contents = ActiveContents(browser);
  if (!contents) {
    return;
  }
  const std::string site =
      orbverse::protections::GetSiteKey(contents->GetLastCommittedURL());
  if (site.empty()) {
    return;
  }
  content::BrowsingDataRemover* remover =
      contents->GetBrowserContext()->GetBrowsingDataRemover();
  auto filter = content::BrowsingDataFilterBuilder::Create(
      content::BrowsingDataFilterBuilder::Mode::kDelete);
  filter->AddRegisterableDomain(site);
  // Owned by itself until the removal finishes.
  auto* observer = new ReloadWhenRemoved(remover, contents->GetWeakPtr());
  remover->RemoveWithFilterAndReply(
      base::Time(), base::Time::Max(),
      content::BrowsingDataRemover::DATA_TYPE_COOKIES |
          content::BrowsingDataRemover::DATA_TYPE_DOM_STORAGE |
          content::BrowsingDataRemover::DATA_TYPE_CACHE,
      content::BrowsingDataRemover::ORIGIN_TYPE_UNPROTECTED_WEB |
          content::BrowsingDataRemover::ORIGIN_TYPE_PROTECTED_WEB,
      std::move(filter), observer);
}

// Whether the action's alternate label applies (see Action::alt_label_id).
bool IsAltState(const Action& action, BrowserWindowInterface* browser) {
  content::WebContents* contents = ActiveContents(browser);
  Profile* profile = browser->GetProfile();
  const GURL url = ActiveUrl(browser);
  switch (action.handler) {
    case ActionHandler::kForgetSite:
      return orbverse::security::forget_on_close::IsEnabledForSite(profile,
                                                                   url);
    case ActionHandler::kKeepAwake:
      return orbverse::speed::IsSiteKeptAwake(profile, url);
    case ActionHandler::kCommand:
      break;
    default:
      return false;
  }
  switch (action.command_id) {
    case IDC_WINDOW_PIN_TAB: {
      TabStripModel* model = browser->GetTabStripModel();
      return model && model->active_index() != TabStripModel::kNoTab &&
             model->IsTabPinned(model->active_index());
    }
    case IDC_WINDOW_MUTE_SITE:
      return contents && contents->IsAudioMuted();
    case IDC_ORB_TOGGLE_SITE_PROTECTIONS:
      return IsWebPage(url) &&
             !orbverse::protections::IsEnabled(profile, url);
    case IDC_TOGGLE_VERTICAL_TABS: {
      auto* controller = tabs::VerticalTabStripStateController::From(browser);
      return controller && controller->ShouldDisplayVerticalTabs();
    }
    default:
      return false;
  }
}

}  // namespace

base::span<const Action> GetActions() {
  return kActions;
}

const Action* FindAction(std::string_view id) {
  for (const Action& action : kActions) {
    if (id == action.id) {
      return &action;
    }
  }
  return nullptr;
}

base::span<const char* const> GetSuggestedActionIds() {
  return kSuggestedActionIds;
}

bool IsActionAvailable(const Action& action, BrowserWindowInterface* browser) {
  if (!browser || !browser->GetProfile()) {
    return false;
  }
  Profile* profile = browser->GetProfile();
  const GURL url = ActiveUrl(browser);
  switch (action.handler) {
    case ActionHandler::kClearSiteData:
      return IsWebPage(url);
    case ActionHandler::kForgetSite:
      // Private windows forget everything anyway (security/0025).
      return IsWebPage(url) && !profile->IsOffTheRecord();
    case ActionHandler::kKeepAwake:
      return orbverse::speed::CanKeepSiteAwake(profile, url);
    case ActionHandler::kThemeDark:
    case ActionHandler::kThemeLight:
    case ActionHandler::kThemeSystem: {
      // The mode in use is not offered again.
      ThemeService* themes = GetThemeService(browser);
      return themes &&
             themes->GetBrowserColorScheme() != *SchemeFor(action.handler);
    }
    case ActionHandler::kCommand:
      break;
  }
  if (!chrome::IsCommandEnabled(browser, action.command_id)) {
    return false;
  }
  switch (action.command_id) {
    case IDC_NEW_SPLIT_TAB: {
      // The command does nothing on a tab that is already split.
      TabStripModel* model = browser->GetTabStripModel();
      tabs::TabInterface* tab = model ? model->GetActiveTab() : nullptr;
      return tab && !tab->IsSplit();
    }
    case IDC_ORB_SPLIT_SWAP:
    case IDC_ORB_SPLIT_SEPARATE:
    case IDC_ORB_SPLIT_CLOSE_OTHER_SIDE:
    case IDC_ORB_SPLIT_FOCUS_OTHER_SIDE:
    case IDC_ORB_SPLIT_EQUAL_SIZES: {
      TabStripModel* model = browser->GetTabStripModel();
      tabs::TabInterface* tab = model ? model->GetActiveTab() : nullptr;
      return tab && tab->IsSplit();
    }
    case IDC_ORB_TOGGLE_SITE_PROTECTIONS:
      return IsWebPage(url);
    case IDC_WINDOW_MUTE_SITE:
    case IDC_WINDOW_PIN_TAB:
      return ActiveContents(browser) != nullptr;
    case IDC_TOGGLE_VERTICAL_TABS:
      return tabs::VerticalTabStripStateController::From(browser) != nullptr;
    default:
      return true;
  }
}

std::u16string GetActionLabel(const Action& action,
                              BrowserWindowInterface* browser) {
  if (action.alt_label_id && browser && IsAltState(action, browser)) {
    return l10n_util::GetStringUTF16(action.alt_label_id);
  }
  return l10n_util::GetStringUTF16(action.label_id);
}

void RunAction(const Action& action, BrowserWindowInterface* browser) {
  if (!IsActionAvailable(action, browser)) {
    return;
  }
  switch (action.handler) {
    case ActionHandler::kCommand:
      chrome::ExecuteCommand(browser, action.command_id);
      return;
    case ActionHandler::kClearSiteData:
      ClearSiteData(browser);
      return;
    case ActionHandler::kForgetSite: {
      content::WebContents* contents = ActiveContents(browser);
      const GURL url = contents->GetLastCommittedURL();
      content::BrowserContext* context = contents->GetBrowserContext();
      const bool enable =
          !orbverse::security::forget_on_close::IsEnabledForSite(context, url);
      orbverse::security::forget_on_close::SetEnabledForSite(context, url,
                                                             enable);
      SetCookiesSessionOnly(context, url, enable);
      return;
    }
    case ActionHandler::kKeepAwake: {
      Profile* profile = browser->GetProfile();
      const GURL url = ActiveUrl(browser);
      orbverse::speed::SetSiteKeptAwake(
          profile, url, !orbverse::speed::IsSiteKeptAwake(profile, url));
      return;
    }
    case ActionHandler::kThemeDark:
    case ActionHandler::kThemeLight:
    case ActionHandler::kThemeSystem:
      if (ThemeService* themes = GetThemeService(browser)) {
        themes->SetBrowserColorScheme(*SchemeFor(action.handler));
      }
      return;
  }
}

}  // namespace orbverse::command_bar
