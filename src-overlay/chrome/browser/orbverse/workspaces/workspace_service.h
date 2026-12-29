// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_SERVICE_H_
#define CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_SERVICE_H_

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/files/file_path.h"
#include "base/functional/callback_forward.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/scoped_refptr.h"
#include "base/memory/weak_ptr.h"
#include "base/observer_list.h"
#include "base/observer_list_types.h"
#include "base/sequence_checker.h"
#include "base/task/sequenced_task_runner.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "base/uuid.h"
#include "chrome/browser/orbverse/workspaces/workspace.h"
#include "chrome/browser/orbverse/workspaces/workspace_store.h"
#include "components/keyed_service/core/keyed_service.h"

class PrefService;

namespace orbverse::workspaces {

// Owns the workspaces of one regular profile (docs/WORKSPACES-PROFILES-PLAN.md
// 4.1): the ordered list, the store file and an 8-second undo buffer for
// deletes. Knows nothing about windows; WorkspaceWindowController binds
// windows to workspaces and keeps their snapshots current.
class WorkspaceService : public KeyedService {
 public:
  class Observer : public base::CheckedObserver {
   public:
    // The store finished loading (also when there was no file).
    virtual void OnWorkspacesLoaded() {}
    // The list, the order, a name or a tab/group count changed.
    virtual void OnWorkspacesChanged() {}
    // `id` was soft-deleted. Windows showing it become unsaved.
    virtual void OnWorkspaceDeleted(const base::Uuid& id) {}
    // A soft delete of `id` was undone.
    virtual void OnWorkspaceRestored(const base::Uuid& id) {}
  };

  static constexpr base::TimeDelta kUndoDeleteWindow = base::Seconds(8);

  // `file_task_runner` is for tests; null uses a thread-pool sequence.
  WorkspaceService(
      PrefService* prefs,
      const base::FilePath& profile_dir,
      scoped_refptr<base::SequencedTaskRunner> file_task_runner = nullptr);
  WorkspaceService(const WorkspaceService&) = delete;
  WorkspaceService& operator=(const WorkspaceService&) = delete;
  ~WorkspaceService() override;

  // KeyedService:
  void Shutdown() override;

  void AddObserver(Observer* observer);
  void RemoveObserver(Observer* observer);

  bool loaded() const { return loaded_; }
  WorkspaceStore::LoadStatus load_status() const { return load_status_; }
  // Runs `callback` now if loaded, else when loading finishes.
  void RunWhenLoaded(base::OnceClosure callback);

  // Workspaces in display order; soft-deleted ones are left out.
  std::vector<const Workspace*> GetAll() const;
  const Workspace* Get(const base::Uuid& id) const;
  std::optional<size_t> IndexOf(const base::Uuid& id) const;
  size_t size() const { return workspaces_.size(); }
  bool CanAdd(size_t count = 1) const;
  bool HasName(const std::u16string& name) const;

  // Mutations. All return false / nullptr before loading finished, for
  // unknown ids, or when kMaxWorkspaces is reached.
  const Workspace* Create(const std::u16string& name);
  const Workspace* CreateWithTabs(const std::u16string& name,
                                  std::vector<WorkspaceTab> tabs,
                                  std::vector<WorkspaceGroup> groups,
                                  int active_tab_index);
  bool Rename(const base::Uuid& id, const std::u16string& name);
  // Replaces the tabs of `id` with a fresh window snapshot.
  bool SetTabs(const base::Uuid& id,
               std::vector<WorkspaceTab> tabs,
               std::vector<WorkspaceGroup> groups,
               int active_tab_index);
  bool Move(const base::Uuid& id, size_t new_index);
  void MarkOpened(const base::Uuid& id);
  // Soft delete: the workspace disappears at once and is gone for good after
  // kUndoDeleteWindow unless UndoDelete() is called.
  bool Delete(const base::Uuid& id);
  bool UndoDelete(const base::Uuid& id);
  bool IsPendingDeletion(const base::Uuid& id) const;
  // Adds imported workspaces at the end; returns how many were added.
  size_t Import(std::vector<Workspace> workspaces);

  // Crash journal (plan 10.1).
  void SetPendingSwitch(std::optional<PendingSwitch> pending);
  const std::optional<PendingSwitch>& pending_switch() const {
    return pending_switch_;
  }

  // Writes now (start of a switch). Pending deletions are not written.
  void CommitNow();
  // False when the last write failed: switching is blocked (plan 10.1).
  bool can_save() const;

  // Tells observers that a window's binding changed (rows show "Current",
  // "open in another window"...).
  void NotifyWindowBindingsChanged();

  PrefService* prefs() { return prefs_; }
  bool IsLazyLoadEnabled(const Workspace& workspace) const;

  // Test helpers.
  void FinishPendingDeletionsForTesting();
  WorkspaceStore* store_for_testing() { return store_.get(); }

 private:
  struct PendingDeletion {
    PendingDeletion();
    PendingDeletion(PendingDeletion&&);
    PendingDeletion& operator=(PendingDeletion&&);
    ~PendingDeletion();

    Workspace workspace;
    size_t index = 0;
    std::unique_ptr<base::OneShotTimer> timer;
  };

  Workspace* GetMutable(const base::Uuid& id);
  void OnStoreLoaded(WorkspaceStore::LoadResult result);
  void FinishDeletion(const base::Uuid& id);
  base::DictValue BuildStoreValue() const;
  void Save();
  void NotifyChanged();

  const raw_ptr<PrefService> prefs_;
  std::vector<Workspace> workspaces_;
  std::map<base::Uuid, PendingDeletion> pending_deletions_;
  std::optional<PendingSwitch> pending_switch_;
  bool loaded_ = false;
  WorkspaceStore::LoadStatus load_status_ = WorkspaceStore::LoadStatus::kNoFile;
  std::vector<base::OnceClosure> on_loaded_;
  base::ObserverList<Observer> observers_;

  SEQUENCE_CHECKER(sequence_checker_);

  // Last: destroyed first, while the model above still exists (the store's
  // destructor may flush a pending write through BuildStoreValue()).
  std::unique_ptr<WorkspaceStore> store_;
  base::WeakPtrFactory<WorkspaceService> weak_factory_{this};
};

}  // namespace orbverse::workspaces

#endif  // CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_SERVICE_H_
