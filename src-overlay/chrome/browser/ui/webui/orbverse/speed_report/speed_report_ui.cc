// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/webui/orbverse/speed_report/speed_report_ui.h"

#include <memory>
#include <utility>

#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/webui/orbverse/speed_report/speed_report_handler.h"
#include "chrome/common/webui_url_constants.h"
#include "chrome/grit/generated_resources.h"
#include "chrome/grit/orbverse_speed_report_resources.h"
#include "chrome/grit/orbverse_speed_report_resources_map.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "content/public/common/url_constants.h"
#include "ui/base/webui/web_ui_util.h"
#include "ui/webui/webui_util.h"

namespace orbverse::speed_report {

SpeedReportUIConfig::SpeedReportUIConfig()
    : DefaultWebUIConfig(content::kChromeUIScheme,
                         chrome::kChromeUIOrbverseSpeedReportHost) {}

SpeedReportUIConfig::~SpeedReportUIConfig() = default;

bool SpeedReportUIConfig::IsWebUIEnabled(
    content::BrowserContext* browser_context) {
  Profile* profile = Profile::FromBrowserContext(browser_context);
  return profile && !profile->IsSystemProfile();
}

SpeedReportUI::SpeedReportUI(content::WebUI* web_ui)
    : ui::MojoWebUIController(web_ui, /*enable_chrome_send=*/false) {
  Profile* const profile = Profile::FromWebUI(web_ui);
  content::WebUIDataSource* source = content::WebUIDataSource::CreateAndAdd(
      web_ui->GetWebContents()->GetBrowserContext(),
      chrome::kChromeUIOrbverseSpeedReportHost);
  webui::SetupWebUIDataSource(source, kOrbverseSpeedReportResources,
                              IDR_ORBVERSE_SPEED_REPORT_SPEED_REPORT_HTML);
  static constexpr webui::LocalizedString kStrings[] = {
      {"title", IDS_ORB_SPEED_REPORT_TITLE},
      {"localNote", IDS_ORB_SPEED_REPORT_LOCAL_NOTE},
      {"copyReport", IDS_ORB_SPEED_REPORT_COPY},
      {"copied", IDS_ORB_SPEED_REPORT_COPIED},
      {"refresh", IDS_ORB_SPEED_REPORT_REFRESH},
      {"settingsLink", IDS_ORB_SPEED_REPORT_SETTINGS_LINK},
      {"notMeasured", IDS_ORB_SPEED_REPORT_NOT_MEASURED},
      {"startupTitle", IDS_ORB_SPEED_REPORT_STARTUP_TITLE},
      {"startupWindow", IDS_ORB_SPEED_REPORT_STARTUP_WINDOW},
      {"startupFirstPage", IDS_ORB_SPEED_REPORT_STARTUP_FIRST_PAGE},
      {"startupHistory", IDS_ORB_SPEED_REPORT_STARTUP_HISTORY},
      {"startupMedian", IDS_ORB_SPEED_REPORT_STARTUP_MEDIAN},
      {"startupNoHistory", IDS_ORB_SPEED_REPORT_STARTUP_NO_HISTORY},
      {"startupClear", IDS_ORB_SPEED_REPORT_STARTUP_CLEAR},
      {"pageLoadsTitle", IDS_ORB_SPEED_REPORT_PAGE_LOADS_TITLE},
      {"pageLoadsFcp", IDS_ORB_SPEED_REPORT_PAGE_LOADS_FCP},
      {"pageLoadsLcp", IDS_ORB_SPEED_REPORT_PAGE_LOADS_LCP},
      {"pageLoadsCount", IDS_ORB_SPEED_REPORT_PAGE_LOADS_COUNT},
      {"memoryTitle", IDS_ORB_SPEED_REPORT_MEMORY_TITLE},
      {"memoryAwakeTabs", IDS_ORB_SPEED_REPORT_MEMORY_AWAKE_TABS},
      {"memoryMeasuring", IDS_ORB_SPEED_REPORT_MEMORY_MEASURING},
      {"sleepingTitle", IDS_ORB_SPEED_REPORT_SLEEPING_TITLE},
      {"sleepingFreed", IDS_ORB_SPEED_REPORT_SLEEPING_FREED},
      {"sleepingNone", IDS_ORB_SPEED_REPORT_SLEEPING_NONE},
      {"sleepingOff", IDS_ORB_SPEED_REPORT_SLEEPING_OFF},
      {"keepAwake", IDS_ORB_SPEED_REPORT_KEEP_AWAKE},
      {"letSleep", IDS_ORB_SPEED_REPORT_LET_SLEEP},
      {"keptAwakeTitle", IDS_ORB_SPEED_REPORT_KEPT_AWAKE_TITLE},
      {"adblockTitle", IDS_ORB_SPEED_REPORT_ADBLOCK_TITLE},
      {"adblockWeek", IDS_ORB_SPEED_REPORT_ADBLOCK_WEEK},
      {"adblockAds", IDS_ORB_SPEED_REPORT_ADBLOCK_ADS},
      {"adblockTrackers", IDS_ORB_SPEED_REPORT_ADBLOCK_TRACKERS},
      {"adblockCookies", IDS_ORB_SPEED_REPORT_ADBLOCK_COOKIES},
      {"adblockUnavailable", IDS_ORB_SPEED_REPORT_ADBLOCK_UNAVAILABLE},
      {"processesTitle", IDS_ORB_SPEED_REPORT_PROCESSES_TITLE},
      {"processBrowser", IDS_ORB_SPEED_REPORT_PROCESS_BROWSER},
      {"processGpu", IDS_ORB_SPEED_REPORT_PROCESS_GPU},
      {"processHelpers", IDS_ORB_SPEED_REPORT_PROCESS_HELPERS},
      {"settingsTitle", IDS_ORB_SPEED_REPORT_SETTINGS_TITLE},
      {"settingsManaged", IDS_ORB_SPEED_REPORT_SETTINGS_MANAGED},
      {"memorySaver", IDS_ORB_SPEED_REPORT_MEMORY_SAVER},
      {"energySaver", IDS_ORB_SPEED_REPORT_ENERGY_SAVER},
      {"preload", IDS_ORB_SPEED_REPORT_PRELOAD},
      {"keptAwakeCount", IDS_ORB_SPEED_REPORT_KEPT_AWAKE_COUNT},
      {"valueOff", IDS_ORB_SPEED_REPORT_VALUE_OFF},
      {"memorySaverLater", IDS_ORB_SPEED_REPORT_MEMORY_SAVER_LATER},
      {"memorySaverBalanced", IDS_ORB_SPEED_REPORT_MEMORY_SAVER_BALANCED},
      {"memorySaverSooner", IDS_ORB_SPEED_REPORT_MEMORY_SAVER_SOONER},
      {"energySaverBatteryLow", IDS_ORB_SPEED_REPORT_ENERGY_SAVER_BATTERY_LOW},
      {"energySaverUnplugged", IDS_ORB_SPEED_REPORT_ENERGY_SAVER_UNPLUGGED},
      {"energySaverAlways", IDS_ORB_SPEED_REPORT_ENERGY_SAVER_ALWAYS},
      {"preloadStandard", IDS_ORB_SPEED_REPORT_PRELOAD_STANDARD},
      {"preloadExtended", IDS_ORB_SPEED_REPORT_PRELOAD_EXTENDED},
  };
  source->AddLocalizedStrings(kStrings);
  source->AddBoolean("isRegularProfile", profile->IsRegularProfile());
}

SpeedReportUI::~SpeedReportUI() = default;

WEB_UI_CONTROLLER_TYPE_IMPL(SpeedReportUI)

void SpeedReportUI::BindInterface(
    mojo::PendingReceiver<mojom::PageHandlerFactory> receiver) {
  page_factory_receiver_.reset();
  page_factory_receiver_.Bind(std::move(receiver));
}

void SpeedReportUI::CreatePageHandler(
    mojo::PendingReceiver<mojom::PageHandler> receiver) {
  page_handler_ = std::make_unique<SpeedReportPageHandler>(
      std::move(receiver), Profile::FromWebUI(web_ui()));
}

}  // namespace orbverse::speed_report
