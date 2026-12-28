// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_UI_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_UI_H_

#include "content/public/browser/web_ui_controller.h"
#include "content/public/browser/webui_config.h"

namespace orbverse::welcome {

class WelcomeUI;

// chrome://welcome. Not for the system profile.
class WelcomeUIConfig : public content::DefaultWebUIConfig<WelcomeUI> {
 public:
  WelcomeUIConfig();
  ~WelcomeUIConfig() override;

  // content::WebUIConfig:
  bool IsWebUIEnabled(content::BrowserContext* browser_context) override;
};

// The Welcome page (design/pictures/Welcome.png), shown in the first tab on
// first run. First choices on one page; nothing here needs an account.
class WelcomeUI : public content::WebUIController {
 public:
  explicit WelcomeUI(content::WebUI* web_ui);
  WelcomeUI(const WelcomeUI&) = delete;
  WelcomeUI& operator=(const WelcomeUI&) = delete;
  ~WelcomeUI() override;

  WEB_UI_CONTROLLER_TYPE_DECL();
};

}  // namespace orbverse::welcome

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_UI_H_
