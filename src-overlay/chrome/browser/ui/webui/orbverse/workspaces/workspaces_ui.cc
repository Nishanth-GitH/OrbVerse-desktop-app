// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/webui/orbverse/workspaces/workspaces_ui.h"

#include <utility>

#include "base/check.h"
#include "chrome/browser/orbverse/workspaces/workspace_service_factory.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/webui/orbverse/workspaces/workspaces_page_handler.h"
#include "chrome/common/webui_url_constants.h"
#include "chrome/grit/generated_resources.h"
#include "chrome/grit/orbverse_workspaces_resources.h"
#include "chrome/grit/orbverse_workspaces_resources_map.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "content/public/common/url_constants.h"
#include "ui/base/webui/web_ui_util.h"
#include "ui/webui/webui_util.h"

namespace orbverse::workspaces {

WorkspacesUIConfig::WorkspacesUIConfig()
    : DefaultWebUIConfig(content::kChromeUIScheme,
                         chrome::kChromeUIWorkspacesHost) {}

WorkspacesUIConfig::~WorkspacesUIConfig() = default;

bool WorkspacesUIConfig::IsWebUIEnabled(
    content::BrowserContext* browser_context) {
  Profile* profile = Profile::FromBrowserContext(browser_context);
  return profile && profile->IsRegularProfile() &&
         WorkspaceServiceFactory::GetForProfile(profile);
}

WorkspacesUI::WorkspacesUI(content::WebUI* web_ui)
    : ui::MojoWebUIController(web_ui, /*enable_chrome_send=*/false) {
  content::WebUIDataSource* source = content::WebUIDataSource::CreateAndAdd(
      web_ui->GetWebContents()->GetBrowserContext(),
      chrome::kChromeUIWorkspacesHost);
  webui::SetupWebUIDataSource(source, kOrbverseWorkspacesResources,
                              IDR_ORBVERSE_WORKSPACES_WORKSPACES_HTML);
  static constexpr webui::LocalizedString kStrings[] = {
      {"title", IDS_ORB_WORKSPACES_TITLE},
      {"newWorkspace", IDS_ORB_WORKSPACES_NEW},
      {"import", IDS_ORB_WORKSPACES_IMPORT},
      {"export", IDS_ORB_WORKSPACES_EXPORT},
      {"current", IDS_ORB_ROW_CURRENT},
      {"open", IDS_ORB_ROW_OPEN},
      {"openAria", IDS_ORB_ROW_OPEN_ARIA},
      {"deleteAria", IDS_ORB_ROW_DELETE_ARIA},
      {"renameAria", IDS_ORB_ROW_RENAME_ARIA},
      {"nameLabel", IDS_ORB_WORKSPACES_NAME_LABEL},
      {"lazyLoad", IDS_ORB_WORKSPACES_LAZY_LOAD},
      {"lazyLoadSub", IDS_ORB_WORKSPACES_LAZY_LOAD_SUB},
      {"confirmDelete", IDS_ORB_WORKSPACES_CONFIRM_DELETE},
      {"shortcuts", IDS_ORB_WORKSPACES_SHORTCUTS},
      {"shortcutsSub", IDS_ORB_WORKSPACES_SHORTCUTS_SUB},
      {"isolationNote", IDS_ORB_WORKSPACES_ISOLATION_NOTE},
      {"exportNote", IDS_ORB_WORKSPACES_EXPORT_NOTE},
      {"empty", IDS_ORB_WORKSPACES_EMPTY},
      {"deleted", IDS_ORB_WORKSPACES_DELETED},
      {"undo", IDS_ORB_UNDO},
      {"deleteTitle", IDS_ORB_WORKSPACES_DELETE_TITLE},
      {"deleteBody", IDS_ORB_WORKSPACES_DELETE_BODY},
      {"deleteButton", IDS_ORB_DELETE},
      {"cancel", IDS_ORB_CANCEL},
      {"cantSave", IDS_ORB_WORKSPACES_CANT_SAVE},
      {"reorderHint", IDS_ORB_WORKSPACES_REORDER_HINT},
  };
  source->AddLocalizedStrings(kStrings);
}

WorkspacesUI::~WorkspacesUI() = default;

WEB_UI_CONTROLLER_TYPE_IMPL(WorkspacesUI)

void WorkspacesUI::BindInterface(
    mojo::PendingReceiver<mojom::PageHandlerFactory> receiver) {
  page_factory_receiver_.reset();
  page_factory_receiver_.Bind(std::move(receiver));
}

void WorkspacesUI::CreatePageHandler(
    mojo::PendingRemote<mojom::Page> page,
    mojo::PendingReceiver<mojom::PageHandler> receiver) {
  CHECK(page);
  page_handler_ = std::make_unique<WorkspacesPageHandler>(
      std::move(receiver), std::move(page), web_ui()->GetWebContents());
}

}  // namespace orbverse::workspaces
