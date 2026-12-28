// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/webui/orbverse/speed_report/speed_report_ui.h"

#include <memory>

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
    : content::WebUIController(web_ui) {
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
  };
  source->AddLocalizedStrings(kStrings);
  source->AddBoolean("isRegularProfile", profile->IsRegularProfile());

  web_ui->AddMessageHandler(std::make_unique<SpeedReportHandler>(profile));
}

SpeedReportUI::~SpeedReportUI() = default;

WEB_UI_CONTROLLER_TYPE_IMPL(SpeedReportUI)

}  // namespace orbverse::speed_report
