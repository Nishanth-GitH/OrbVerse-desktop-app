// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/webui/orbverse/welcome/welcome_ui.h"

#include <memory>
#include <utility>

#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/webui/orbverse/welcome/welcome_handler.h"
#include "chrome/browser/ui/webui/theme_source.h"
#include "chrome/common/webui_url_constants.h"
#include "chrome/grit/generated_resources.h"
#include "chrome/grit/orbverse_welcome_resources.h"
#include "chrome/grit/orbverse_welcome_resources_map.h"
#include "content/public/browser/url_data_source.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "content/public/common/url_constants.h"
#include "services/network/public/mojom/content_security_policy.mojom.h"
#include "ui/base/webui/web_ui_util.h"
#include "ui/webui/webui_util.h"

namespace orbverse::welcome {

WelcomeUIConfig::WelcomeUIConfig()
    : DefaultWebUIConfig(content::kChromeUIScheme,
                         chrome::kChromeUIOrbverseWelcomeHost) {}

WelcomeUIConfig::~WelcomeUIConfig() = default;

bool WelcomeUIConfig::IsWebUIEnabled(content::BrowserContext* browser_context) {
  Profile* profile = Profile::FromBrowserContext(browser_context);
  return profile && !profile->IsSystemProfile();
}

WelcomeUI::WelcomeUI(content::WebUI* web_ui)
    : ui::MojoWebUIController(web_ui, /*enable_chrome_send=*/false) {
  content::WebUIDataSource* source = content::WebUIDataSource::CreateAndAdd(
      web_ui->GetWebContents()->GetBrowserContext(),
      chrome::kChromeUIOrbverseWelcomeHost);
  // Every step's URL (/import, /look, /privacy, /default, /done) serves the
  // same page (SetDefaultResource), which routes on location.pathname.
  webui::SetupWebUIDataSource(source, kOrbverseWelcomeResources,
                              IDR_ORBVERSE_WELCOME_WELCOME_HTML);
  // The page and the "Make it yours" preview use the window's own colours
  // from chrome://theme/colors.css, as the new tab page does.
  source->OverrideContentSecurityPolicy(
      network::mojom::CSPDirectiveName::StyleSrc,
      "style-src chrome://resources chrome://theme 'self' 'unsafe-inline';");
  // The tab icon is the Orbverse logo (chrome://theme/current-channel-logo).
  source->OverrideContentSecurityPolicy(
      network::mojom::CSPDirectiveName::ImgSrc,
      "img-src chrome://resources chrome://theme 'self' data:;");
  Profile* profile = Profile::FromWebUI(web_ui);
  content::URLDataSource::Add(profile, std::make_unique<ThemeSource>(profile));
  static constexpr webui::LocalizedString kStrings[] = {
      {"title", IDS_ORB_WELCOME_TITLE},
      {"stepLabel", IDS_ORB_ONBOARD_STEP_LABEL},
      {"back", IDS_ORB_ONBOARD_BACK},
      {"skip", IDS_ORB_ONBOARD_SKIP},
      {"continueLabel", IDS_ORB_ONBOARD_CONTINUE},
      {"tagline", IDS_ORB_ONBOARD_HELLO_TAGLINE},
      {"getStarted", IDS_ORB_ONBOARD_HELLO_GET_STARTED},
      {"skipSetup", IDS_ORB_ONBOARD_HELLO_SKIP_SETUP},
      {"smallPrint", IDS_ORB_ONBOARD_HELLO_SMALL_PRINT},
      {"importTitle", IDS_ORB_ONBOARD_IMPORT_TITLE},
      {"importSubtitle", IDS_ORB_ONBOARD_IMPORT_SUBTITLE},
      {"importFound", IDS_ORB_ONBOARD_IMPORT_FOUND},
      {"importProfile", IDS_ORB_ONBOARD_IMPORT_PROFILE},
      {"importWhat", IDS_ORB_ONBOARD_IMPORT_WHAT},
      {"importBookmarks", IDS_ORB_ONBOARD_IMPORT_BOOKMARKS},
      {"importPasswords", IDS_ORB_ONBOARD_IMPORT_PASSWORDS},
      {"importHistory", IDS_ORB_ONBOARD_IMPORT_HISTORY},
      {"importAutofill", IDS_ORB_ONBOARD_IMPORT_AUTOFILL},
      {"importNote", IDS_ORB_ONBOARD_IMPORT_NOTE},
      {"importButton", IDS_ORB_ONBOARD_IMPORT_BUTTON},
      {"importRunning", IDS_ORB_ONBOARD_IMPORT_RUNNING},
      {"importRunningSub", IDS_ORB_ONBOARD_IMPORT_RUNNING_SUB},
      {"importDone", IDS_ORB_ONBOARD_IMPORT_DONE},
      {"importDoneSub", IDS_ORB_ONBOARD_IMPORT_DONE_SUB},
      {"importItemRunning", IDS_ORB_ONBOARD_IMPORT_ITEM_RUNNING},
      {"importItemWaiting", IDS_ORB_ONBOARD_IMPORT_ITEM_WAITING},
      {"importItemFailed", IDS_ORB_ONBOARD_IMPORT_ITEM_FAILED},
      {"importLocked", IDS_ORB_ONBOARD_IMPORT_LOCKED},
      {"importRetry", IDS_ORB_ONBOARD_IMPORT_RETRY},
      {"importPasswordsLocked", IDS_ORB_ONBOARD_IMPORT_PASSWORDS_LOCKED},
      {"importPasswordsFile", IDS_ORB_ONBOARD_IMPORT_PASSWORDS_FILE},
      {"importPasswordsHelp", IDS_ORB_ONBOARD_IMPORT_PASSWORDS_HELP},
      {"importNone", IDS_ORB_ONBOARD_IMPORT_NONE},
      {"lookTitle", IDS_ORB_WELCOME_MAKE_IT_YOURS},
      {"lookSubtitle", IDS_ORB_ONBOARD_LOOK_SUBTITLE},
      {"lookMode", IDS_ORB_ONBOARD_LOOK_MODE},
      {"modeSystem", IDS_ORB_ONBOARD_MODE_SYSTEM},
      {"modeLight", IDS_ORB_ONBOARD_MODE_LIGHT},
      {"modeDark", IDS_ORB_ONBOARD_MODE_DARK},
      {"modeFollows", IDS_ORB_ONBOARD_MODE_FOLLOWS},
      {"lookColour", IDS_ORB_ONBOARD_LOOK_COLOUR},
      {"hueGrey", IDS_ORB_ONBOARD_HUE_GREY},
      {"hueBlue", IDS_ORB_ONBOARD_HUE_BLUE},
      {"hueRed", IDS_ORB_ONBOARD_HUE_RED},
      {"hueYellow", IDS_ORB_ONBOARD_HUE_YELLOW},
      {"hueGreen", IDS_ORB_ONBOARD_HUE_GREEN},
      {"huePink", IDS_ORB_ONBOARD_HUE_PINK},
      {"huePurple", IDS_ORB_ONBOARD_HUE_PURPLE},
      {"hueCyan", IDS_ORB_ONBOARD_HUE_CYAN},
      {"hueOrange", IDS_ORB_ONBOARD_HUE_ORANGE},
      {"lookNote", IDS_ORB_ONBOARD_LOOK_NOTE},
      {"privateTitle", IDS_ORB_ONBOARD_PRIVATE_TITLE},
      {"privateSubtitle", IDS_ORB_ONBOARD_PRIVATE_SUBTITLE},
      {"adblock", IDS_ORB_WELCOME_ADBLOCK},
      {"adblockSublabel", IDS_ORB_WELCOME_ADBLOCK_SUBLABEL},
      {"secureDns", IDS_ORB_ONBOARD_SECURE_DNS},
      {"secureDnsSublabel", IDS_ORB_ONBOARD_SECURE_DNS_SUBLABEL},
      {"fingerprinting", IDS_ORB_ONBOARD_FINGERPRINTING},
      {"fingerprintingSublabel", IDS_ORB_ONBOARD_FINGERPRINTING_SUBLABEL},
      {"stripTracking", IDS_ORB_ONBOARD_STRIP_TRACKING},
      {"stripTrackingSublabel", IDS_ORB_ONBOARD_STRIP_TRACKING_SUBLABEL},
      {"gpc", IDS_ORB_ONBOARD_GPC},
      {"gpcSublabel", IDS_ORB_ONBOARD_GPC_SUBLABEL},
      {"managed", IDS_ORB_ONBOARD_MANAGED},
      {"privateNote", IDS_ORB_ONBOARD_PRIVATE_NOTE},
      {"defaultTitle", IDS_ORB_ONBOARD_DEFAULT_TITLE},
      {"defaultSubtitle", IDS_ORB_ONBOARD_DEFAULT_SUBTITLE},
      {"defaultBrowser", IDS_ORB_WELCOME_DEFAULT_BROWSER},
      {"defaultBrowserSublabel", IDS_ORB_SETTINGS_DEFAULT_BROWSER_SUBLABEL},
      {"makeDefault", IDS_ORB_DEFAULT_BROWSER_MAKE_DEFAULT},
      {"isDefault", IDS_ORB_WELCOME_IS_DEFAULT},
      {"settingsOpened", IDS_ORB_WELCOME_SETTINGS_OPENED},
      {"pin", IDS_ORB_ONBOARD_PIN},
      {"pinSublabel", IDS_ORB_ONBOARD_PIN_SUBLABEL},
      {"pinButton", IDS_ORB_ONBOARD_PIN_BUTTON},
      {"pinAsking", IDS_ORB_ONBOARD_PIN_ASKING},
      {"pinned", IDS_ORB_ONBOARD_PINNED},
      {"defaultNoteBoth", IDS_ORB_ONBOARD_DEFAULT_NOTE_BOTH},
      {"defaultNote", IDS_ORB_ONBOARD_DEFAULT_NOTE},
      {"doneTitle", IDS_ORB_ONBOARD_DONE_TITLE},
      {"doneSubtitle", IDS_ORB_ONBOARD_DONE_SUBTITLE},
      {"shortcuts", IDS_ORB_ONBOARD_SHORTCUTS},
      {"shortcutCommandBar", IDS_ORB_ONBOARD_SHORTCUT_COMMAND_BAR},
      {"shortcutAddressBar", IDS_ORB_ONBOARD_SHORTCUT_ADDRESS_BAR},
      {"shortcutSplitView", IDS_ORB_ONBOARD_SHORTCUT_SPLIT_VIEW},
      {"shortcutScreenshot", IDS_ORB_ONBOARD_SHORTCUT_SCREENSHOT},
      {"keyCtrl", IDS_ORB_ONBOARD_KEY_CTRL},
      {"keyShift", IDS_ORB_ONBOARD_KEY_SHIFT},
      {"keyAlt", IDS_ORB_ONBOARD_KEY_ALT},
      {"startBrowsing", IDS_ORB_WELCOME_START_BROWSING},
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
    mojo::PendingRemote<mojom::Page> page,
    mojo::PendingReceiver<mojom::PageHandler> receiver) {
  page_handler_ = std::make_unique<WelcomePageHandler>(
      std::move(page), std::move(receiver), web_ui()->GetWebContents());
}

}  // namespace orbverse::welcome
