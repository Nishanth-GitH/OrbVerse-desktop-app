// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_WORKSPACES_WORKSPACES_UI_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_WORKSPACES_WORKSPACES_UI_H_

#include <memory>

#include "chrome/browser/ui/webui/orbverse/workspaces/workspaces.mojom.h"
#include "content/public/browser/webui_config.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/pending_remote.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "ui/webui/mojo_web_ui_controller.h"

namespace orbverse::workspaces {

class WorkspacesPageHandler;
class WorkspacesUI;

// chrome://workspaces. Not available in Private (Incognito) and Guest
// profiles, which have no workspaces (plan 10.5).
class WorkspacesUIConfig : public content::DefaultWebUIConfig<WorkspacesUI> {
 public:
  WorkspacesUIConfig();
  ~WorkspacesUIConfig() override;

  // content::WebUIConfig:
  bool IsWebUIEnabled(content::BrowserContext* browser_context) override;
};

class WorkspacesUI : public ui::MojoWebUIController,
                     public mojom::PageHandlerFactory {
 public:
  explicit WorkspacesUI(content::WebUI* web_ui);
  WorkspacesUI(const WorkspacesUI&) = delete;
  WorkspacesUI& operator=(const WorkspacesUI&) = delete;
  ~WorkspacesUI() override;

  void BindInterface(
      mojo::PendingReceiver<mojom::PageHandlerFactory> receiver);

 private:
  // mojom::PageHandlerFactory:
  void CreatePageHandler(
      mojo::PendingRemote<mojom::Page> page,
      mojo::PendingReceiver<mojom::PageHandler> receiver) override;

  std::unique_ptr<WorkspacesPageHandler> page_handler_;
  mojo::Receiver<mojom::PageHandlerFactory> page_factory_receiver_{this};

  WEB_UI_CONTROLLER_TYPE_DECL();
};

}  // namespace orbverse::workspaces

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_WORKSPACES_WORKSPACES_UI_H_
