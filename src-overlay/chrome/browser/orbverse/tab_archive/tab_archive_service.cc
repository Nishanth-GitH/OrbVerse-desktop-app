// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/tab_archive/tab_archive_service.h"

#include <algorithm>
#include <utility>

#include "base/functional/bind.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_store.h"
#include "components/history/core/browser/history_types.h"

namespace orbverse::tab_archive {

TabArchiveService::TabArchiveService(
    const base::FilePath& profile_dir,
    history::HistoryService* history,
    scoped_refptr<base::SequencedTaskRunner> file_task_runner) {
  if (!file_task_runner) {
    file_task_runner = TabArchiveStore::CreateTaskRunner();
  }
  // base::Unretained: the store is owned by this service and destroyed
  // first.
  store_ = std::make_unique<TabArchiveStore>(
      profile_dir,
      base::BindRepeating(&TabArchiveService::BuildStoreValue,
                          base::Unretained(this)),
      std::move(file_task_runner));
  store_->Load(base::BindOnce(&TabArchiveService::OnLoaded,
                              weak_factory_.GetWeakPtr()));
  if (history) {
    history_observation_.Observe(history);
  }
}

TabArchiveService::~TabArchiveService() = default;

void TabArchiveService::Shutdown() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  history_observation_.Reset();
  if (store_) {
    store_->CommitNow();
  }
}

void TabArchiveService::AddObserver(Observer* observer) {
  observers_.AddObserver(observer);
}

void TabArchiveService::RemoveObserver(Observer* observer) {
  observers_.RemoveObserver(observer);
}

void TabArchiveService::OnLoaded(ArchiveData data) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  // Tabs archived while the file was loading are newer than the file.
  const bool had_pending = !tabs_.empty();
  std::vector<ArchivedTab> merged = std::move(tabs_);
  merged.insert(merged.end(), std::make_move_iterator(data.tabs.begin()),
                std::make_move_iterator(data.tabs.end()));
  Normalize(merged);
  tabs_ = std::move(merged);
  for (const auto& [workspace, time] : data.seen) {
    base::Time& seen = seen_[workspace];
    seen = std::max(seen, time);
  }
  loaded_ = true;
  if (had_pending) {
    Changed();
    return;
  }
  // Nothing new to write; only tell the buttons the entries are there.
  for (Observer& observer : observers_) {
    observer.OnTabArchiveChanged();
  }
}

void TabArchiveService::Add(std::vector<ArchivedTab> tabs) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (tabs.empty()) {
    return;
  }
  tabs.insert(tabs.end(), std::make_move_iterator(tabs_.begin()),
              std::make_move_iterator(tabs_.end()));
  Normalize(tabs);
  tabs_ = std::move(tabs);
  Changed();
}

std::vector<const ArchivedTab*> TabArchiveService::GetForWorkspace(
    std::string_view workspace_id) const {
  std::vector<const ArchivedTab*> result;
  for (const ArchivedTab& tab : tabs_) {
    if (tab.workspace_id == workspace_id) {
      result.push_back(&tab);
    }
  }
  return result;
}

size_t TabArchiveService::CountForWorkspace(
    std::string_view workspace_id) const {
  return static_cast<size_t>(
      std::count_if(tabs_.begin(), tabs_.end(), [&](const ArchivedTab& tab) {
        return tab.workspace_id == workspace_id;
      }));
}

bool TabArchiveService::HasUnseen(std::string_view workspace_id) const {
  const auto it = seen_.find(std::string(workspace_id));
  const base::Time seen = it == seen_.end() ? base::Time() : it->second;
  return std::any_of(tabs_.begin(), tabs_.end(), [&](const ArchivedTab& tab) {
    return tab.workspace_id == workspace_id && tab.archived > seen;
  });
}

void TabArchiveService::MarkSeen(std::string_view workspace_id) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (!HasUnseen(workspace_id)) {
    return;
  }
  seen_[std::string(workspace_id)] = base::Time::Now();
  Changed();
}

std::optional<ArchivedTab> TabArchiveService::Take(std::string_view id) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  auto it = std::find_if(tabs_.begin(), tabs_.end(),
                         [&](const ArchivedTab& tab) { return tab.id == id; });
  if (it == tabs_.end()) {
    return std::nullopt;
  }
  ArchivedTab tab = std::move(*it);
  tabs_.erase(it);
  Changed();
  return tab;
}

std::vector<ArchivedTab> TabArchiveService::TakeAllForWorkspace(
    std::string_view workspace_id) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  std::vector<ArchivedTab> taken;
  std::vector<ArchivedTab> kept;
  for (ArchivedTab& tab : tabs_) {
    (tab.workspace_id == workspace_id ? taken : kept).push_back(std::move(tab));
  }
  tabs_ = std::move(kept);
  if (!taken.empty()) {
    Changed();
  }
  return taken;
}

bool TabArchiveService::Remove(std::string_view id) {
  return Take(id).has_value();
}

void TabArchiveService::ClearWorkspace(std::string_view workspace_id) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  const size_t before = tabs_.size();
  std::erase_if(tabs_, [&](const ArchivedTab& tab) {
    return tab.workspace_id == workspace_id;
  });
  if (tabs_.size() != before) {
    ChangedAndCommit();
  }
}

void TabArchiveService::ClearAll() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (tabs_.empty() && seen_.empty()) {
    return;
  }
  tabs_.clear();
  seen_.clear();
  ChangedAndCommit();
}

void TabArchiveService::RemoveForHistoryDeletion(
    bool all_history,
    base::Time begin,
    base::Time end,
    const std::optional<std::set<GURL>>& restrict,
    const std::set<GURL>& deleted_urls) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (all_history) {
    ClearAll();
    return;
  }
  const bool has_range = begin < end;
  const size_t before = tabs_.size();
  std::erase_if(tabs_, [&](const ArchivedTab& tab) {
    if (deleted_urls.contains(tab.url)) {
      return true;
    }
    if (!has_range) {
      return false;
    }
    if (restrict && !restrict->empty() && !restrict->contains(tab.url)) {
      return false;
    }
    // The tab's page was visited when it was last used (or later, until it
    // was archived): the deleted range covers its history.
    const bool used_in_range =
        tab.last_active >= begin && tab.last_active < end;
    const bool archived_in_range = tab.archived >= begin && tab.archived < end;
    return used_in_range || archived_in_range;
  });
  if (tabs_.size() != before) {
    ChangedAndCommit();
  }
}

void TabArchiveService::OnHistoryDeletions(
    history::HistoryService* history_service,
    const history::DeletionInfo& deletion_info) {
  // History expiry (90 days) is housekeeping, not the user deleting.
  if (deletion_info.is_from_expiration()) {
    return;
  }
  if (deletion_info.IsAllHistory()) {
    RemoveForHistoryDeletion(/*all_history=*/true, base::Time(), base::Time(),
                             std::nullopt, {});
    return;
  }
  std::set<GURL> deleted_urls;
  for (const history::URLRow& row : deletion_info.deleted_rows()) {
    deleted_urls.insert(row.url());
  }
  base::Time begin;
  base::Time end;
  if (deletion_info.time_range().IsValid()) {
    begin = deletion_info.time_range().begin();
    end = deletion_info.time_range().end();
    // An open end means "until now".
    if (end.is_null() || end.is_max()) {
      end = base::Time::Max();
    }
  }
  RemoveForHistoryDeletion(/*all_history=*/false, begin, end,
                           deletion_info.restrict_urls(), deleted_urls);
}

void TabArchiveService::HistoryServiceBeingDeleted(
    history::HistoryService* history_service) {
  history_observation_.Reset();
}

base::DictValue TabArchiveService::BuildStoreValue() const {
  ArchiveData data;
  data.tabs = tabs_;
  data.seen = seen_;
  return ArchiveToValue(data);
}

void TabArchiveService::Changed() {
  if (store_) {
    store_->ScheduleSave();
  }
  for (Observer& observer : observers_) {
    observer.OnTabArchiveChanged();
  }
}

void TabArchiveService::ChangedAndCommit() {
  Changed();
  // Deletions reach the disk at once, not after the commit interval.
  if (store_) {
    store_->CommitNow();
  }
}

}  // namespace orbverse::tab_archive
