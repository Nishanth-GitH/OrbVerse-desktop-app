// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_SPEED_REPORT_SPEED_REPORT_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_SPEED_REPORT_SPEED_REPORT_HANDLER_H_

#include <memory>
#include <string>

#include "base/memory/raw_ptr.h"
#include "chrome/browser/ui/webui/orbverse/speed_report/speed_report.mojom.h"
#include "components/performance_manager/public/decorators/process_metrics_decorator.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/receiver.h"

class Profile;

namespace orbverse::speed_report {

// Browser side of chrome://speed-report (Mojo, speed_report.mojom). Only
// tabs of this page's own profile are listed (a private window's report
// shows private tabs, a normal window's report never does). While the page
// is open it holds a process metrics interest token, so the performance
// manager keeps the browser/GPU/helper process memory fresh; nothing is
// measured once the page is closed.
class SpeedReportPageHandler : public mojom::PageHandler {
 public:
  SpeedReportPageHandler(mojo::PendingReceiver<mojom::PageHandler> receiver,
                         Profile* profile);
  SpeedReportPageHandler(const SpeedReportPageHandler&) = delete;
  SpeedReportPageHandler& operator=(const SpeedReportPageHandler&) = delete;
  ~SpeedReportPageHandler() override;

  // mojom::PageHandler:
  void GetReport(GetReportCallback callback) override;
  void RefreshMemory() override;
  void SetKeepAwake(const std::string& host,
                    bool keep_awake,
                    SetKeepAwakeCallback callback) override;
  void ClearStartupHistory(ClearStartupHistoryCallback callback) override;

  // Exposed for tests.
  mojom::ReportPtr BuildReport();

 private:
  raw_ptr<Profile> profile_;
  std::unique_ptr<performance_manager::ProcessMetricsDecorator::
                      ScopedMetricsInterestToken>
      metrics_interest_;
  mojo::Receiver<mojom::PageHandler> receiver_;
};

}  // namespace orbverse::speed_report

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_SPEED_REPORT_SPEED_REPORT_HANDLER_H_
