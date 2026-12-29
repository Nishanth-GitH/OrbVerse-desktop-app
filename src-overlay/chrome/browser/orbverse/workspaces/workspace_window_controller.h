// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_WINDOW_CONTROLLER_H_
#define CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_WINDOW_CONTROLLER_H_

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "base/timer/timer.h"
#include "base/uuid.h"
#include "chrome/browser/orbverse/workspaces/workspace.h"
#include "chrome/browser/orbverse/workspaces/workspace_service.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"
#include "components/tabs/public/tab_interface.h"
#include "ui/base/unowned_user_data/scoped_unowned_user_data.h"

class BrowserWindowInterface;
class Profile;

namespace orbverse::workspaces {

// Binds one normal browser window of a regular profile to a workspace and
// keeps the workspace's saved tabs in step with the window
// (docs/WORKSPACES-PROFILES-PLAN.md 6). Owned by BrowserWindowFeatures
// (patch workspaces/0004); reachable with From().
//
// A window shows at most one workspace, and a workspace is shown in at most
// one window. A window may also be "unsaved" (bound to nothing).
//
// Switching (plan 6.2): snapshot A and write the crash journal, fade out,
// insert B's tabs as unloaded restored tabs (only B's active tab loads),
// close A's tabs without adding them to "Recently closed", bind to B, fade
// in. The strip never becomes empty. A page whose beforeunload prompt the
// user answers with "Stay" rolls the switch back.
class WorkspaceWindowController : public TabStripModelObserver,
                                  public WorkspaceService::Observer {
 public:
  DECLARE_USER_DATA(WorkspaceWindowController);

  // Window extra-data key in Chromium's session file (plan 4.5).
  static constexpr char kSessionExtraDataKey[] = "orbverse_workspace_id";

  enum class OpenResult {
    kIgnored,
    kSwitched,
    kFocusedOtherWindow,
    kOpenedNewWindow,
  };

  // Null for windows that do not take part (not TYPE_NORMAL, Incognito,
  // Guest, no service).
  static std::unique_ptr<WorkspaceWindowController> MaybeCreate(
      BrowserWindowInterface* browser);

  static WorkspaceWindowController* From(BrowserWindowInterface* browser);
  static const WorkspaceWindowController* From(
      const BrowserWindowInterface* browser);

  // The window of `profile` that shows workspace `id`, if any.
  static WorkspaceWindowController* FindWindowShowing(Profile* profile,
                                                      const base::Uuid& id);

  // Called by session restore after it created `browser` from the session
  // file (patch workspaces/0004, session_restore.cc).
  static void OnWindowRestoredFromSession(
      BrowserWindowInterface* browser,
      const std::map<std::string, std::string>& extra_data);

  WorkspaceWindowController(BrowserWindowInterface& browser,
                            WorkspaceService& service);
  WorkspaceWindowController(const WorkspaceWindowController&) = delete;
  WorkspaceWindowController& operator=(const WorkspaceWindowController&) =
      delete;
  ~WorkspaceWindowController() override;

  BrowserWindowInterface* browser() { return &*browser_; }
  WorkspaceService* service() { return &*service_; }

  const std::optional<base::Uuid>& bound_id() const { return bound_id_; }
  const Workspace* bound_workspace() const;
  bool is_switching() const { return switch_ != nullptr; }
  // False while loading, switching, closing, while a crash-journal check is
  // pending, or when the store can't be written (plan 10.1).
  bool CanSwitch() const;

  // Value for the session file (empty = unsaved window). Used by
  // SessionServiceBase::BuildCommandsForBrowser().
  std::string GetSessionValue() const;

  // Opens workspace `id`: focuses its window if another window shows it;
  // switches this window in place if it is bound or holds only a new tab;
  // otherwise opens a new window so an unsaved window's tabs are never
  // closed.
  OpenResult Open(const base::Uuid& id);
  // Bound window: creates an empty workspace and switches to it (it starts
  // with a new tab). Unsaved window: its tabs become the new workspace.
  bool CreateWorkspace(const std::u16string& name);
  // Next / previous workspace in the list (wraps).
  void OpenRelative(int delta);
  // Workspace number `index` (0-based) in the list.
  void OpenAtIndex(size_t index);
  // The window keeps its tabs and is no longer saved to a workspace.
  void Unbind();

  // Number of tabs this window would save now.
  int GetTabCount() const;

  void SnapshotNowForTesting() { SnapshotNow(); }

 private:
  class UnloadWatcher;
  struct InsertJob;
  struct Snapshot;
  struct SwitchState;

  // Startup: session-restore binding, crash journal, first-run "Home".
  void OnStartup();
  // Crash mid-switch (plan 10.1): runs once per profile shortly after the
  // restored windows started. Binds the window that was switching to the
  // workspace whose saved tabs it overlaps most, clears the journal and
  // shows a message under the menu button.
  void ResolvePendingSwitch();
  void Bind(const std::optional<base::Uuid>& id);
  bool IsReplaceableWindow() const;

  Snapshot TakeSnapshot() const;
  void ScheduleSnapshot();
  void SnapshotNow();

  bool StartSwitch(const base::Uuid& to);
  void DoSwap();
  // Inserts the next batch of the target workspace's tabs (plan 10.7: more
  // than 100 tabs go in batches of 50, one batch per task, so the window
  // stays responsive), then closes the old tabs.
  void ContinueInsert();
  void CloseOldTabs();
  // The window is closing during a switch: stop it where it is. The journal
  // stays for the next start (plan 10.8).
  void AbandonSwitch();
  void CheckSwitchProgress();
  void FinishSwitch();
  void OnSwitchBlockedByPage();
  void RollbackSwitch();
  void LoadIntoEmptyWindow(const base::Uuid& id);
  // Next batch of a big workspace opened in a new window.
  void ContinueLoadIntoEmptyWindow();
  static void OnNewWindowCreated(const base::Uuid& id,
                                 BrowserWindowInterface* window);

  // Inserts the tabs of `workspace` after the existing ones and returns
  // their handles.
  std::vector<tabs::TabHandle> InsertTabs(const Workspace& workspace,
                                          bool select_active);
  // Inserts up to `max_tabs` more tabs of `job`; true when all are in.
  bool InsertSomeTabs(InsertJob& job, size_t max_tabs);
  // Titles, colours and collapsed state of the groups `job` created.
  void ApplyGroupVisuals(const InsertJob& job);
  void StartBackgroundLoading(std::vector<tabs::TabHandle> tabs);
  void LoadNextTabs();
  void Announce(const std::u16string& text);

  // TabStripModelObserver:
  void OnTabStripModelChanged(TabStripModel* tab_strip_model,
                              const TabStripModelChange& change,
                              const TabStripSelectionChange& selection) override;
  void OnTabChangedAt(tabs::TabInterface* tab,
                      TabChangeType change_type) override;
  void OnTabPinnedStateChanged(tabs::TabInterface* tab, int index) override;
  void OnTabGroupChanged(const TabGroupChange& change) override;
  void WillCloseAllTabs(TabStripModel* tab_strip_model) override;
  void CloseAllTabsStopped(TabStripModel* tab_strip_model,
                           CloseAllStoppedReason reason) override;
  void OnTabStripModelDestroyed(TabStripModel* tab_strip_model) override;

  // WorkspaceService::Observer:
  void OnWorkspaceDeleted(const base::Uuid& id) override;
  void OnWorkspaceRestored(const base::Uuid& id) override;

  const raw_ref<BrowserWindowInterface> browser_;
  const raw_ref<WorkspaceService> service_;
  std::optional<base::Uuid> bound_id_;
  // From the session file, applied in OnStartup().
  std::optional<base::Uuid> restored_id_;
  // Set when the bound workspace was deleted, so Undo can rebind.
  std::optional<base::Uuid> unbound_by_delete_;
  bool started_ = false;
  // Set at startup on the window that may have been switching when Orbverse
  // closed; no snapshots or switches until ResolvePendingSwitch() ran, so
  // neither workspace is overwritten with a mixed window.
  bool awaiting_recovery_ = false;
  // A switch was stopped because the window started closing; if the close
  // is cancelled the window keeps what it shows.
  bool switch_abandoned_ = false;
  // Set from WillCloseAllTabs() until the close is cancelled: no snapshots,
  // so closing a window never saves an empty workspace.
  bool closing_ = false;
  bool tab_strip_destroyed_ = false;
  std::unique_ptr<SwitchState> switch_;
  // Set while a big workspace is inserted into a new window in batches
  // (plan 10.7); no snapshots or switches until it is done.
  std::unique_ptr<InsertJob> load_job_;

  base::OneShotTimer snapshot_timer_;
  std::vector<tabs::TabHandle> pending_loads_;
  base::RepeatingTimer load_timer_;

  base::ScopedObservation<WorkspaceService, WorkspaceService::Observer>
      service_observation_{this};
  ui::ScopedUnownedUserData<WorkspaceWindowController> scoped_data_;
  base::WeakPtrFactory<WorkspaceWindowController> weak_factory_{this};
};

}  // namespace orbverse::workspaces

#endif  // CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_WINDOW_CONTROLLER_H_
