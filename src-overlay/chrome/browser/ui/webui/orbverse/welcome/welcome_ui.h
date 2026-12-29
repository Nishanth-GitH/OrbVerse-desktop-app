// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_UI_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_UI_H_

#include <memory>

#include "chrome/browser/ui/webui/orbverse/welcome/welcome.mojom.h"
#include "content/public/browser/webui_config.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/pending_remote.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "ui/webui/mojo_web_ui_controller.h"

namespace orbverse::welcome {

class WelcomePageHandler;
class WelcomeUI;

// chrome://welcome. Not for the system profile.
class WelcomeUIConfig : public content::DefaultWebUIConfig<WelcomeUI> {
 public:
  WelcomeUIConfig();
  ~WelcomeUIConfig() override;

  // content::WebUIConfig:
  bool IsWebUIEnabled(content::BrowserContext* browser_context) override;
};

// The first-run onboarding (docs/ONBOARDING-PLAN.md,
// design/pictures-new/Onboard_*.png), shown in the first tab on first run and
// any time at chrome://welcome: six steps, each its own URL. Nothing here
// needs an account or the network.
class WelcomeUI : public ui::MojoWebUIController,
                  public mojom::PageHandlerFactory {
 public:
  explicit WelcomeUI(content::WebUI* web_ui);
  WelcomeUI(const WelcomeUI&) = delete;
  WelcomeUI& operator=(const WelcomeUI&) = delete;
  ~WelcomeUI() override;

  // Registered in chrome_browser_interface_binders_webui_parts_desktop.cc
  // (patch webui/0020).
  void BindInterface(mojo::PendingReceiver<mojom::PageHandlerFactory> receiver);

 private:
  // mojom::PageHandlerFactory:
  void CreatePageHandler(
      mojo::PendingRemote<mojom::Page> page,
      mojo::PendingReceiver<mojom::PageHandler> receiver) override;

  std::unique_ptr<WelcomePageHandler> page_handler_;
  mojo::Receiver<mojom::PageHandlerFactory> page_factory_receiver_{this};

  WEB_UI_CONTROLLER_TYPE_DECL();
};

}  // namespace orbverse::welcome

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_UI_H_
