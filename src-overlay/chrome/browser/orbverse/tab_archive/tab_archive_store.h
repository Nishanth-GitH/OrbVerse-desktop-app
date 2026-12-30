// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_STORE_H_
#define CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_STORE_H_

#include "base/files/file_path.h"
#include "base/files/important_file_writer.h"
#include "base/functional/callback.h"
#include "base/memory/scoped_refptr.h"
#include "base/memory/weak_ptr.h"
#include "base/sequence_checker.h"
#include "base/task/sequenced_task_runner.h"
#include "base/values.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_entry.h"

namespace orbverse::tab_archive {

// Reads and writes <profile dir>/Orbverse/tab_archive.json
// (docs/TAB-ARCHIVE.md "Storage"). Local only: the file is not synced and
// never leaves the computer. Writes are atomic (ImportantFileWriter) and the
// JSON is produced on the file sequence. A damaged file is renamed
// tab_archive.json.bad and the archive starts empty; a file from a newer
// Orbverse is renamed tab_archive.json.newer.
class TabArchiveStore
    : public base::ImportantFileWriter::BackgroundDataSerializer {
 public:
  using LoadCallback = base::OnceCallback<void(ArchiveData)>;
  // Produces the current contents on the owning sequence.
  using DataProvider = base::RepeatingCallback<base::DictValue()>;

  TabArchiveStore(const base::FilePath& profile_dir,
                  DataProvider provider,
                  scoped_refptr<base::SequencedTaskRunner> task_runner);
  TabArchiveStore(const TabArchiveStore&) = delete;
  TabArchiveStore& operator=(const TabArchiveStore&) = delete;
  ~TabArchiveStore() override;

  static base::FilePath GetStorePath(const base::FilePath& profile_dir);
  static scoped_refptr<base::SequencedTaskRunner> CreateTaskRunner();

  void Load(LoadCallback callback);
  // Saves after the ImportantFileWriter commit interval.
  void ScheduleSave();
  // Writes pending data now (shutdown, "Clear archive").
  void CommitNow();

  // ImportantFileWriter::BackgroundDataSerializer:
  base::ImportantFileWriter::BackgroundDataProducerCallback
  GetSerializedDataProducerForBackgroundSequence() override;

 private:
  void OnLoaded(LoadCallback callback, ArchiveData data);

  const base::FilePath path_;
  DataProvider provider_;
  scoped_refptr<base::SequencedTaskRunner> task_runner_;
  base::ImportantFileWriter writer_;
  // Off until Load() finished, so an empty archive never overwrites a file
  // that has not been read yet.
  bool saving_enabled_ = false;

  SEQUENCE_CHECKER(sequence_checker_);
  base::WeakPtrFactory<TabArchiveStore> weak_factory_{this};
};

}  // namespace orbverse::tab_archive

#endif  // CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_STORE_H_
