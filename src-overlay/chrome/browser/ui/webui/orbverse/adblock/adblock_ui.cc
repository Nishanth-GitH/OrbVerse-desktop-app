// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/webui/orbverse/adblock/adblock_ui.h"

#include <string>
#include <utility>

#include "base/check.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/webui/orbverse/adblock/adblock_page_handler.h"
#include "chrome/common/webui_url_constants.h"
#include "chrome/grit/orbverse_adblock_resources.h"
#include "chrome/grit/orbverse_adblock_resources_map.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "content/public/common/url_constants.h"
#include "ui/webui/webui_util.h"
#include "url/gurl.h"

namespace orbverse_adblock {

AdblockUIConfig::AdblockUIConfig()
    : DefaultWebUIConfig(content::kChromeUIScheme,
                         chrome::kChromeUIOrbverseAdblockHost) {}

AdblockUIConfig::~AdblockUIConfig() = default;

AdblockInternalsUIConfig::AdblockInternalsUIConfig()
    : DefaultWebUIConfig(content::kChromeUIScheme,
                         chrome::kChromeUIOrbverseAdblockInternalsHost) {}

AdblockInternalsUIConfig::~AdblockInternalsUIConfig() = default;

AdblockUI::AdblockUI(content::WebUI* web_ui, const GURL& url)
    : ui::MojoWebUIController(web_ui, /*enable_chrome_send=*/false) {
  // One page for both hosts; it picks its view from location.host.
  const std::string host(url.host());
  content::WebUIDataSource* source = content::WebUIDataSource::CreateAndAdd(
      web_ui->GetWebContents()->GetBrowserContext(),
      host == chrome::kChromeUIOrbverseAdblockInternalsHost
          ? chrome::kChromeUIOrbverseAdblockInternalsHost
          : chrome::kChromeUIOrbverseAdblockHost);
  webui::SetupWebUIDataSource(source, kOrbverseAdblockResources,
                              IDR_ORBVERSE_ADBLOCK_ADBLOCK_HTML);
}

AdblockUI::~AdblockUI() = default;

WEB_UI_CONTROLLER_TYPE_IMPL(AdblockUI)

void AdblockUI::BindInterface(
    mojo::PendingReceiver<settings::mojom::PageHandlerFactory> receiver) {
  page_factory_receiver_.reset();
  page_factory_receiver_.Bind(std::move(receiver));
}

void AdblockUI::CreatePageHandler(
    mojo::PendingRemote<settings::mojom::Page> page,
    mojo::PendingReceiver<settings::mojom::PageHandler> receiver) {
  CHECK(page);
  page_handler_ = std::make_unique<AdblockPageHandler>(
      std::move(receiver), std::move(page), Profile::FromWebUI(web_ui()));
}

}  // namespace orbverse_adblock
