// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_SPEED_REPORT_SPEED_REPORT_UI_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_SPEED_REPORT_SPEED_REPORT_UI_H_

#include <memory>

#include "chrome/browser/ui/webui/orbverse/speed_report/speed_report.mojom.h"
#include "content/public/browser/webui_config.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "ui/webui/mojo_web_ui_controller.h"

namespace orbverse::speed_report {

class SpeedReportPageHandler;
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
// already has on this PC. No telemetry. Mojo (speed_report.mojom), no
// chrome.send.
class SpeedReportUI : public ui::MojoWebUIController,
                      public mojom::PageHandlerFactory {
 public:
  explicit SpeedReportUI(content::WebUI* web_ui);
  SpeedReportUI(const SpeedReportUI&) = delete;
  SpeedReportUI& operator=(const SpeedReportUI&) = delete;
  ~SpeedReportUI() override;

  // Registered in chrome_browser_interface_binders_webui_parts_desktop.cc
  // (patch speed/0013).
  void BindInterface(
      mojo::PendingReceiver<mojom::PageHandlerFactory> receiver);

 private:
  // mojom::PageHandlerFactory:
  void CreatePageHandler(
      mojo::PendingReceiver<mojom::PageHandler> receiver) override;

  std::unique_ptr<SpeedReportPageHandler> page_handler_;
  mojo::Receiver<mojom::PageHandlerFactory> page_factory_receiver_{this};

  WEB_UI_CONTROLLER_TYPE_DECL();
};

}  // namespace orbverse::speed_report

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_SPEED_REPORT_SPEED_REPORT_UI_H_
