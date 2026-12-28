// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_SPEED_REPORT_SPEED_REPORT_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_SPEED_REPORT_SPEED_REPORT_HANDLER_H_

#include "base/memory/raw_ptr.h"
#include "base/values.h"
#include "content/public/browser/web_ui_message_handler.h"

class Profile;

namespace orbverse::speed_report {

// Messages from chrome://speed-report (all sendWithPromise):
//   getSpeedReport()               -> resolves with the report dictionary
//   refreshTabMemory()             -> asks for fresh per-tab memory numbers
//   setKeepAwake(host, keepAwake)  -> edits the "Keep these sites awake"
//                                     list (orbverse/speed/keep_awake.h)
// Only tabs of this page's own profile are listed (a private window's report
// shows private tabs, a normal window's report never does).
class SpeedReportHandler : public content::WebUIMessageHandler {
 public:
  explicit SpeedReportHandler(Profile* profile);
  SpeedReportHandler(const SpeedReportHandler&) = delete;
  SpeedReportHandler& operator=(const SpeedReportHandler&) = delete;
  ~SpeedReportHandler() override;

  // content::WebUIMessageHandler:
  void RegisterMessages() override;

  // Exposed for tests.
  base::DictValue BuildReport();

 private:
  void HandleGetSpeedReport(const base::ListValue& args);
  void HandleRefreshTabMemory(const base::ListValue& args);
  void HandleSetKeepAwake(const base::ListValue& args);

  raw_ptr<Profile> profile_;
};

}  // namespace orbverse::speed_report

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_SPEED_REPORT_SPEED_REPORT_HANDLER_H_
