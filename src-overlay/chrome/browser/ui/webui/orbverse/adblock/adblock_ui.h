// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_ADBLOCK_ADBLOCK_UI_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_ADBLOCK_ADBLOCK_UI_H_

#include <memory>

#include "chrome/browser/ui/webui/orbverse/adblock/adblock_settings.mojom.h"
#include "content/public/browser/webui_config.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/pending_remote.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "ui/webui/mojo_web_ui_controller.h"

class GURL;

namespace orbverse_adblock {

class AdblockPageHandler;
class AdblockUI;

// chrome://adblock: Settings, Privacy, Ad blocker (docs/ADBLOCK-PLAN.md 4.5)
// with the "Your rules" subpage at chrome://adblock/rules.
class AdblockUIConfig : public content::DefaultWebUIConfig<AdblockUI> {
 public:
  AdblockUIConfig();
  ~AdblockUIConfig() override;
};

// chrome://adblock-internals: engine and list state (plan 2.8, A5). Same
// page and handler, other host.
class AdblockInternalsUIConfig
    : public content::DefaultWebUIConfig<AdblockUI> {
 public:
  AdblockInternalsUIConfig();
  ~AdblockInternalsUIConfig() override;
};

class AdblockUI : public ui::MojoWebUIController,
                  public settings::mojom::PageHandlerFactory {
 public:
  AdblockUI(content::WebUI* web_ui, const GURL& url);
  AdblockUI(const AdblockUI&) = delete;
  AdblockUI& operator=(const AdblockUI&) = delete;
  ~AdblockUI() override;

  void BindInterface(
      mojo::PendingReceiver<settings::mojom::PageHandlerFactory> receiver);

 private:
  // settings::mojom::PageHandlerFactory:
  void CreatePageHandler(
      mojo::PendingRemote<settings::mojom::Page> page,
      mojo::PendingReceiver<settings::mojom::PageHandler> receiver) override;

  std::unique_ptr<AdblockPageHandler> page_handler_;
  mojo::Receiver<settings::mojom::PageHandlerFactory> page_factory_receiver_{
      this};

  WEB_UI_CONTROLLER_TYPE_DECL();
};

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_ADBLOCK_ADBLOCK_UI_H_
