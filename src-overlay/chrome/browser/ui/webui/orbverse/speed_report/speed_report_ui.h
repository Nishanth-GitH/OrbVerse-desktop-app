// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_SPEED_REPORT_SPEED_REPORT_UI_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_SPEED_REPORT_SPEED_REPORT_UI_H_

#include "content/public/browser/web_ui_controller.h"
#include "content/public/browser/webui_config.h"

namespace orbverse::speed_report {

class SpeedReportUI;

// chrome://speed-report. Not for the system profile.
class SpeedReportUIConfig
    : public content::DefaultWebUIConfig<SpeedReportUI> {
 public:
  SpeedReportUIConfig();
  ~SpeedReportUIConfig() override;

  // content::WebUIConfig:
  bool IsWebUIEnabled(content::BrowserContext* browser_context) override;
};

// The Speed report (docs/SPEED-PLAN.md 8): startup time, page loads, tab
// memory, sleeping tabs and blocked requests, all from data the browser
// already has on this PC. No telemetry.
class SpeedReportUI : public content::WebUIController {
 public:
  explicit SpeedReportUI(content::WebUI* web_ui);
  SpeedReportUI(const SpeedReportUI&) = delete;
  SpeedReportUI& operator=(const SpeedReportUI&) = delete;
  ~SpeedReportUI() override;

  WEB_UI_CONTROLLER_TYPE_DECL();
};

}  // namespace orbverse::speed_report

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_SPEED_REPORT_SPEED_REPORT_UI_H_
