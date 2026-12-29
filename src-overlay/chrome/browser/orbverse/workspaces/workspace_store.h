// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_STORE_H_
#define CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_STORE_H_

#include <optional>
#include <string>

#include "base/files/file_path.h"
#include "base/files/important_file_writer.h"
#include "base/functional/callback.h"
#include "base/memory/scoped_refptr.h"
#include "base/memory/weak_ptr.h"
#include "base/sequence_checker.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/orbverse/workspaces/workspace_json.h"

namespace orbverse::workspaces {

// Reads and writes <profile dir>/Orbverse/workspaces.json (plan 4.3).
// Writes are atomic (ImportantFileWriter); JSON is produced on the file
// sequence. A good file is copied to workspaces.json.bak after each load, and
// the backup is used when the main file is damaged. A file from a newer
// Orbverse is renamed to workspaces.json.newer and never overwritten.
class WorkspaceStore
    : public base::ImportantFileWriter::BackgroundDataSerializer {
 public:
  enum class LoadStatus {
    kNoFile,
    kLoaded,
    kLoadedFromBackup,
    // Main file and backup unreadable; the main file was renamed
    // workspaces.json.bad so it is kept for recovery by hand.
    kCorrupt,
    kNewerVersion,
  };

  struct LoadResult {
    LoadResult();
    LoadResult(LoadResult&&);
    LoadResult& operator=(LoadResult&&);
    ~LoadResult();

    LoadStatus status = LoadStatus::kNoFile;
    StoreData data;
  };

  using LoadCallback = base::OnceCallback<void(LoadResult)>;
  // Produces the current store contents on the owning sequence.
  using DataProvider = base::RepeatingCallback<base::DictValue()>;

  WorkspaceStore(const base::FilePath& profile_dir, DataProvider provider);
  // For tests: run file work on `task_runner`.
  WorkspaceStore(const base::FilePath& profile_dir,
                 DataProvider provider,
                 scoped_refptr<base::SequencedTaskRunner> task_runner);
  WorkspaceStore(const WorkspaceStore&) = delete;
  WorkspaceStore& operator=(const WorkspaceStore&) = delete;
  ~WorkspaceStore() override;

  static base::FilePath GetStorePath(const base::FilePath& profile_dir);

  void Load(LoadCallback callback);

  // Saves after the ImportantFileWriter commit interval (10 s).
  void ScheduleSave();
  // Writes pending data now (start of a switch, shutdown).
  void CommitNow();

  bool HasPendingWrite() const;
  // False after the last write failed (plan 10.1: switching is blocked).
  bool last_write_succeeded() const { return last_write_succeeded_; }

  // ImportantFileWriter::BackgroundDataSerializer:
  base::ImportantFileWriter::BackgroundDataProducerCallback
  GetSerializedDataProducerForBackgroundSequence() override;

 private:
  void OnLoaded(LoadCallback callback, LoadResult result);
  void OnWriteDone(bool success);

  const base::FilePath path_;
  DataProvider provider_;
  scoped_refptr<base::SequencedTaskRunner> task_runner_;
  base::ImportantFileWriter writer_;
  // Saving is off until Load() finished, so an empty model never overwrites
  // a file that has not been read yet; also off for a newer-version file.
  bool saving_enabled_ = false;
  bool last_write_succeeded_ = true;

  SEQUENCE_CHECKER(sequence_checker_);
  base::WeakPtrFactory<WorkspaceStore> weak_factory_{this};
};

}  // namespace orbverse::workspaces

#endif  // CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_STORE_H_
