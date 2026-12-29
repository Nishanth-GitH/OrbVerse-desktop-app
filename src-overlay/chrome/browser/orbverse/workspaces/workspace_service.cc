// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/workspaces/workspace_service.h"

#include <algorithm>
#include <utility>

#include "base/functional/bind.h"
#include "chrome/browser/orbverse/workspaces/workspace_json.h"
#include "chrome/browser/orbverse/workspaces/workspace_prefs.h"
#include "components/prefs/pref_service.h"

namespace orbverse::workspaces {

WorkspaceService::PendingDeletion::PendingDeletion() = default;
WorkspaceService::PendingDeletion::PendingDeletion(PendingDeletion&&) = default;
WorkspaceService::PendingDeletion& WorkspaceService::PendingDeletion::operator=(
    PendingDeletion&&) = default;
WorkspaceService::PendingDeletion::~PendingDeletion() = default;

WorkspaceService::WorkspaceService(
    PrefService* prefs,
    const base::FilePath& profile_dir,
    scoped_refptr<base::SequencedTaskRunner> file_task_runner)
    : prefs_(prefs) {
  // base::Unretained: `store_` is owned by this and destroyed first.
  WorkspaceStore::DataProvider provider = base::BindRepeating(
      &WorkspaceService::BuildStoreValue, base::Unretained(this));
  if (file_task_runner) {
    store_ = std::make_unique<WorkspaceStore>(profile_dir, std::move(provider),
                                              std::move(file_task_runner));
  } else {
    store_ =
        std::make_unique<WorkspaceStore>(profile_dir, std::move(provider));
  }
  store_->Load(base::BindOnce(&WorkspaceService::OnStoreLoaded,
                              weak_factory_.GetWeakPtr()));
}

WorkspaceService::~WorkspaceService() = default;

void WorkspaceService::Shutdown() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  // Deletions not undone by now are final.
  pending_deletions_.clear();
  if (loaded_) {
    store_->CommitNow();
  }
}

void WorkspaceService::AddObserver(Observer* observer) {
  observers_.AddObserver(observer);
}

void WorkspaceService::RemoveObserver(Observer* observer) {
  observers_.RemoveObserver(observer);
}

void WorkspaceService::RunWhenLoaded(base::OnceClosure callback) {
  if (loaded_) {
    std::move(callback).Run();
    return;
  }
  on_loaded_.push_back(std::move(callback));
}

std::vector<const Workspace*> WorkspaceService::GetAll() const {
  std::vector<const Workspace*> out;
  out.reserve(workspaces_.size());
  for (const Workspace& workspace : workspaces_) {
    out.push_back(&workspace);
  }
  return out;
}

const Workspace* WorkspaceService::Get(const base::Uuid& id) const {
  for (const Workspace& workspace : workspaces_) {
    if (workspace.id == id) {
      return &workspace;
    }
  }
  return nullptr;
}

Workspace* WorkspaceService::GetMutable(const base::Uuid& id) {
  return const_cast<Workspace*>(std::as_const(*this).Get(id));
}

std::optional<size_t> WorkspaceService::IndexOf(const base::Uuid& id) const {
  for (size_t i = 0; i < workspaces_.size(); ++i) {
    if (workspaces_[i].id == id) {
      return i;
    }
  }
  return std::nullopt;
}

bool WorkspaceService::CanAdd(size_t count) const {
  return loaded_ &&
         workspaces_.size() + pending_deletions_.size() + count <=
             kMaxWorkspaces;
}

bool WorkspaceService::HasName(const std::u16string& name) const {
  return std::ranges::any_of(workspaces_, [&name](const Workspace& workspace) {
    return workspace.name == name;
  });
}

const Workspace* WorkspaceService::Create(const std::u16string& name) {
  return CreateWithTabs(name, {}, {}, 0);
}

const Workspace* WorkspaceService::CreateWithTabs(
    const std::u16string& name,
    std::vector<WorkspaceTab> tabs,
    std::vector<WorkspaceGroup> groups,
    int active_tab_index) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (!CanAdd()) {
    return nullptr;
  }
  Workspace workspace;
  workspace.id = base::Uuid::GenerateRandomV4();
  workspace.name = name;
  workspace.tabs = std::move(tabs);
  workspace.groups = std::move(groups);
  workspace.active_tab_index = active_tab_index;
  workspace.created = base::Time::Now();
  workspace.modified = workspace.created;
  Normalize(workspace);
  if (workspace.name.empty()) {
    return nullptr;
  }
  workspaces_.push_back(std::move(workspace));
  Save();
  NotifyChanged();
  return &workspaces_.back();
}

bool WorkspaceService::Rename(const base::Uuid& id,
                              const std::u16string& name) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  Workspace* workspace = GetMutable(id);
  const std::u16string clean = SanitizeName(name);
  if (!workspace || clean.empty()) {
    return false;
  }
  if (workspace->name == clean) {
    return true;
  }
  workspace->name = clean;
  workspace->modified = base::Time::Now();
  Save();
  NotifyChanged();
  return true;
}

bool WorkspaceService::SetTabs(const base::Uuid& id,
                               std::vector<WorkspaceTab> tabs,
                               std::vector<WorkspaceGroup> groups,
                               int active_tab_index) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  Workspace* workspace = GetMutable(id);
  if (!workspace) {
    return false;
  }
  const size_t old_tabs = workspace->tabs.size();
  const size_t old_groups = CountUsedGroups(*workspace);
  workspace->tabs = std::move(tabs);
  workspace->groups = std::move(groups);
  workspace->active_tab_index = active_tab_index;
  workspace->modified = base::Time::Now();
  Normalize(*workspace);
  Save();
  if (old_tabs != workspace->tabs.size() ||
      old_groups != CountUsedGroups(*workspace)) {
    NotifyChanged();
  }
  return true;
}

bool WorkspaceService::Move(const base::Uuid& id, size_t new_index) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  std::optional<size_t> index = IndexOf(id);
  if (!index || workspaces_.empty()) {
    return false;
  }
  new_index = std::min(new_index, workspaces_.size() - 1);
  if (new_index == *index) {
    return true;
  }
  Workspace moving = std::move(workspaces_[*index]);
  workspaces_.erase(workspaces_.begin() + *index);
  workspaces_.insert(workspaces_.begin() + new_index, std::move(moving));
  Save();
  NotifyChanged();
  return true;
}

void WorkspaceService::MarkOpened(const base::Uuid& id) {
  if (Workspace* workspace = GetMutable(id)) {
    workspace->last_opened = base::Time::Now();
    Save();
  }
}

bool WorkspaceService::Delete(const base::Uuid& id) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  std::optional<size_t> index = IndexOf(id);
  if (!index) {
    return false;
  }
  PendingDeletion pending;
  pending.workspace = std::move(workspaces_[*index]);
  pending.index = *index;
  pending.timer = std::make_unique<base::OneShotTimer>();
  pending.timer->Start(FROM_HERE, kUndoDeleteWindow,
                       base::BindOnce(&WorkspaceService::FinishDeletion,
                                      weak_factory_.GetWeakPtr(), id));
  workspaces_.erase(workspaces_.begin() + *index);
  pending_deletions_[id] = std::move(pending);
  Save();
  for (Observer& observer : observers_) {
    observer.OnWorkspaceDeleted(id);
  }
  NotifyChanged();
  return true;
}

bool WorkspaceService::UndoDelete(const base::Uuid& id) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  auto it = pending_deletions_.find(id);
  if (it == pending_deletions_.end()) {
    return false;
  }
  PendingDeletion pending = std::move(it->second);
  pending_deletions_.erase(it);
  const size_t index = std::min(pending.index, workspaces_.size());
  workspaces_.insert(workspaces_.begin() + index,
                     std::move(pending.workspace));
  Save();
  for (Observer& observer : observers_) {
    observer.OnWorkspaceRestored(id);
  }
  NotifyChanged();
  return true;
}

bool WorkspaceService::IsPendingDeletion(const base::Uuid& id) const {
  return pending_deletions_.contains(id);
}

void WorkspaceService::FinishDeletion(const base::Uuid& id) {
  pending_deletions_.erase(id);
}

void WorkspaceService::FinishPendingDeletionsForTesting() {
  pending_deletions_.clear();
}

size_t WorkspaceService::Import(std::vector<Workspace> workspaces) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  size_t added = 0;
  for (Workspace& workspace : workspaces) {
    if (!CanAdd() || Get(workspace.id) || IsPendingDeletion(workspace.id)) {
      continue;
    }
    Normalize(workspace);
    if (workspace.name.empty() || workspace.tabs.empty()) {
      continue;
    }
    workspaces_.push_back(std::move(workspace));
    ++added;
  }
  if (added) {
    Save();
    NotifyChanged();
  }
  return added;
}

void WorkspaceService::SetPendingSwitch(std::optional<PendingSwitch> pending) {
  pending_switch_ = std::move(pending);
  Save();
}

void WorkspaceService::CommitNow() {
  if (loaded_) {
    store_->CommitNow();
  }
}

bool WorkspaceService::can_save() const {
  return loaded_ && store_->last_write_succeeded();
}

bool WorkspaceService::IsLazyLoadEnabled(const Workspace& workspace) const {
  switch (workspace.lazy_load) {
    case Workspace::LazyLoad::kOn:
      return true;
    case Workspace::LazyLoad::kOff:
      return false;
    case Workspace::LazyLoad::kInherit:
      break;
  }
  return !prefs_ || prefs_->GetBoolean(prefs::kLazyLoad);
}

void WorkspaceService::OnStoreLoaded(WorkspaceStore::LoadResult result) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  load_status_ = result.status;
  workspaces_ = std::move(result.data.workspaces);
  pending_switch_ = std::move(result.data.pending_switch);
  loaded_ = true;
  if (result.status == WorkspaceStore::LoadStatus::kLoadedFromBackup ||
      result.status == WorkspaceStore::LoadStatus::kCorrupt ||
      result.status == WorkspaceStore::LoadStatus::kNewerVersion) {
    // Write a good main file again right away.
    Save();
  }
  std::vector<base::OnceClosure> callbacks = std::move(on_loaded_);
  for (base::OnceClosure& callback : callbacks) {
    std::move(callback).Run();
  }
  for (Observer& observer : observers_) {
    observer.OnWorkspacesLoaded();
  }
}

base::DictValue WorkspaceService::BuildStoreValue() const {
  return StoreToValue(workspaces_, pending_switch_);
}

void WorkspaceService::Save() {
  if (loaded_) {
    store_->ScheduleSave();
  }
}

void WorkspaceService::NotifyWindowBindingsChanged() {
  NotifyChanged();
}

void WorkspaceService::NotifyChanged() {
  for (Observer& observer : observers_) {
    observer.OnWorkspacesChanged();
  }
}

}  // namespace orbverse::workspaces
