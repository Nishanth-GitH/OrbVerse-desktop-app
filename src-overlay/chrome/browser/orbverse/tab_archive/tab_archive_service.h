// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_SERVICE_H_
#define CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_SERVICE_H_

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "base/files/file_path.h"
#include "base/functional/callback_forward.h"
#include "base/memory/scoped_refptr.h"
#include "base/memory/weak_ptr.h"
#include "base/observer_list.h"
#include "base/observer_list_types.h"
#include "base/scoped_observation.h"
#include "base/sequence_checker.h"
#include "base/task/sequenced_task_runner.h"
#include "base/time/time.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_entry.h"
#include "components/history/core/browser/history_service.h"
#include "components/history/core/browser/history_service_observer.h"
#include "components/keyed_service/core/keyed_service.h"

namespace orbverse::tab_archive {

class TabArchiveStore;

// The tab archive of one regular profile (docs/TAB-ARCHIVE.md): the list of
// archived tabs of every workspace, the per-workspace "panel last opened"
// times for the button's dot, and the file they are kept in. Knows nothing
// about windows: TabArchiveWindowController decides which tabs to archive
// and reopens them. Clears itself when the user deletes browsing history
// (Delete browsing data > Browsing history, or deleting single pages from
// History). No telemetry.
class TabArchiveService : public KeyedService,
                          public history::HistoryServiceObserver {
 public:
  class Observer : public base::CheckedObserver {
   public:
    // Entries were added, removed or marked seen.
    virtual void OnTabArchiveChanged() {}
  };

  // `history` may be null (tests). `file_task_runner` null = a thread-pool
  // sequence.
  TabArchiveService(
      const base::FilePath& profile_dir,
      history::HistoryService* history,
      scoped_refptr<base::SequencedTaskRunner> file_task_runner = nullptr);
  TabArchiveService(const TabArchiveService&) = delete;
  TabArchiveService& operator=(const TabArchiveService&) = delete;
  ~TabArchiveService() override;

  // KeyedService:
  void Shutdown() override;

  void AddObserver(Observer* observer);
  void RemoveObserver(Observer* observer);

  bool loaded() const { return loaded_; }

  // Adds `tabs` (newest first). Entries added before the file finished
  // loading are kept and merged in.
  void Add(std::vector<ArchivedTab> tabs);

  // Entries of `workspace_id` ("" = windows not saved to a workspace),
  // newest first.
  std::vector<const ArchivedTab*> GetForWorkspace(
      std::string_view workspace_id) const;
  size_t CountForWorkspace(std::string_view workspace_id) const;
  // Something was archived in `workspace_id` after its panel was last
  // opened (the button's dot).
  bool HasUnseen(std::string_view workspace_id) const;
  void MarkSeen(std::string_view workspace_id);

  // Removes the entry and returns it (to reopen it).
  std::optional<ArchivedTab> Take(std::string_view id);
  // Removes every entry of `workspace_id` and returns them, newest first.
  std::vector<ArchivedTab> TakeAllForWorkspace(std::string_view workspace_id);
  bool Remove(std::string_view id);
  // "Clear archive" in the panel: the entries of one workspace.
  void ClearWorkspace(std::string_view workspace_id);
  // Every entry of every workspace; written to disk at once.
  void ClearAll();

  // Applies a history deletion: everything for all-time deletions;
  // otherwise entries last used inside [begin, end) (limited to
  // `restrict_urls` when given) and entries whose address was deleted.
  void RemoveForHistoryDeletion(bool all_history,
                                base::Time begin,
                                base::Time end,
                                const std::optional<std::set<GURL>>& restrict,
                                const std::set<GURL>& deleted_urls);

  // history::HistoryServiceObserver:
  void OnHistoryDeletions(history::HistoryService* history_service,
                          const history::DeletionInfo& deletion_info) override;
  void HistoryServiceBeingDeleted(
      history::HistoryService* history_service) override;

  const std::vector<ArchivedTab>& all_for_testing() const { return tabs_; }

 private:
  void OnLoaded(ArchiveData data);
  base::DictValue BuildStoreValue() const;
  void Changed();
  void ChangedAndCommit();

  std::vector<ArchivedTab> tabs_;
  std::map<std::string, base::Time> seen_;
  bool loaded_ = false;
  base::ObserverList<Observer> observers_;
  base::ScopedObservation<history::HistoryService,
                          history::HistoryServiceObserver>
      history_observation_{this};

  SEQUENCE_CHECKER(sequence_checker_);

  // Last: destroyed first, while the model above still exists (its
  // destructor may flush a pending write through BuildStoreValue()).
  std::unique_ptr<TabArchiveStore> store_;
  base::WeakPtrFactory<TabArchiveService> weak_factory_{this};
};

}  // namespace orbverse::tab_archive

#endif  // CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_SERVICE_H_
