// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/workspaces/workspace_store.h"

#include <utility>

#include "base/files/file_util.h"
#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/logging.h"
#include "base/task/bind_post_task.h"
#include "base/task/task_traits.h"
#include "base/task/thread_pool.h"

namespace orbverse::workspaces {

namespace {

constexpr base::FilePath::CharType kDirName[] = FILE_PATH_LITERAL("Orbverse");
constexpr base::FilePath::CharType kFileName[] =
    FILE_PATH_LITERAL("workspaces.json");
constexpr base::FilePath::CharType kBackupSuffix[] = FILE_PATH_LITERAL(".bak");
constexpr base::FilePath::CharType kNewerSuffix[] =
    FILE_PATH_LITERAL(".newer");
constexpr base::FilePath::CharType kBadSuffix[] = FILE_PATH_LITERAL(".bad");

// The store is far below this; a larger file is treated as damaged.
constexpr size_t kMaxStoreFileSize = 256 * 1024 * 1024;

enum class ReadStatus { kMissing, kOk, kInvalid, kNewer };

ReadStatus ReadStoreFile(const base::FilePath& path, StoreData* out) {
  std::string contents;
  if (!base::PathExists(path)) {
    return ReadStatus::kMissing;
  }
  if (!base::ReadFileToStringWithMaxSize(path, &contents, kMaxStoreFileSize)) {
    return ReadStatus::kInvalid;
  }
  std::optional<base::Value> value =
      base::JSONReader::Read(contents, base::JSON_PARSE_RFC);
  if (!value) {
    return ReadStatus::kInvalid;
  }
  switch (StoreFromValue(*value, out)) {
    case StoreParseResult::kOk:
      return ReadStatus::kOk;
    case StoreParseResult::kNewerVersion:
      return ReadStatus::kNewer;
    case StoreParseResult::kInvalid:
      return ReadStatus::kInvalid;
  }
  return ReadStatus::kInvalid;
}

WorkspaceStore::LoadResult LoadOnFileSequence(const base::FilePath& path) {
  WorkspaceStore::LoadResult result;
  base::ImportantFileWriter::RestoreMissingFileIfNeeded(path);
  const base::FilePath backup = path.AddExtension(kBackupSuffix);

  switch (ReadStoreFile(path, &result.data)) {
    case ReadStatus::kOk:
      result.status = WorkspaceStore::LoadStatus::kLoaded;
      // Keep the last good file (plan 17, data loss).
      base::CopyFile(path, backup);
      return result;
    case ReadStatus::kNewer:
      result.data = StoreData();
      base::Move(path, path.AddExtension(kNewerSuffix));
      result.status = WorkspaceStore::LoadStatus::kNewerVersion;
      return result;
    case ReadStatus::kMissing:
      result.status = WorkspaceStore::LoadStatus::kNoFile;
      break;
    case ReadStatus::kInvalid:
      result.status = WorkspaceStore::LoadStatus::kCorrupt;
      base::Move(path, path.AddExtension(kBadSuffix));
      break;
  }

  StoreData from_backup;
  if (ReadStoreFile(backup, &from_backup) == ReadStatus::kOk) {
    result.data = std::move(from_backup);
    result.status = WorkspaceStore::LoadStatus::kLoadedFromBackup;
  } else {
    result.data = StoreData();
  }
  return result;
}

}  // namespace

WorkspaceStore::LoadResult::LoadResult() = default;
WorkspaceStore::LoadResult::LoadResult(LoadResult&&) = default;
WorkspaceStore::LoadResult& WorkspaceStore::LoadResult::operator=(
    LoadResult&&) = default;
WorkspaceStore::LoadResult::~LoadResult() = default;

WorkspaceStore::WorkspaceStore(const base::FilePath& profile_dir,
                               DataProvider provider)
    : WorkspaceStore(profile_dir,
                     std::move(provider),
                     base::ThreadPool::CreateSequencedTaskRunner(
                         {base::MayBlock(), base::TaskPriority::USER_VISIBLE,
                          base::TaskShutdownBehavior::BLOCK_SHUTDOWN})) {}

WorkspaceStore::WorkspaceStore(
    const base::FilePath& profile_dir,
    DataProvider provider,
    scoped_refptr<base::SequencedTaskRunner> task_runner)
    : path_(GetStorePath(profile_dir)),
      provider_(std::move(provider)),
      task_runner_(task_runner),
      writer_(path_, task_runner) {}

WorkspaceStore::~WorkspaceStore() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (writer_.HasPendingWrite()) {
    writer_.DoScheduledWrite();
  }
}

// static
base::FilePath WorkspaceStore::GetStorePath(const base::FilePath& profile_dir) {
  return profile_dir.Append(kDirName).Append(kFileName);
}

void WorkspaceStore::Load(LoadCallback callback) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  task_runner_->PostTaskAndReplyWithResult(
      FROM_HERE, base::BindOnce(&LoadOnFileSequence, path_),
      base::BindOnce(&WorkspaceStore::OnLoaded, weak_factory_.GetWeakPtr(),
                     std::move(callback)));
}

void WorkspaceStore::OnLoaded(LoadCallback callback, LoadResult result) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  // A newer file was moved aside, so writing a fresh store is safe.
  saving_enabled_ = true;
  std::move(callback).Run(std::move(result));
}

void WorkspaceStore::ScheduleSave() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (!saving_enabled_) {
    return;
  }
  writer_.ScheduleWriteWithBackgroundDataSerializer(this);
}

void WorkspaceStore::CommitNow() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (!saving_enabled_) {
    return;
  }
  if (!writer_.HasPendingWrite()) {
    writer_.ScheduleWriteWithBackgroundDataSerializer(this);
  }
  writer_.DoScheduledWrite();
}

bool WorkspaceStore::HasPendingWrite() const {
  return writer_.HasPendingWrite();
}

base::ImportantFileWriter::BackgroundDataProducerCallback
WorkspaceStore::GetSerializedDataProducerForBackgroundSequence() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  writer_.RegisterOnNextWriteCallbacks(
      base::BindOnce(
          [](const base::FilePath& dir) { base::CreateDirectory(dir); },
          path_.DirName()),
      base::BindPostTask(
          base::SequencedTaskRunner::GetCurrentDefault(),
          base::BindOnce(&WorkspaceStore::OnWriteDone,
                         weak_factory_.GetWeakPtr())));
  return base::BindOnce(
      [](base::DictValue data) -> std::optional<std::string> {
        return base::WriteJson(data);
      },
      provider_.Run());
}

void WorkspaceStore::OnWriteDone(bool success) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (!success && last_write_succeeded_) {
    LOG(WARNING) << "Orbverse: could not write " << path_;
  }
  last_write_succeeded_ = success;
}

}  // namespace orbverse::workspaces
