// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/webui/orbverse/profiles/profiles_ui.h"

#include <utility>

#include "base/check.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/webui/orbverse/profiles/profiles_page_handler.h"
#include "chrome/common/webui_url_constants.h"
#include "chrome/grit/generated_resources.h"
#include "chrome/grit/orbverse_profiles_resources.h"
#include "chrome/grit/orbverse_profiles_resources_map.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "content/public/common/url_constants.h"
#include "ui/base/webui/web_ui_util.h"
#include "ui/webui/webui_util.h"

namespace orbverse::profiles {

ProfilesUIConfig::ProfilesUIConfig()
    : DefaultWebUIConfig(content::kChromeUIScheme,
                         chrome::kChromeUIOrbverseProfilesHost) {}

ProfilesUIConfig::~ProfilesUIConfig() = default;

bool ProfilesUIConfig::IsWebUIEnabled(
    content::BrowserContext* browser_context) {
  Profile* profile = Profile::FromBrowserContext(browser_context);
  return profile && !profile->IsGuestSession() && !profile->IsSystemProfile();
}

ProfilesUI::ProfilesUI(content::WebUI* web_ui)
    : ui::MojoWebUIController(web_ui, /*enable_chrome_send=*/false) {
  content::WebUIDataSource* source = content::WebUIDataSource::CreateAndAdd(
      web_ui->GetWebContents()->GetBrowserContext(),
      chrome::kChromeUIOrbverseProfilesHost);
  webui::SetupWebUIDataSource(source, kOrbverseProfilesResources,
                              IDR_ORBVERSE_PROFILES_PROFILES_HTML);
  static constexpr webui::LocalizedString kStrings[] = {
      {"title", IDS_ORB_PROFILES_TITLE},
      {"addProfile", IDS_ORB_PROFILES_ADD},
      {"current", IDS_ORB_ROW_CURRENT},
      {"open", IDS_ORB_ROW_OPEN},
      {"openAria", IDS_ORB_ROW_OPEN_ARIA},
      {"deleteAria", IDS_ORB_ROW_DELETE_ARIA},
      {"renameAria", IDS_ORB_ROW_RENAME_ARIA},
      {"nameLabel", IDS_ORB_PROFILES_NAME_LABEL},
      {"showPicker", IDS_ORB_PROFILES_SHOW_PICKER},
      {"localNote", IDS_ORB_PROFILES_LOCAL_NOTE},
      {"deleteTitle", IDS_ORB_PROFILES_DELETE_TITLE},
      {"deleteBody", IDS_ORB_PROFILES_DELETE_BODY},
      {"deleteButton", IDS_ORB_DELETE},
      {"cancel", IDS_ORB_CANCEL},
  };
  source->AddLocalizedStrings(kStrings);
}

ProfilesUI::~ProfilesUI() = default;

WEB_UI_CONTROLLER_TYPE_IMPL(ProfilesUI)

void ProfilesUI::BindInterface(
    mojo::PendingReceiver<mojom::PageHandlerFactory> receiver) {
  page_factory_receiver_.reset();
  page_factory_receiver_.Bind(std::move(receiver));
}

void ProfilesUI::CreatePageHandler(
    mojo::PendingRemote<mojom::Page> page,
    mojo::PendingReceiver<mojom::PageHandler> receiver) {
  CHECK(page);
  page_handler_ = std::make_unique<ProfilesPageHandler>(
      std::move(receiver), std::move(page), Profile::FromWebUI(web_ui()));
}

}  // namespace orbverse::profiles
