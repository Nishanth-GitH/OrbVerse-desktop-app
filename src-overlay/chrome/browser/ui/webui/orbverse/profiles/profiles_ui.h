// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_PROFILES_PROFILES_UI_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_PROFILES_PROFILES_UI_H_

#include <memory>

#include "chrome/browser/ui/webui/orbverse/profiles/profiles.mojom.h"
#include "content/public/browser/webui_config.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/pending_remote.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "ui/webui/mojo_web_ui_controller.h"

namespace orbverse::profiles {

class ProfilesPageHandler;
class ProfilesUI;

// chrome://profiles. Not in Guest windows.
class ProfilesUIConfig : public content::DefaultWebUIConfig<ProfilesUI> {
 public:
  ProfilesUIConfig();
  ~ProfilesUIConfig() override;

  // content::WebUIConfig:
  bool IsWebUIEnabled(content::BrowserContext* browser_context) override;
};

class ProfilesUI : public ui::MojoWebUIController,
                   public mojom::PageHandlerFactory {
 public:
  explicit ProfilesUI(content::WebUI* web_ui);
  ProfilesUI(const ProfilesUI&) = delete;
  ProfilesUI& operator=(const ProfilesUI&) = delete;
  ~ProfilesUI() override;

  void BindInterface(mojo::PendingReceiver<mojom::PageHandlerFactory> receiver);

 private:
  // mojom::PageHandlerFactory:
  void CreatePageHandler(
      mojo::PendingRemote<mojom::Page> page,
      mojo::PendingReceiver<mojom::PageHandler> receiver) override;

  std::unique_ptr<ProfilesPageHandler> page_handler_;
  mojo::Receiver<mojom::PageHandlerFactory> page_factory_receiver_{this};

  WEB_UI_CONTROLLER_TYPE_DECL();
};

}  // namespace orbverse::profiles

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_PROFILES_PROFILES_UI_H_
