// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/webui/orbverse/welcome/welcome_ui.h"

#include <memory>
#include <utility>

#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/webui/orbverse/welcome/welcome_handler.h"
#include "chrome/common/webui_url_constants.h"
#include "chrome/grit/generated_resources.h"
#include "chrome/grit/orbverse_welcome_resources.h"
#include "chrome/grit/orbverse_welcome_resources_map.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "content/public/common/url_constants.h"
#include "ui/base/webui/web_ui_util.h"
#include "ui/webui/webui_util.h"

namespace orbverse::welcome {

WelcomeUIConfig::WelcomeUIConfig()
    : DefaultWebUIConfig(content::kChromeUIScheme,
                         chrome::kChromeUIOrbverseWelcomeHost) {}

WelcomeUIConfig::~WelcomeUIConfig() = default;

bool WelcomeUIConfig::IsWebUIEnabled(
    content::BrowserContext* browser_context) {
  Profile* profile = Profile::FromBrowserContext(browser_context);
  return profile && !profile->IsSystemProfile();
}

WelcomeUI::WelcomeUI(content::WebUI* web_ui)
    : ui::MojoWebUIController(web_ui, /*enable_chrome_send=*/false) {
  content::WebUIDataSource* source = content::WebUIDataSource::CreateAndAdd(
      web_ui->GetWebContents()->GetBrowserContext(),
      chrome::kChromeUIOrbverseWelcomeHost);
  webui::SetupWebUIDataSource(source, kOrbverseWelcomeResources,
                              IDR_ORBVERSE_WELCOME_WELCOME_HTML);
  static constexpr webui::LocalizedString kStrings[] = {
      {"title", IDS_ORB_WELCOME_TITLE},
      {"makeItYours", IDS_ORB_WELCOME_MAKE_IT_YOURS},
      {"defaultBrowser", IDS_ORB_WELCOME_DEFAULT_BROWSER},
      {"makeDefault", IDS_ORB_DEFAULT_BROWSER_MAKE_DEFAULT},
      {"isDefault", IDS_ORB_WELCOME_IS_DEFAULT},
      {"settingsOpened", IDS_ORB_WELCOME_SETTINGS_OPENED},
      {"startBrowsing", IDS_ORB_WELCOME_START_BROWSING},
      {"adblock", IDS_ORB_WELCOME_ADBLOCK},
      {"adblockSublabel", IDS_ORB_WELCOME_ADBLOCK_SUBLABEL},
  };
  source->AddLocalizedStrings(kStrings);
}

WelcomeUI::~WelcomeUI() = default;

WEB_UI_CONTROLLER_TYPE_IMPL(WelcomeUI)

void WelcomeUI::BindInterface(
    mojo::PendingReceiver<mojom::PageHandlerFactory> receiver) {
  page_factory_receiver_.reset();
  page_factory_receiver_.Bind(std::move(receiver));
}

void WelcomeUI::CreatePageHandler(
    mojo::PendingReceiver<mojom::PageHandler> receiver) {
  page_handler_ = std::make_unique<WelcomePageHandler>(
      std::move(receiver), web_ui()->GetWebContents());
}

}  // namespace orbverse::welcome
