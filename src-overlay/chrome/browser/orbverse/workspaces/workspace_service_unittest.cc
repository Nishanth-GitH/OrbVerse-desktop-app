// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/workspaces/workspace_service.h"

#include <memory>

#include "base/files/file_util.h"
#include "base/files/scoped_temp_dir.h"
#include "base/run_loop.h"
#include "base/task/thread_pool.h"
#include "base/test/task_environment.h"
#include "chrome/browser/orbverse/workspaces/workspace_prefs.h"
#include "chrome/browser/orbverse/workspaces/workspace_store.h"
#include "components/sync_preferences/testing_pref_service_syncable.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "url/gurl.h"

namespace orbverse::workspaces {
namespace {

class TestObserver : public WorkspaceService::Observer {
 public:
  void OnWorkspacesChanged() override { ++changed; }
  void OnWorkspaceDeleted(const base::Uuid& id) override { ++deleted; }
  void OnWorkspaceRestored(const base::Uuid& id) override { ++restored; }
  int changed = 0;
  int deleted = 0;
  int restored = 0;
};

std::vector<WorkspaceTab> Tabs(int count) {
  std::vector<WorkspaceTab> tabs;
  for (int i = 0; i < count; ++i) {
    WorkspaceTab tab;
    tab.url = GURL("https://example.com/");
    tab.navigations.push_back(MakeNavigationEntry(tab.url, u"Example"));
    tabs.push_back(tab);
  }
  return tabs;
}

class WorkspaceServiceTest : public testing::Test {
 protected:
  void SetUp() override {
    ASSERT_TRUE(dir_.CreateUniqueTempDir());
    prefs::RegisterProfilePrefs(prefs_.registry());
  }

  std::unique_ptr<WorkspaceService> CreateService() {
    auto service = std::make_unique<WorkspaceService>(
        &prefs_, dir_.GetPath(),
        base::ThreadPool::CreateSequencedTaskRunner({base::MayBlock()}));
    task_environment_.RunUntilIdle();
    EXPECT_TRUE(service->loaded());
    return service;
  }

  void Flush(WorkspaceService* service) {
    service->CommitNow();
    task_environment_.RunUntilIdle();
  }

  base::test::TaskEnvironment task_environment_{
      base::test::TaskEnvironment::TimeSource::MOCK_TIME};
  base::ScopedTempDir dir_;
  sync_preferences::TestingPrefServiceSyncable prefs_;
};

TEST_F(WorkspaceServiceTest, CreateRenameMovePersist) {
  base::Uuid a;
  base::Uuid b;
  {
    std::unique_ptr<WorkspaceService> service = CreateService();
    TestObserver observer;
    service->AddObserver(&observer);
    a = service->CreateWithTabs(u"A", Tabs(2), {}, 1)->id;
    b = service->Create(u"B")->id;
    EXPECT_TRUE(service->Rename(b, u"Bee"));
    EXPECT_FALSE(service->Rename(b, u"   "));
    EXPECT_TRUE(service->Move(b, 0));
    EXPECT_EQ(4, observer.changed);
    service->RemoveObserver(&observer);
    Flush(service.get());
    service->Shutdown();
  }
  std::unique_ptr<WorkspaceService> service = CreateService();
  ASSERT_EQ(2u, service->size());
  EXPECT_EQ(b, service->GetAll()[0]->id);
  EXPECT_EQ(u"Bee", service->GetAll()[0]->name);
  EXPECT_EQ(2u, service->Get(a)->tabs.size());
  EXPECT_EQ(1, service->Get(a)->active_tab_index);
}

TEST_F(WorkspaceServiceTest, DeleteUndoAndExpiry) {
  std::unique_ptr<WorkspaceService> service = CreateService();
  TestObserver observer;
  service->AddObserver(&observer);
  base::Uuid id = service->Create(u"A")->id;
  service->Create(u"B");
  EXPECT_TRUE(service->Delete(id));
  EXPECT_EQ(nullptr, service->Get(id));
  EXPECT_TRUE(service->IsPendingDeletion(id));
  EXPECT_TRUE(service->UndoDelete(id));
  EXPECT_EQ(0u, *service->IndexOf(id));
  EXPECT_EQ(1, observer.deleted);
  EXPECT_EQ(1, observer.restored);

  EXPECT_TRUE(service->Delete(id));
  task_environment_.FastForwardBy(WorkspaceService::kUndoDeleteWindow +
                                  base::Seconds(1));
  EXPECT_FALSE(service->IsPendingDeletion(id));
  EXPECT_FALSE(service->UndoDelete(id));
  service->RemoveObserver(&observer);
}

TEST_F(WorkspaceServiceTest, CapAtMaxWorkspaces) {
  std::unique_ptr<WorkspaceService> service = CreateService();
  for (size_t i = 0; i < kMaxWorkspaces; ++i) {
    ASSERT_TRUE(service->Create(u"W"));
  }
  EXPECT_FALSE(service->Create(u"One more"));
  EXPECT_FALSE(service->CanAdd());
}

TEST_F(WorkspaceServiceTest, CorruptFileIsKeptAside) {
  const base::FilePath path = WorkspaceStore::GetStorePath(dir_.GetPath());
  ASSERT_TRUE(base::CreateDirectory(path.DirName()));
  ASSERT_TRUE(base::WriteFile(path, "{broken"));
  std::unique_ptr<WorkspaceService> service = CreateService();
  EXPECT_EQ(WorkspaceStore::LoadStatus::kCorrupt, service->load_status());
  EXPECT_EQ(0u, service->size());
  EXPECT_TRUE(base::PathExists(path.AddExtension(FILE_PATH_LITERAL(".bad"))));
}

TEST_F(WorkspaceServiceTest, NewerFileIsKeptAside) {
  const base::FilePath path = WorkspaceStore::GetStorePath(dir_.GetPath());
  ASSERT_TRUE(base::CreateDirectory(path.DirName()));
  ASSERT_TRUE(base::WriteFile(
      path,
      "{\"format\":\"orbverse.workspaces.store\",\"version\":99,"
      "\"workspaces\":{}}"));
  std::unique_ptr<WorkspaceService> service = CreateService();
  EXPECT_EQ(WorkspaceStore::LoadStatus::kNewerVersion, service->load_status());
  EXPECT_TRUE(
      base::PathExists(path.AddExtension(FILE_PATH_LITERAL(".newer"))));
}

TEST_F(WorkspaceServiceTest, LazyLoadFollowsPrefUnlessOverridden) {
  std::unique_ptr<WorkspaceService> service = CreateService();
  Workspace workspace;
  EXPECT_TRUE(service->IsLazyLoadEnabled(workspace));
  prefs_.SetBoolean(prefs::kLazyLoad, false);
  EXPECT_FALSE(service->IsLazyLoadEnabled(workspace));
  workspace.lazy_load = Workspace::LazyLoad::kOn;
  EXPECT_TRUE(service->IsLazyLoadEnabled(workspace));
}

}  // namespace
}  // namespace orbverse::workspaces
