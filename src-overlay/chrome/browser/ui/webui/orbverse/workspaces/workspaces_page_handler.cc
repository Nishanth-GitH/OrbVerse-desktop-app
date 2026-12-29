// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/webui/orbverse/workspaces/workspaces_page_handler.h"

#include <algorithm>
#include <set>
#include <utility>

#include "base/files/file_path.h"
#include "base/files/file_util.h"
#include "base/functional/bind.h"
#include "base/strings/stringprintf.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/thread_pool.h"
#include "base/time/time.h"
#include "chrome/browser/orbverse/workspaces/workspace.h"
#include "chrome/browser/orbverse/workspaces/workspace_commands.h"
#include "chrome/browser/orbverse/workspaces/workspace_prefs.h"
#include "chrome/browser/orbverse/workspaces/workspace_service_factory.h"
#include "chrome/browser/orbverse/workspaces/workspace_window_controller.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/select_file_policy/chrome_select_file_policy.h"
#include "chrome/grit/generated_resources.h"
#include "components/prefs/pref_service.h"
#include "components/tabs/public/tab_interface.h"
#include "components/version_info/version_info.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/shell_dialogs/selected_file_info.h"

namespace orbverse::workspaces {

namespace {

std::u16string DescribeWorkspace(const Workspace& workspace,
                                 mojom::WorkspaceState state) {
  std::u16string text = l10n_util::GetPluralStringFUTF16(
      IDS_ORB_WORKSPACES_TAB_COUNT, static_cast<int>(workspace.tabs.size()));
  const size_t groups = CountUsedGroups(workspace);
  if (groups > 0) {
    text = l10n_util::GetStringFUTF16(
        IDS_ORB_WORKSPACES_DETAIL_JOIN, text,
        l10n_util::GetPluralStringFUTF16(IDS_ORB_WORKSPACES_GROUP_COUNT,
                                         static_cast<int>(groups)));
  }
  if (state == mojom::WorkspaceState::kCurrent) {
    text = l10n_util::GetStringFUTF16(
        IDS_ORB_WORKSPACES_DETAIL_JOIN, text,
        l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_OPEN_HERE));
  } else if (state == mojom::WorkspaceState::kOpenInOtherWindow) {
    text = l10n_util::GetStringFUTF16(
        IDS_ORB_WORKSPACES_DETAIL_JOIN, text,
        l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_OPEN_ELSEWHERE));
  }
  return text;
}

mojom::ImportStatus ToMojo(ImportStatus status) {
  switch (status) {
    case ImportStatus::kOk:
      return mojom::ImportStatus::kOk;
    case ImportStatus::kCancelled:
      return mojom::ImportStatus::kCancelled;
    case ImportStatus::kTooLarge:
      return mojom::ImportStatus::kTooLarge;
    case ImportStatus::kNotJson:
      return mojom::ImportStatus::kNotJson;
    case ImportStatus::kWrongFormat:
      return mojom::ImportStatus::kWrongFormat;
    case ImportStatus::kNewerVersion:
      return mojom::ImportStatus::kNewerVersion;
    case ImportStatus::kInvalid:
      return mojom::ImportStatus::kInvalid;
    case ImportStatus::kNothingToImport:
      return mojom::ImportStatus::kNothingToImport;
    case ImportStatus::kNoRoom:
      return mojom::ImportStatus::kNoRoom;
  }
  return mojom::ImportStatus::kInvalid;
}

std::string ImportMessage(ImportStatus status,
                          size_t imported,
                          size_t skipped_tabs) {
  int id = 0;
  switch (status) {
    case ImportStatus::kOk: {
      std::u16string text = l10n_util::GetPluralStringFUTF16(
          IDS_ORB_WORKSPACES_IMPORTED, static_cast<int>(imported));
      if (skipped_tabs > 0) {
        text += u" " + l10n_util::GetPluralStringFUTF16(
                           IDS_ORB_WORKSPACES_IMPORT_SKIPPED_TABS,
                           static_cast<int>(skipped_tabs));
      }
      return base::UTF16ToUTF8(text);
    }
    case ImportStatus::kCancelled:
      return std::string();
    case ImportStatus::kTooLarge:
      id = IDS_ORB_WORKSPACES_IMPORT_TOO_LARGE;
      break;
    case ImportStatus::kNotJson:
    case ImportStatus::kWrongFormat:
      id = IDS_ORB_WORKSPACES_IMPORT_WRONG_FILE;
      break;
    case ImportStatus::kNewerVersion:
      id = IDS_ORB_WORKSPACES_IMPORT_NEWER;
      break;
    case ImportStatus::kInvalid:
      id = IDS_ORB_WORKSPACES_IMPORT_INVALID;
      break;
    case ImportStatus::kNothingToImport:
      id = IDS_ORB_WORKSPACES_IMPORT_NOTHING;
      break;
    case ImportStatus::kNoRoom:
      id = IDS_ORB_WORKSPACES_IMPORT_FULL;
      break;
  }
  return l10n_util::GetStringUTF8(id);
}

ImportOutcome ReadAndParseImport(const base::FilePath& path,
                                 const ImportContext& context) {
  std::string contents;
  if (!base::ReadFileToStringWithMaxSize(path, &contents,
                                         kMaxImportFileSize)) {
    ImportOutcome outcome;
    // ReadFileToStringWithMaxSize also fails for unreadable files; both are
    // reported as "too large" only when the file really is.
    std::optional<int64_t> size = base::GetFileSize(path);
    outcome.status = size && static_cast<size_t>(*size) > kMaxImportFileSize
                         ? ImportStatus::kTooLarge
                         : ImportStatus::kInvalid;
    return outcome;
  }
  return ParseImport(contents, context);
}

bool WriteExport(const base::FilePath& path, const std::string& data) {
  return base::WriteFile(path, data);
}

}  // namespace

WorkspacesPageHandler::WorkspacesPageHandler(
    mojo::PendingReceiver<mojom::PageHandler> receiver,
    mojo::PendingRemote<mojom::Page> page,
    content::WebContents* web_contents)
    : receiver_(this, std::move(receiver)),
      page_(std::move(page)),
      web_contents_(web_contents),
      profile_(Profile::FromBrowserContext(web_contents->GetBrowserContext())),
      service_(WorkspaceServiceFactory::GetForProfile(profile_)) {
  if (service_) {
    service_observation_.Observe(service_.get());
  }
  pref_registrar_.Init(profile_->GetPrefs());
  static constexpr const char* kWatchedPrefs[] = {
      prefs::kLazyLoad, prefs::kConfirmDelete, prefs::kShortcutsEnabled};
  for (const char* pref : kWatchedPrefs) {
    pref_registrar_.Add(
        pref, base::BindRepeating(&WorkspacesPageHandler::NotifySettings,
                                  base::Unretained(this)));
  }
}

WorkspacesPageHandler::~WorkspacesPageHandler() {
  if (select_file_dialog_) {
    select_file_dialog_->ListenerDestroyed();
  }
}

WorkspaceWindowController* WorkspacesPageHandler::GetController() {
  tabs::TabInterface* tab =
      tabs::TabInterface::MaybeGetFromContents(web_contents_);
  BrowserWindowInterface* browser =
      tab ? tab->GetBrowserWindowInterface() : nullptr;
  return browser ? WorkspaceWindowController::From(browser) : nullptr;
}

std::vector<mojom::WorkspaceSummaryPtr>
WorkspacesPageHandler::BuildSummaries() {
  std::vector<mojom::WorkspaceSummaryPtr> out;
  if (!service_ || !service_->loaded()) {
    return out;
  }
  WorkspaceWindowController* controller = GetController();
  for (const Workspace* workspace : service_->GetAll()) {
    auto summary = mojom::WorkspaceSummary::New();
    summary->id = workspace->id.AsLowercaseString();
    summary->name = base::UTF16ToUTF8(workspace->name);
    summary->color = std::string(ColorToString(workspace->color));
    summary->tab_count = static_cast<uint32_t>(workspace->tabs.size());
    summary->group_count = static_cast<uint32_t>(CountUsedGroups(*workspace));
    if (controller && controller->bound_id() == workspace->id) {
      summary->state = mojom::WorkspaceState::kCurrent;
    } else if (WorkspaceWindowController::FindWindowShowing(profile_,
                                                            workspace->id)) {
      summary->state = mojom::WorkspaceState::kOpenInOtherWindow;
    } else {
      summary->state = mojom::WorkspaceState::kNotOpen;
    }
    summary->description =
        base::UTF16ToUTF8(DescribeWorkspace(*workspace, summary->state));
    out.push_back(std::move(summary));
  }
  return out;
}

mojom::SettingsPtr WorkspacesPageHandler::BuildSettings() {
  auto settings = mojom::Settings::New();
  PrefService* prefs = profile_->GetPrefs();
  settings->lazy_load = prefs->GetBoolean(prefs::kLazyLoad);
  settings->confirm_delete = prefs->GetBoolean(prefs::kConfirmDelete);
  settings->shortcuts_enabled = prefs->GetBoolean(prefs::kShortcutsEnabled);
  settings->can_save = service_ && service_->can_save();
  settings->can_add = service_ && service_->CanAdd();
  return settings;
}

void WorkspacesPageHandler::NotifySettings() {
  page_->OnSettingsChanged(BuildSettings());
}

void WorkspacesPageHandler::GetWorkspaces(GetWorkspacesCallback callback) {
  std::move(callback).Run(BuildSummaries());
}

void WorkspacesPageHandler::GetSettings(GetSettingsCallback callback) {
  std::move(callback).Run(BuildSettings());
}

void WorkspacesPageHandler::CreateWorkspace(const std::string& name,
                                            CreateWorkspaceCallback callback) {
  WorkspaceWindowController* controller = GetController();
  if (!controller) {
    std::move(callback).Run(false);
    return;
  }
  std::u16string clean = SanitizeName(base::UTF8ToUTF16(name));
  if (clean.empty()) {
    clean = SuggestWorkspaceName(controller->browser());
  }
  std::move(callback).Run(controller->CreateWorkspace(clean));
}

void WorkspacesPageHandler::RenameWorkspace(const std::string& id,
                                            const std::string& name,
                                            RenameWorkspaceCallback callback) {
  std::move(callback).Run(
      service_ && service_->Rename(base::Uuid::ParseCaseInsensitive(id),
                                   base::UTF8ToUTF16(name)));
}

void WorkspacesPageHandler::OpenWorkspace(const std::string& id) {
  if (WorkspaceWindowController* controller = GetController()) {
    controller->Open(base::Uuid::ParseCaseInsensitive(id));
  }
}

void WorkspacesPageHandler::DeleteWorkspace(const std::string& id,
                                            DeleteWorkspaceCallback callback) {
  // Never closes tabs: a window that shows the workspace keeps its tabs and
  // becomes unsaved (plan 10.2, 10.3).
  std::move(callback).Run(
      service_ && service_->Delete(base::Uuid::ParseCaseInsensitive(id)));
}

void WorkspacesPageHandler::UndoDelete(const std::string& id,
                                       UndoDeleteCallback callback) {
  std::move(callback).Run(
      service_ && service_->UndoDelete(base::Uuid::ParseCaseInsensitive(id)));
}

void WorkspacesPageHandler::MoveWorkspace(const std::string& id,
                                          uint32_t new_index) {
  if (service_) {
    service_->Move(base::Uuid::ParseCaseInsensitive(id), new_index);
  }
}

void WorkspacesPageHandler::SetLazyLoad(bool enabled) {
  profile_->GetPrefs()->SetBoolean(prefs::kLazyLoad, enabled);
}

void WorkspacesPageHandler::SetConfirmDelete(bool enabled) {
  profile_->GetPrefs()->SetBoolean(prefs::kConfirmDelete, enabled);
}

void WorkspacesPageHandler::SetShortcutsEnabled(bool enabled) {
  profile_->GetPrefs()->SetBoolean(prefs::kShortcutsEnabled, enabled);
}

bool WorkspacesPageHandler::ShowFileDialog(DialogPurpose purpose) {
  if (dialog_purpose_ != DialogPurpose::kNone) {
    return false;
  }
  dialog_purpose_ = purpose;
  select_file_dialog_ = ui::SelectFileDialog::Create(
      this, std::make_unique<ChromeSelectFilePolicy>(web_contents_));
  ui::SelectFileDialog::FileTypeInfo file_types;
  file_types.extensions = {{FILE_PATH_LITERAL("json")}};
  file_types.include_all_files = true;
  base::FilePath default_path;
  std::u16string title;
  ui::SelectFileDialog::Type type;
  if (purpose == DialogPurpose::kExport) {
    type = ui::SelectFileDialog::SELECT_SAVEAS_FILE;
    title = l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_EXPORT_TITLE);
    base::Time::Exploded now;
    base::Time::Now().LocalExplode(&now);
    const std::string date = base::StringPrintf(
        "%04d-%02d-%02d", now.year, now.month, now.day_of_month);
    default_path =
        base::FilePath::FromUTF8Unsafe("Orbverse workspaces " + date + ".json");
  } else {
    type = ui::SelectFileDialog::SELECT_OPEN_FILE;
    title = l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_IMPORT_TITLE);
  }
  select_file_dialog_->SelectFile(type, title, default_path, &file_types,
                                  /*file_type_index=*/1,
                                  FILE_PATH_LITERAL("json"),
                                  web_contents_->GetTopLevelNativeWindow());
  return true;
}

void WorkspacesPageHandler::ExportWorkspaces(
    ExportWorkspacesCallback callback) {
  if (!service_ || !service_->loaded() || service_->size() == 0 ||
      !ShowFileDialog(DialogPurpose::kExport)) {
    std::move(callback).Run(false, std::string());
    return;
  }
  export_callback_ = std::move(callback);
}

void WorkspacesPageHandler::ImportWorkspaces(
    ImportWorkspacesCallback callback) {
  auto busy = [] {
    auto result = mojom::ImportResult::New();
    result->status = mojom::ImportStatus::kCancelled;
    return result;
  };
  if (!service_ || !service_->loaded()) {
    std::move(callback).Run(busy());
    return;
  }
  if (!service_->CanAdd()) {
    auto result = busy();
    result->status = mojom::ImportStatus::kNoRoom;
    result->message = ImportMessage(ImportStatus::kNoRoom, 0, 0);
    std::move(callback).Run(std::move(result));
    return;
  }
  if (!ShowFileDialog(DialogPurpose::kImport)) {
    std::move(callback).Run(busy());
    return;
  }
  import_callback_ = std::move(callback);
}

void WorkspacesPageHandler::FileSelected(const ui::SelectedFileInfo& file,
                                         int index) {
  const DialogPurpose purpose = dialog_purpose_;
  dialog_purpose_ = DialogPurpose::kNone;
  select_file_dialog_.reset();
  const base::FilePath path = file.path();

  if (purpose == DialogPurpose::kExport) {
    const std::string app = "Orbverse " +
                            std::string(version_info::GetVersionNumber());
    const std::string data =
        service_ ? ExportToJson(service_->GetAll(), base::Time::Now(), app)
                 : std::string();
    if (data.empty()) {
      OnExportWritten(false);
      return;
    }
    base::ThreadPool::PostTaskAndReplyWithResult(
        FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
        base::BindOnce(&WriteExport, path, data),
        base::BindOnce(&WorkspacesPageHandler::OnExportWritten,
                       weak_factory_.GetWeakPtr()));
    return;
  }

  if (purpose == DialogPurpose::kImport && service_) {
    ImportContext context;
    for (const Workspace* workspace : service_->GetAll()) {
      context.existing_ids.insert(workspace->id);
      context.existing_names.insert(workspace->name);
    }
    context.room = kMaxWorkspaces - std::min(kMaxWorkspaces, service_->size());
    context.now = base::Time::Now();
    context.fallback_name =
        l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_IMPORTED_NAME);
    // JSON is parsed with base::JSONReader (Rust parser, memory-safe) on a
    // background sequence (plan 9.3).
    base::ThreadPool::PostTaskAndReplyWithResult(
        FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
        base::BindOnce(&ReadAndParseImport, path, context),
        base::BindOnce(&WorkspacesPageHandler::OnImportParsed,
                       weak_factory_.GetWeakPtr()));
  }
}

void WorkspacesPageHandler::FileSelectionCanceled() {
  const DialogPurpose purpose = dialog_purpose_;
  dialog_purpose_ = DialogPurpose::kNone;
  select_file_dialog_.reset();
  if (purpose == DialogPurpose::kExport && export_callback_) {
    std::move(export_callback_).Run(false, std::string());
  } else if (purpose == DialogPurpose::kImport && import_callback_) {
    auto result = mojom::ImportResult::New();
    result->status = mojom::ImportStatus::kCancelled;
    std::move(import_callback_).Run(std::move(result));
  }
}

void WorkspacesPageHandler::OnExportWritten(bool success) {
  if (export_callback_) {
    std::move(export_callback_)
        .Run(success, l10n_util::GetStringUTF8(
                          success ? IDS_ORB_WORKSPACES_EXPORTED
                                  : IDS_ORB_WORKSPACES_EXPORT_FAILED));
  }
}

void WorkspacesPageHandler::OnImportParsed(ImportOutcome outcome) {
  auto result = mojom::ImportResult::New();
  size_t imported = 0;
  if (outcome.status == ImportStatus::kOk && service_) {
    imported = service_->Import(std::move(outcome.workspaces));
    if (imported == 0) {
      outcome.status = ImportStatus::kNothingToImport;
    }
  }
  result->status = ToMojo(outcome.status);
  result->imported_count = static_cast<uint32_t>(imported);
  result->skipped_tabs = static_cast<uint32_t>(outcome.skipped_tabs);
  result->message = ImportMessage(outcome.status, imported,
                                  outcome.skipped_tabs);
  FinishImport(std::move(result));
}

void WorkspacesPageHandler::FinishImport(mojom::ImportResultPtr result) {
  if (import_callback_) {
    std::move(import_callback_).Run(std::move(result));
  }
}

void WorkspacesPageHandler::OnWorkspacesLoaded() {
  OnWorkspacesChanged();
}

void WorkspacesPageHandler::OnWorkspacesChanged() {
  page_->OnWorkspacesChanged(BuildSummaries());
  NotifySettings();
}

}  // namespace orbverse::workspaces
