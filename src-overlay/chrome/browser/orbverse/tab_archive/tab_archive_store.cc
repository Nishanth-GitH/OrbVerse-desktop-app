// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/tab_archive/tab_archive_store.h"

#include <optional>
#include <string>
#include <utility>

#include "base/files/file_util.h"
#include "base/functional/bind.h"
#include "base/functional/callback_helpers.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/task/task_traits.h"
#include "base/task/thread_pool.h"

namespace orbverse::tab_archive {

namespace {

constexpr base::FilePath::CharType kDirName[] = FILE_PATH_LITERAL("Orbverse");
constexpr base::FilePath::CharType kFileName[] =
    FILE_PATH_LITERAL("tab_archive.json");
constexpr base::FilePath::CharType kBadSuffix[] = FILE_PATH_LITERAL(".bad");
constexpr base::FilePath::CharType kNewerSuffix[] =
    FILE_PATH_LITERAL(".newer");

// 500 entries with favicons stay far below this.
constexpr size_t kMaxFileSize = 32 * 1024 * 1024;

bool IsNewerVersion(const base::Value& value) {
  const base::DictValue* root = value.GetIfDict();
  if (!root) {
    return false;
  }
  const std::optional<int> version = root->FindInt("version");
  return version && *version > kStoreVersion;
}

ArchiveData LoadOnFileSequence(const base::FilePath& path) {
  base::ImportantFileWriter::RestoreMissingFileIfNeeded(path);
  if (!base::PathExists(path)) {
    return ArchiveData();
  }
  std::string contents;
  std::optional<base::Value> value;
  if (base::ReadFileToStringWithMaxSize(path, &contents, kMaxFileSize)) {
    value = base::JSONReader::Read(contents, base::JSON_PARSE_RFC);
  }
  if (value) {
    if (std::optional<ArchiveData> data = ArchiveFromValue(*value)) {
      return std::move(*data);
    }
    if (IsNewerVersion(*value)) {
      base::Move(path, path.AddExtension(kNewerSuffix));
      return ArchiveData();
    }
  }
  base::Move(path, path.AddExtension(kBadSuffix));
  return ArchiveData();
}

}  // namespace

TabArchiveStore::TabArchiveStore(
    const base::FilePath& profile_dir,
    DataProvider provider,
    scoped_refptr<base::SequencedTaskRunner> task_runner)
    : path_(GetStorePath(profile_dir)),
      provider_(std::move(provider)),
      task_runner_(task_runner),
      writer_(path_, task_runner) {}

TabArchiveStore::~TabArchiveStore() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (writer_.HasPendingWrite()) {
    writer_.DoScheduledWrite();
  }
}

// static
base::FilePath TabArchiveStore::GetStorePath(
    const base::FilePath& profile_dir) {
  return profile_dir.Append(kDirName).Append(kFileName);
}

// static
scoped_refptr<base::SequencedTaskRunner> TabArchiveStore::CreateTaskRunner() {
  return base::ThreadPool::CreateSequencedTaskRunner(
      {base::MayBlock(), base::TaskPriority::BEST_EFFORT,
       base::TaskShutdownBehavior::BLOCK_SHUTDOWN});
}

void TabArchiveStore::Load(LoadCallback callback) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  task_runner_->PostTaskAndReplyWithResult(
      FROM_HERE, base::BindOnce(&LoadOnFileSequence, path_),
      base::BindOnce(&TabArchiveStore::OnLoaded, weak_factory_.GetWeakPtr(),
                     std::move(callback)));
}

void TabArchiveStore::OnLoaded(LoadCallback callback, ArchiveData data) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  saving_enabled_ = true;
  std::move(callback).Run(std::move(data));
}

void TabArchiveStore::ScheduleSave() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (saving_enabled_) {
    writer_.ScheduleWriteWithBackgroundDataSerializer(this);
  }
}

void TabArchiveStore::CommitNow() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (!saving_enabled_) {
    return;
  }
  if (!writer_.HasPendingWrite()) {
    writer_.ScheduleWriteWithBackgroundDataSerializer(this);
  }
  writer_.DoScheduledWrite();
}

base::ImportantFileWriter::BackgroundDataProducerCallback
TabArchiveStore::GetSerializedDataProducerForBackgroundSequence() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  writer_.RegisterOnNextWriteCallbacks(
      base::BindOnce(
          [](const base::FilePath& dir) { base::CreateDirectory(dir); },
          path_.DirName()),
      base::DoNothing());
  return base::BindOnce(
      [](base::DictValue data) -> std::optional<std::string> {
        return base::WriteJson(data);
      },
      provider_.Run());
}

}  // namespace orbverse::tab_archive
