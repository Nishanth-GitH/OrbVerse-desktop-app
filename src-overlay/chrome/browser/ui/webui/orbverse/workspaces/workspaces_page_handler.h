// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_WORKSPACES_WORKSPACES_PAGE_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_WORKSPACES_WORKSPACES_PAGE_HANDLER_H_

#include <string>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/memory/scoped_refptr.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "chrome/browser/orbverse/workspaces/workspace_json.h"
#include "chrome/browser/orbverse/workspaces/workspace_service.h"
#include "chrome/browser/ui/webui/orbverse/workspaces/workspaces.mojom.h"
#include "components/prefs/pref_change_registrar.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/pending_remote.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "mojo/public/cpp/bindings/remote.h"
#include "ui/shell_dialogs/select_file_dialog.h"

class Profile;

namespace content {
class WebContents;
}

namespace orbverse::workspaces {

class WorkspaceWindowController;

class WorkspacesPageHandler : public mojom::PageHandler,
                              public WorkspaceService::Observer,
                              public ui::SelectFileDialog::Listener {
 public:
  WorkspacesPageHandler(mojo::PendingReceiver<mojom::PageHandler> receiver,
                        mojo::PendingRemote<mojom::Page> page,
                        content::WebContents* web_contents);
  WorkspacesPageHandler(const WorkspacesPageHandler&) = delete;
  WorkspacesPageHandler& operator=(const WorkspacesPageHandler&) = delete;
  ~WorkspacesPageHandler() override;

  // mojom::PageHandler:
  void GetWorkspaces(GetWorkspacesCallback callback) override;
  void GetSettings(GetSettingsCallback callback) override;
  void CreateWorkspace(const std::string& name,
                       CreateWorkspaceCallback callback) override;
  void RenameWorkspace(const std::string& id,
                       const std::string& name,
                       RenameWorkspaceCallback callback) override;
  void OpenWorkspace(const std::string& id) override;
  void DeleteWorkspace(const std::string& id,
                       DeleteWorkspaceCallback callback) override;
  void UndoDelete(const std::string& id, UndoDeleteCallback callback) override;
  void MoveWorkspace(const std::string& id, uint32_t new_index) override;
  void SetLazyLoad(bool enabled) override;
  void SetConfirmDelete(bool enabled) override;
  void SetShortcutsEnabled(bool enabled) override;
  void ExportWorkspaces(ExportWorkspacesCallback callback) override;
  void ImportWorkspaces(ImportWorkspacesCallback callback) override;

  // WorkspaceService::Observer:
  void OnWorkspacesLoaded() override;
  void OnWorkspacesChanged() override;

  // ui::SelectFileDialog::Listener:
  void FileSelected(const ui::SelectedFileInfo& file, int index) override;
  void FileSelectionCanceled() override;

 private:
  enum class DialogPurpose { kNone, kExport, kImport };

  WorkspaceWindowController* GetController();
  std::vector<mojom::WorkspaceSummaryPtr> BuildSummaries();
  mojom::SettingsPtr BuildSettings();
  void NotifySettings();
  bool ShowFileDialog(DialogPurpose purpose);
  void OnExportWritten(bool success);
  void OnImportParsed(ImportOutcome outcome);
  void FinishImport(mojom::ImportResultPtr result);

  mojo::Receiver<mojom::PageHandler> receiver_;
  mojo::Remote<mojom::Page> page_;
  raw_ptr<content::WebContents> web_contents_;
  raw_ptr<Profile> profile_;
  raw_ptr<WorkspaceService> service_;
  PrefChangeRegistrar pref_registrar_;

  scoped_refptr<ui::SelectFileDialog> select_file_dialog_;
  DialogPurpose dialog_purpose_ = DialogPurpose::kNone;
  ExportWorkspacesCallback export_callback_;
  ImportWorkspacesCallback import_callback_;

  base::ScopedObservation<WorkspaceService, WorkspaceService::Observer>
      service_observation_{this};
  base::WeakPtrFactory<WorkspacesPageHandler> weak_factory_{this};
};

}  // namespace orbverse::workspaces

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_WORKSPACES_WORKSPACES_PAGE_HANDLER_H_
