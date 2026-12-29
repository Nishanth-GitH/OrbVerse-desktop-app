// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/workspaces/workspace_window_controller.h"

#include <algorithm>
#include <set>
#include <utility>

#include "base/functional/bind.h"
#include "base/location.h"
#include "base/strings/string_number_conversions.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/orbverse/workspaces/workspace_json.h"
#include "chrome/browser/orbverse/workspaces/workspace_prefs.h"
#include "chrome/browser/orbverse/workspaces/workspace_service_factory.h"
#include "chrome/browser/orbverse/workspaces/workspace_ui_hooks.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/sessions/session_service.h"
#include "chrome/browser/sessions/session_service_factory.h"
#include "chrome/browser/ui/browser_tabrestore.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface_iterator.h"
#include "chrome/browser/ui/browser_window/public/create_browser_window.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_group_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/common/webui_url_constants.h"
#include "chrome/grit/generated_resources.h"
#include "components/prefs/pref_service.h"
#include "components/sessions/content/content_serialized_navigation_builder.h"
#include "components/sessions/core/serialized_user_agent_override.h"
#include "components/sessions/core/session_constants.h"
#include "components/tab_groups/tab_group_visual_data.h"
#include "components/tabs/public/tab_group.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/navigation_entry.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_contents_observer.h"
#include "ui/base/base_window.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/window_open_disposition.h"

namespace orbverse::workspaces {

namespace {

// Debounce for snapshots after tab changes (plan 6.1).
constexpr base::TimeDelta kSnapshotDelay = base::Seconds(2);
// Background loading when "Load tabs only when you open them" is off
// (plan 6.3): a few tabs at a time.
constexpr base::TimeDelta kLoadInterval = base::Milliseconds(300);
constexpr int kTabsPerLoadStep = 3;
// Big workspaces are inserted in batches, one batch per task (plan 10.7).
constexpr size_t kInsertBatchThreshold = 100;
constexpr size_t kInsertBatchSize = 50;
// Crash journal check (plan 10.1): after every restored window had its
// startup task.
constexpr base::TimeDelta kRecoveryDelay = base::Seconds(1);

bool IsNewTabLikeUrl(const GURL& url) {
  if (url.is_empty() || url.IsAboutBlank()) {
    return true;
  }
  return url.SchemeIs("chrome") &&
         (url.host() == chrome::kChromeUINewTabHost ||
          url.host() == chrome::kChromeUINewTabPageHost);
}

std::u16string TabCountText(size_t count) {
  return l10n_util::GetPluralStringFUTF16(IDS_ORB_WORKSPACES_TAB_COUNT,
                                          static_cast<int>(count));
}

// How many of `window_tabs` appear in `saved` (same address; each saved tab
// counts once).
size_t CountOverlap(const std::vector<WorkspaceTab>& window_tabs,
                    const std::vector<WorkspaceTab>& saved) {
  std::map<std::string, int> remaining;
  for (const WorkspaceTab& tab : saved) {
    ++remaining[tab.url.spec()];
  }
  size_t overlap = 0;
  for (const WorkspaceTab& tab : window_tabs) {
    auto it = remaining.find(tab.url.spec());
    if (it != remaining.end() && it->second > 0) {
      --it->second;
      ++overlap;
    }
  }
  return overlap;
}

}  // namespace

DEFINE_USER_DATA(WorkspaceWindowController);

// Watches a closing tab of the old workspace that runs unload handlers. If
// its page asks to stay and the user agrees, the switch is rolled back.
class WorkspaceWindowController::UnloadWatcher
    : public content::WebContentsObserver {
 public:
  UnloadWatcher(content::WebContents* contents,
                base::WeakPtr<WorkspaceWindowController> owner)
      : content::WebContentsObserver(contents), owner_(std::move(owner)) {}

  // content::WebContentsObserver:
  void BeforeUnloadFired(bool proceed) override {
    if (!proceed) {
      Blocked();
    }
  }
  void BeforeUnloadDialogCancelled() override { Blocked(); }

 private:
  void Blocked() {
    // Not re-entrant: this observer is destroyed by the rollback.
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE,
        base::BindOnce(&WorkspaceWindowController::OnSwitchBlockedByPage,
                       owner_));
  }

  base::WeakPtr<WorkspaceWindowController> owner_;
};

struct WorkspaceWindowController::Snapshot {
  std::vector<WorkspaceTab> tabs;
  std::vector<WorkspaceGroup> groups;
  int active_tab_index = 0;
  // Parallel to `tabs`: the live tab each entry came from, and its tab group
  // in the window (used to re-create groups on rollback).
  std::vector<tabs::TabHandle> handles;
  std::vector<std::optional<tab_groups::TabGroupId>> live_groups;
};

// Tabs of a workspace being inserted into the window, possibly over several
// tasks.
struct WorkspaceWindowController::InsertJob {
  Workspace workspace;
  bool select_active = true;
  // Next index in `workspace.tabs`.
  size_t next = 0;
  // Workspace group key -> group created in this window.
  std::map<std::string, tab_groups::TabGroupId> group_ids;
  std::vector<tabs::TabHandle> inserted;
};

struct WorkspaceWindowController::SwitchState {
  base::Uuid to;
  std::optional<base::Uuid> from;
  bool forward = true;
  bool swapped = false;
  // Every tab of the window before the switch.
  std::vector<tabs::TabHandle> old_tabs;
  // For rollback: what the window held before.
  Snapshot before;
  std::vector<tabs::TabHandle> new_tabs;
  // Set while the new tabs are being inserted.
  std::unique_ptr<InsertJob> insert_job;
  std::vector<std::unique_ptr<UnloadWatcher>> watchers;
};

// static
std::unique_ptr<WorkspaceWindowController>
WorkspaceWindowController::MaybeCreate(BrowserWindowInterface* browser) {
  if (!browser ||
      browser->GetType() != BrowserWindowInterface::Type::TYPE_NORMAL) {
    return nullptr;
  }
  Profile* profile = browser->GetProfile();
  if (!profile || !profile->IsRegularProfile()) {
    return nullptr;
  }
  WorkspaceService* service = WorkspaceServiceFactory::GetForProfile(profile);
  if (!service) {
    return nullptr;
  }
  return std::make_unique<WorkspaceWindowController>(*browser, *service);
}

// static
WorkspaceWindowController* WorkspaceWindowController::From(
    BrowserWindowInterface* browser) {
  return browser ? Get(browser->GetUnownedUserDataHost()) : nullptr;
}

// static
const WorkspaceWindowController* WorkspaceWindowController::From(
    const BrowserWindowInterface* browser) {
  return browser ? Get(browser->GetUnownedUserDataHost()) : nullptr;
}

// static
WorkspaceWindowController* WorkspaceWindowController::FindWindowShowing(
    Profile* profile,
    const base::Uuid& id) {
  for (BrowserWindowInterface* browser : GetAllBrowserWindowInterfaces()) {
    if (browser->GetProfile() != profile || browser->IsDeleteScheduled()) {
      continue;
    }
    WorkspaceWindowController* controller = From(browser);
    if (controller && controller->bound_id_ == id) {
      return controller;
    }
  }
  return nullptr;
}

// static
void WorkspaceWindowController::OnWindowRestoredFromSession(
    BrowserWindowInterface* browser,
    const std::map<std::string, std::string>& extra_data) {
  WorkspaceWindowController* controller = From(browser);
  if (!controller) {
    return;
  }
  auto it = extra_data.find(kSessionExtraDataKey);
  if (it == extra_data.end() || it->second.empty()) {
    return;
  }
  base::Uuid id = base::Uuid::ParseCaseInsensitive(it->second);
  if (id.is_valid()) {
    controller->restored_id_ = id;
  }
}

WorkspaceWindowController::WorkspaceWindowController(
    BrowserWindowInterface& browser,
    WorkspaceService& service)
    : browser_(browser),
      service_(service),
      scoped_data_(browser.GetUnownedUserDataHost(), *this) {
  browser.GetTabStripModel()->AddObserver(this);
  service_observation_.Observe(&service);
  // Session restore sets `restored_id_` and adds the tabs right after the
  // window is created, so look at the window once the current task is done.
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(
                     [](base::WeakPtr<WorkspaceWindowController> self) {
                       if (self) {
                         self->service_->RunWhenLoaded(base::BindOnce(
                             &WorkspaceWindowController::OnStartup, self));
                       }
                     },
                     weak_factory_.GetWeakPtr()));
}

WorkspaceWindowController::~WorkspaceWindowController() {
  if (bound_id_ && !closing_ && !tab_strip_destroyed_ && !switch_ &&
      !load_job_) {
    SnapshotNow();
  }
  if (switch_) {
    // Window closed during a switch: the journal stays; the next start
    // binds by session restore (plan 10.8).
    switch_.reset();
  }
}

const Workspace* WorkspaceWindowController::bound_workspace() const {
  return bound_id_ ? service_->Get(*bound_id_) : nullptr;
}

bool WorkspaceWindowController::CanSwitch() const {
  return started_ && service_->loaded() && service_->can_save() && !switch_ &&
         !load_job_ && !closing_ && !tab_strip_destroyed_ &&
         !awaiting_recovery_;
}

std::string WorkspaceWindowController::GetSessionValue() const {
  return bound_id_ ? bound_id_->AsLowercaseString() : std::string();
}

int WorkspaceWindowController::GetTabCount() const {
  return browser_->GetTabStripModel()->count();
}

void WorkspaceWindowController::OnStartup() {
  if (started_ || closing_ || tab_strip_destroyed_) {
    return;
  }
  started_ = true;
  Profile* profile = browser_->GetProfile();

  if (!bound_id_ && restored_id_ && service_->Get(*restored_id_) &&
      !FindWindowShowing(profile, *restored_id_)) {
    // Normal restart with "Continue where you left off", or a closed window
    // reopened from "Recently closed": the window already holds the
    // workspace's tabs (plan 6.5). After a crash mid-switch it may hold the
    // other workspace's tabs too; ResolvePendingSwitch() decides then.
    Bind(*restored_id_);
    if (!service_->pending_switch()) {
      SnapshotNow();
    }
  }
  restored_id_.reset();

  // A switch that never finished (plan 10.1). Both workspaces were saved
  // before any tab changed. The session file still has the binding the
  // window had before the switch (it is only updated when a switch
  // finishes), so that window is the one to look at.
  if (service_->pending_switch()) {
    const PendingSwitch& pending = *service_->pending_switch();
    const bool may_have_been_switching =
        pending.from.is_valid() ? bound_id_ == pending.from : !bound_id_;
    if (may_have_been_switching || bound_id_ == pending.to) {
      awaiting_recovery_ = true;
    }
    base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
        FROM_HERE,
        base::BindOnce(&WorkspaceWindowController::ResolvePendingSwitch,
                       weak_factory_.GetWeakPtr()),
        kRecoveryDelay);
  }

  // First run of workspaces in this profile: the first window becomes
  // "Home" (plan 10.6). Later windows start unsaved.
  PrefService* prefs = service_->prefs();
  if (prefs && prefs->GetInteger(prefs::kMigrated) == 0) {
    prefs->SetInteger(prefs::kMigrated, 1);
    if (!bound_id_ && service_->size() == 0) {
      Snapshot snapshot = TakeSnapshot();
      if (const Workspace* home = service_->CreateWithTabs(
              l10n_util::GetStringUTF16(IDS_ORB_WORKSPACES_DEFAULT_NAME),
              std::move(snapshot.tabs), std::move(snapshot.groups),
              snapshot.active_tab_index)) {
        Bind(home->id);
        service_->MarkOpened(home->id);
      }
    }
  }
}

void WorkspaceWindowController::ResolvePendingSwitch() {
  if (!service_->pending_switch()) {
    // Another window already handled it.
    if (awaiting_recovery_) {
      awaiting_recovery_ = false;
      ScheduleSnapshot();
    }
    return;
  }
  const PendingSwitch pending = *service_->pending_switch();
  service_->SetPendingSwitch(std::nullopt);
  Profile* profile = browser_->GetProfile();

  const Workspace* from =
      pending.from.is_valid() ? service_->Get(pending.from) : nullptr;
  const Workspace* to = service_->Get(pending.to);
  const std::u16string from_name = from ? from->name : std::u16string();
  const std::u16string to_name = to ? to->name : std::u16string();
  const std::vector<WorkspaceTab> from_tabs =
      from ? from->tabs : std::vector<WorkspaceTab>();
  const std::vector<WorkspaceTab> to_tabs =
      to ? to->tabs : std::vector<WorkspaceTab>();

  // Of the windows that may have been switching, the one whose tabs overlap
  // the two saved workspaces most.
  std::vector<base::WeakPtr<WorkspaceWindowController>> waiting;
  WorkspaceWindowController* best = nullptr;
  size_t best_from = 0;
  size_t best_to = 0;
  for (BrowserWindowInterface* window : GetAllBrowserWindowInterfaces()) {
    if (window->GetProfile() != profile || window->IsDeleteScheduled()) {
      continue;
    }
    WorkspaceWindowController* controller = From(window);
    if (!controller || !controller->awaiting_recovery_) {
      continue;
    }
    waiting.push_back(controller->weak_factory_.GetWeakPtr());
    const Snapshot snapshot = controller->TakeSnapshot();
    const size_t from_overlap = CountOverlap(snapshot.tabs, from_tabs);
    const size_t to_overlap = CountOverlap(snapshot.tabs, to_tabs);
    if (!best ||
        std::max(from_overlap, to_overlap) > std::max(best_from, best_to)) {
      best = controller;
      best_from = from_overlap;
      best_to = to_overlap;
    }
  }

  // The switch finished but the journal was not cleared yet: nothing to do.
  const bool finished = best && best->bound_id_ == pending.to;
  if (best && !finished && to && best_to > best_from &&
      !FindWindowShowing(profile, pending.to)) {
    // Mostly the new workspace's tabs: the window shows it now. Tabs that
    // belong to neither workspace stay; duplicates are not removed (plan
    // 10.1: no automatic deletion).
    best->Bind(pending.to);
    service_->MarkOpened(pending.to);
  }
  for (const base::WeakPtr<WorkspaceWindowController>& controller : waiting) {
    if (controller) {
      controller->awaiting_recovery_ = false;
      controller->ScheduleSnapshot();
    }
  }

  if (finished || to_name.empty()) {
    return;
  }
  const std::u16string body =
      from_name.empty()
          ? l10n_util::GetStringFUTF16(IDS_ORB_WORKSPACES_RECOVERED_BODY_ONE,
                                       to_name)
          : l10n_util::GetStringFUTF16(IDS_ORB_WORKSPACES_RECOVERED_BODY,
                                       from_name, to_name);
  ShowWorkspaceRecoveredMessage(best ? best->browser() : browser(), body);
}

void WorkspaceWindowController::Bind(const std::optional<base::Uuid>& id) {
  if (bound_id_ == id) {
    return;
  }
  bound_id_ = id;
  if (id) {
    unbound_by_delete_.reset();
  }
  if (SessionService* session_service =
          SessionServiceFactory::GetForProfileIfExisting(
              browser_->GetProfile())) {
    session_service->AddWindowExtraData(browser_->GetSessionID(),
                                        kSessionExtraDataKey,
                                        GetSessionValue());
  }
  service_->NotifyWindowBindingsChanged();
}

void WorkspaceWindowController::Unbind() {
  if (bound_id_ && !switch_) {
    SnapshotNow();
  }
  Bind(std::nullopt);
}

bool WorkspaceWindowController::IsReplaceableWindow() const {
  const TabStripModel* model = browser_->GetTabStripModel();
  if (model->count() == 0) {
    return true;
  }
  if (model->count() != 1) {
    return false;
  }
  content::WebContents* contents = model->GetWebContentsAt(0);
  return contents && IsNewTabLikeUrl(contents->GetVisibleURL());
}

WorkspaceWindowController::Snapshot WorkspaceWindowController::TakeSnapshot()
    const {
  Snapshot out;
  const TabStripModel* model = browser_->GetTabStripModel();
  std::map<tab_groups::TabGroupId, std::string> keys;
  const int active = model->active_index();
  for (int i = 0; i < model->count(); ++i) {
    if (out.tabs.size() >= kMaxTabsPerWorkspace) {
      break;
    }
    tabs::TabInterface* tab = model->GetTabAtIndex(i);
    content::WebContents* contents = tab ? tab->GetContents() : nullptr;
    if (!contents) {
      continue;
    }
    WorkspaceTab ws_tab;
    content::NavigationController& controller = contents->GetController();
    const int count = controller.GetEntryCount();
    content::NavigationEntry* first =
        count > 0 ? controller.GetEntryAtIndex(0) : nullptr;
    if (count == 0 || (count == 1 && first && first->IsInitialEntry())) {
      // Nothing committed yet (new tab still loading): keep what the user
      // sees.
      ws_tab.url = contents->GetVisibleURL();
      ws_tab.title = SanitizeTitle(contents->GetTitle());
      if (!ws_tab.url.is_valid()) {
        continue;
      }
      ws_tab.navigations.push_back(
          MakeNavigationEntry(ws_tab.url, ws_tab.title));
      ws_tab.current_navigation_index = 0;
    } else {
      const int current =
          std::clamp(controller.GetCurrentEntryIndex(), 0, count - 1);
      const int low =
          std::max(0, current - sessions::gMaxPersistNavigationCount);
      const int high =
          std::min(count, current + sessions::gMaxPersistNavigationCount + 1);
      for (int j = low; j < high; ++j) {
        content::NavigationEntry* entry = controller.GetEntryAtIndex(j);
        if (!entry || entry->IsInitialEntry()) {
          continue;
        }
        if (j == current) {
          ws_tab.current_navigation_index =
              static_cast<int>(ws_tab.navigations.size());
        }
        ws_tab.navigations.push_back(
            sessions::ContentSerializedNavigationBuilder::FromNavigationEntry(
                static_cast<int>(ws_tab.navigations.size()), entry));
      }
      if (ws_tab.navigations.empty()) {
        continue;
      }
      const sessions::SerializedNavigationEntry& current_entry =
          ws_tab.navigations[ws_tab.current_navigation_index];
      ws_tab.url = current_entry.virtual_url();
      ws_tab.title = SanitizeTitle(contents->GetTitle());
    }
    if (IsForbiddenRestoreUrl(ws_tab.url)) {
      continue;
    }
    ws_tab.pinned = model->IsTabPinned(i);
    ws_tab.last_active = contents->GetLastActiveTime();
    std::optional<tab_groups::TabGroupId> live_group;
    if (!ws_tab.pinned) {
      if (std::optional<tab_groups::TabGroupId> group =
              model->GetTabGroupForTab(i)) {
        live_group = group;
        auto [it, inserted] = keys.try_emplace(
            *group, "g" + base::NumberToString(keys.size()));
        if (inserted && model->group_model()) {
          if (const auto* tab_group =
                  model->group_model()->GetTabGroup(*group)) {
            const tab_groups::TabGroupVisualData* visual =
                tab_group->visual_data();
            out.groups.push_back({it->second, SanitizeTitle(visual->title()),
                                  visual->color(), visual->is_collapsed()});
          }
        }
        ws_tab.group_key = it->second;
      }
    }
    if (i == active) {
      out.active_tab_index = static_cast<int>(out.tabs.size());
    }
    out.handles.push_back(tab->GetHandle());
    out.live_groups.push_back(live_group);
    out.tabs.push_back(std::move(ws_tab));
  }
  return out;
}

void WorkspaceWindowController::ScheduleSnapshot() {
  if (!bound_id_ || switch_ || load_job_ || closing_ || !started_ ||
      awaiting_recovery_) {
    return;
  }
  if (snapshot_timer_.IsRunning()) {
    return;
  }
  snapshot_timer_.Start(FROM_HERE, kSnapshotDelay, this,
                        &WorkspaceWindowController::SnapshotNow);
}

void WorkspaceWindowController::SnapshotNow() {
  snapshot_timer_.Stop();
  if (!bound_id_ || switch_ || load_job_ || tab_strip_destroyed_ ||
      awaiting_recovery_) {
    return;
  }
  Snapshot snapshot = TakeSnapshot();
  // A live window always has a tab; an empty snapshot means the window is
  // going away. Never save it over the workspace.
  if (snapshot.tabs.empty()) {
    return;
  }
  service_->SetTabs(*bound_id_, std::move(snapshot.tabs),
                    std::move(snapshot.groups), snapshot.active_tab_index);
}

WorkspaceWindowController::OpenResult WorkspaceWindowController::Open(
    const base::Uuid& id) {
  if (!service_->loaded() || !service_->Get(id) || bound_id_ == id) {
    return OpenResult::kIgnored;
  }
  Profile* profile = browser_->GetProfile();
  if (WorkspaceWindowController* other = FindWindowShowing(profile, id)) {
    other->browser()->GetWindow()->Activate();
    return OpenResult::kFocusedOtherWindow;
  }
  if (!bound_id_ && !IsReplaceableWindow()) {
    BrowserWindowCreateParams params(BrowserWindowInterface::TYPE_NORMAL,
                                     *profile, /*from_user_gesture=*/true);
    CreateBrowserWindow(
        std::move(params),
        base::BindOnce(&WorkspaceWindowController::OnNewWindowCreated, id));
    return OpenResult::kOpenedNewWindow;
  }
  return StartSwitch(id) ? OpenResult::kSwitched : OpenResult::kIgnored;
}

// static
void WorkspaceWindowController::OnNewWindowCreated(
    const base::Uuid& id,
    BrowserWindowInterface* window) {
  if (!window) {
    return;
  }
  if (WorkspaceWindowController* controller = From(window)) {
    controller->LoadIntoEmptyWindow(id);
  }
  if (window->GetTabStripModel()->count() == 0) {
    window->OpenGURL(GURL(chrome::kChromeUINewTabURL),
                     WindowOpenDisposition::NEW_FOREGROUND_TAB);
  }
  window->GetWindow()->Show();
}

void WorkspaceWindowController::LoadIntoEmptyWindow(const base::Uuid& id) {
  const Workspace* workspace = service_->Get(id);
  if (!workspace || load_job_ ||
      FindWindowShowing(browser_->GetProfile(), id)) {
    return;
  }
  // The window is new: skip the first-run step for it.
  started_ = true;
  if (workspace->tabs.size() <= kInsertBatchThreshold) {
    Workspace copy = *workspace;
    std::vector<tabs::TabHandle> inserted = InsertTabs(copy, true);
    Bind(id);
    service_->MarkOpened(id);
    if (!service_->IsLazyLoadEnabled(copy)) {
      StartBackgroundLoading(std::move(inserted));
    }
    return;
  }
  // A big workspace goes in 50 tabs per task, as in a switch (plan 10.7).
  // The window is bound right away so that no other window opens the same
  // workspace meanwhile; snapshots and switches wait for the last batch
  // (ScheduleSnapshot(), SnapshotNow() and CanSwitch() check `load_job_`), so
  // a half-loaded window is never saved over the workspace.
  load_job_ = std::make_unique<InsertJob>();
  load_job_->workspace = *workspace;
  load_job_->select_active = true;
  Bind(id);
  service_->MarkOpened(id);
  ContinueLoadIntoEmptyWindow();
}

void WorkspaceWindowController::ContinueLoadIntoEmptyWindow() {
  if (!load_job_ || tab_strip_destroyed_ || closing_) {
    return;
  }
  if (!InsertSomeTabs(*load_job_, kInsertBatchSize)) {
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE,
        base::BindOnce(&WorkspaceWindowController::ContinueLoadIntoEmptyWindow,
                       weak_factory_.GetWeakPtr()));
    return;
  }
  ApplyGroupVisuals(*load_job_);
  std::unique_ptr<InsertJob> done = std::move(load_job_);
  if (!service_->IsLazyLoadEnabled(done->workspace)) {
    StartBackgroundLoading(std::move(done->inserted));
  }
  ScheduleSnapshot();
}

bool WorkspaceWindowController::CreateWorkspace(const std::u16string& name) {
  if (!CanSwitch() || !service_->CanAdd()) {
    return false;
  }
  const std::u16string clean = SanitizeName(name);
  if (clean.empty()) {
    return false;
  }
  if (!bound_id_) {
    // "Save this window as a workspace" (plan 6.4).
    Snapshot snapshot = TakeSnapshot();
    const Workspace* created = service_->CreateWithTabs(
        clean, std::move(snapshot.tabs), std::move(snapshot.groups),
        snapshot.active_tab_index);
    if (!created) {
      return false;
    }
    Bind(created->id);
    service_->MarkOpened(created->id);
    return true;
  }
  const Workspace* created = service_->Create(clean);
  return created && StartSwitch(created->id);
}

void WorkspaceWindowController::OpenRelative(int delta) {
  std::vector<const Workspace*> all = service_->GetAll();
  if (all.empty()) {
    return;
  }
  const int size = static_cast<int>(all.size());
  int index = -1;
  if (bound_id_) {
    if (std::optional<size_t> current = service_->IndexOf(*bound_id_)) {
      index = static_cast<int>(*current);
    }
  }
  if (index < 0) {
    index = delta > 0 ? -1 : 0;
  }
  const int next = ((index + delta) % size + size) % size;
  Open(all[next]->id);
}

void WorkspaceWindowController::OpenAtIndex(size_t index) {
  std::vector<const Workspace*> all = service_->GetAll();
  if (index < all.size()) {
    Open(all[index]->id);
  }
}

bool WorkspaceWindowController::StartSwitch(const base::Uuid& to) {
  if (!CanSwitch() || !service_->Get(to) || bound_id_ == to) {
    return false;
  }
  auto state = std::make_unique<SwitchState>();
  state->to = to;
  state->from = bound_id_;
  const std::optional<size_t> to_index = service_->IndexOf(to);
  const std::optional<size_t> from_index =
      bound_id_ ? service_->IndexOf(*bound_id_) : std::nullopt;
  state->forward = !from_index || !to_index || *to_index > *from_index;

  // 1. Snapshot A and write the journal before any tab changes (plan 6.2).
  state->before = TakeSnapshot();
  if (bound_id_ && !state->before.tabs.empty()) {
    Snapshot copy = state->before;
    service_->SetTabs(*bound_id_, std::move(copy.tabs), std::move(copy.groups),
                      copy.active_tab_index);
  }
  const TabStripModel* model = browser_->GetTabStripModel();
  for (int i = 0; i < model->count(); ++i) {
    state->old_tabs.push_back(model->GetTabAtIndex(i)->GetHandle());
  }
  PendingSwitch pending;
  pending.from = bound_id_.value_or(base::Uuid());
  pending.to = to;
  pending.started = base::Time::Now();
  service_->SetPendingSwitch(pending);
  service_->CommitNow();
  snapshot_timer_.Stop();

  const bool forward = state->forward;
  switch_ = std::move(state);
  // 2. Fade out; input is not blocked.
  AnimateWorkspaceSwitch(&*browser_, SwitchAnimationStep::kFadeOut, forward,
                         base::BindOnce(&WorkspaceWindowController::DoSwap,
                                        weak_factory_.GetWeakPtr()));
  return true;
}

void WorkspaceWindowController::DoSwap() {
  if (!switch_ || switch_->swapped || tab_strip_destroyed_ || closing_) {
    return;
  }
  switch_->swapped = true;
  const Workspace* target = service_->Get(switch_->to);
  if (!target) {
    // Deleted while fading out: nothing changed, stay.
    switch_.reset();
    service_->SetPendingSwitch(std::nullopt);
    AnimateWorkspaceSwitch(&*browser_, SwitchAnimationStep::kFadeIn, true,
                           base::DoNothing());
    return;
  }

  if (target->tabs.empty()) {
    // A new workspace starts with a new tab (plan 6.4).
    TabStripModel* model = browser_->GetTabStripModel();
    browser_->OpenGURL(GURL(chrome::kChromeUINewTabURL),
                       WindowOpenDisposition::NEW_FOREGROUND_TAB);
    if (model->active_index() != TabStripModel::kNoTab) {
      switch_->new_tabs.push_back(
          model->GetTabAtIndex(model->active_index())->GetHandle());
    }
    if (switch_->new_tabs.empty()) {
      switch_.reset();
      service_->SetPendingSwitch(std::nullopt);
      AnimateWorkspaceSwitch(&*browser_, SwitchAnimationStep::kFadeIn, true,
                             base::DoNothing());
      return;
    }
    CloseOldTabs();
    return;
  }

  // 3. Insert B after A's tabs, in batches for big workspaces.
  auto job = std::make_unique<InsertJob>();
  job->workspace = *target;
  job->select_active = true;
  switch_->insert_job = std::move(job);
  ContinueInsert();
}

void WorkspaceWindowController::ContinueInsert() {
  if (!switch_ || !switch_->insert_job || tab_strip_destroyed_ || closing_) {
    return;
  }
  InsertJob& job = *switch_->insert_job;
  const size_t total = job.workspace.tabs.size();
  const size_t batch = total > kInsertBatchThreshold ? kInsertBatchSize
                                                     : std::max<size_t>(1, total);
  if (!InsertSomeTabs(job, batch)) {
    // The strip is invisible (faded out) while the batches go in.
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(&WorkspaceWindowController::ContinueInsert,
                                  weak_factory_.GetWeakPtr()));
    return;
  }
  ApplyGroupVisuals(job);
  std::unique_ptr<InsertJob> done = std::move(switch_->insert_job);
  switch_->new_tabs = std::move(done->inserted);
  if (switch_->new_tabs.empty()) {
    // Nothing could be inserted: keep A.
    switch_.reset();
    service_->SetPendingSwitch(std::nullopt);
    AnimateWorkspaceSwitch(&*browser_, SwitchAnimationStep::kFadeIn, true,
                           base::DoNothing());
    return;
  }
  if (!service_->IsLazyLoadEnabled(done->workspace)) {
    StartBackgroundLoading(switch_->new_tabs);
  }
  CloseOldTabs();
}

void WorkspaceWindowController::CloseOldTabs() {
  if (!switch_ || tab_strip_destroyed_) {
    return;
  }
  TabStripModel* model = browser_->GetTabStripModel();
  // 4. Close A's tabs without "Recently closed" entries. beforeunload still
  // runs (TabStripModel::CloseTabs -> RunUnloadListenerBeforeClosing).
  const std::vector<tabs::TabHandle> old_tabs = switch_->old_tabs;
  for (const tabs::TabHandle& handle : old_tabs) {
    tabs::TabInterface* tab = handle.Get();
    if (!tab || model->GetIndexOfTab(tab) == TabStripModel::kNoTab) {
      continue;
    }
    content::WebContents* contents = tab->GetContents();
    if (!contents) {
      continue;
    }
    if (contents->NeedToFireBeforeUnloadOrUnloadEvents() && switch_) {
      switch_->watchers.push_back(std::make_unique<UnloadWatcher>(
          contents, weak_factory_.GetWeakPtr()));
    }
    model->CloseWebContents(contents, TabCloseTypes::CLOSE_NONE);
    if (!switch_) {
      return;
    }
  }
  CheckSwitchProgress();
}

void WorkspaceWindowController::AbandonSwitch() {
  if (!switch_) {
    return;
  }
  // Destroys the unload watchers and any unfinished insert job. The journal
  // stays: the next start sorts out what the window held (plan 10.1, 10.8).
  switch_.reset();
  switch_abandoned_ = true;
  pending_loads_.clear();
  load_timer_.Stop();
  FinishWorkspaceSwitchAnimation(&*browser_);
}

void WorkspaceWindowController::CheckSwitchProgress() {
  // Not while the new tabs are still going in: the user may have closed the
  // old tabs by hand, but the new workspace is not complete yet.
  if (!switch_ || !switch_->swapped || switch_->insert_job ||
      tab_strip_destroyed_) {
    return;
  }
  const TabStripModel* model = browser_->GetTabStripModel();
  for (const tabs::TabHandle& handle : switch_->old_tabs) {
    tabs::TabInterface* tab = handle.Get();
    if (tab && model->GetIndexOfTab(tab) != TabStripModel::kNoTab) {
      return;
    }
  }
  FinishSwitch();
}

void WorkspaceWindowController::FinishSwitch() {
  std::unique_ptr<SwitchState> state = std::move(switch_);
  const base::Uuid to = state->to;
  const bool forward = state->forward;
  state.reset();

  Bind(to);
  service_->MarkOpened(to);
  service_->SetPendingSwitch(std::nullopt);
  SnapshotNow();
  AnimateWorkspaceSwitch(&*browser_, SwitchAnimationStep::kFadeIn, forward,
                         base::DoNothing());
  if (const Workspace* workspace = service_->Get(to)) {
    Announce(l10n_util::GetStringFUTF16(IDS_ORB_WORKSPACES_SWITCHED,
                                        workspace->name,
                                        TabCountText(workspace->tabs.size())));
  }
}

void WorkspaceWindowController::OnSwitchBlockedByPage() {
  RollbackSwitch();
}

void WorkspaceWindowController::RollbackSwitch() {
  if (!switch_ || !switch_->swapped || tab_strip_destroyed_) {
    return;
  }
  std::unique_ptr<SwitchState> state = std::move(switch_);
  state->watchers.clear();
  TabStripModel* model = browser_->GetTabStripModel();

  // Re-create A's tabs that are already gone, at their old places, before
  // closing anything, so the strip never becomes empty. A tab goes back into
  // its old group; a group whose tabs were all closed is re-created with the
  // same id, title, colour and collapsed state.
  TabGroupModel* group_model = model->group_model();
  std::map<tab_groups::TabGroupId, std::string> recreated_groups;
  for (size_t i = 0; i < state->before.tabs.size(); ++i) {
    tabs::TabInterface* tab = state->before.handles[i].Get();
    if (tab && model->GetIndexOfTab(tab) != TabStripModel::kNoTab) {
      continue;
    }
    const WorkspaceTab& saved = state->before.tabs[i];
    std::optional<tab_groups::TabGroupId> group;
    if (!saved.pinned && saved.group_key && group_model &&
        model->SupportsTabGroups() && i < state->before.live_groups.size()) {
      group = state->before.live_groups[i];
    }
    if (group && !group_model->ContainsTabGroup(*group)) {
      recreated_groups.try_emplace(*group, *saved.group_key);
    }
    chrome::AddRestoredTab(
        &*browser_, saved.navigations,
        std::min(static_cast<int>(i), model->count()),
        saved.current_navigation_index, std::string(), group,
        /*select=*/static_cast<int>(i) == state->before.active_tab_index,
        saved.pinned, base::TimeTicks(), saved.last_active,
        /*storage_namespace=*/nullptr, sessions::SerializedUserAgentOverride(),
        std::map<std::string, std::string>(), /*from_session_restore=*/false,
        std::nullopt);
  }
  for (const auto& [group_id, key] : recreated_groups) {
    if (!group_model || !group_model->ContainsTabGroup(group_id)) {
      continue;
    }
    for (const WorkspaceGroup& saved_group : state->before.groups) {
      if (saved_group.key == key) {
        model->ChangeTabGroupVisuals(
            group_id,
            tab_groups::TabGroupVisualData(saved_group.title, saved_group.color,
                                           saved_group.collapsed));
        break;
      }
    }
  }
  // B's tabs were restored unloaded: closing them runs no page handlers.
  for (const tabs::TabHandle& handle : state->new_tabs) {
    tabs::TabInterface* tab = handle.Get();
    if (tab && tab->GetContents() &&
        model->GetIndexOfTab(tab) != TabStripModel::kNoTab &&
        model->count() > 1) {
      model->CloseWebContents(tab->GetContents(), TabCloseTypes::CLOSE_NONE);
    }
  }
  pending_loads_.clear();
  load_timer_.Stop();
  service_->SetPendingSwitch(std::nullopt);
  AnimateWorkspaceSwitch(&*browser_, SwitchAnimationStep::kFadeIn,
                         !state->forward, base::DoNothing());
  if (const Workspace* workspace = bound_workspace()) {
    Announce(l10n_util::GetStringFUTF16(IDS_ORB_WORKSPACES_STAYED,
                                        workspace->name));
  }
  ScheduleSnapshot();
}

std::vector<tabs::TabHandle> WorkspaceWindowController::InsertTabs(
    const Workspace& workspace,
    bool select_active) {
  InsertJob job;
  job.workspace = workspace;
  job.select_active = select_active;
  InsertSomeTabs(job, job.workspace.tabs.size());
  ApplyGroupVisuals(job);
  return std::move(job.inserted);
}

bool WorkspaceWindowController::InsertSomeTabs(InsertJob& job,
                                               size_t max_tabs) {
  TabStripModel* model = browser_->GetTabStripModel();
  const std::vector<WorkspaceTab>& all = job.workspace.tabs;
  for (size_t done = 0; job.next < all.size() && done < max_tabs;
       ++job.next, ++done) {
    const size_t i = job.next;
    const WorkspaceTab& tab = all[i];
    std::vector<sessions::SerializedNavigationEntry> fallback;
    const std::vector<sessions::SerializedNavigationEntry>* navigations =
        &tab.navigations;
    int navigation_index = tab.current_navigation_index;
    if (navigations->empty()) {
      if (!tab.url.is_valid()) {
        continue;
      }
      fallback.push_back(MakeNavigationEntry(tab.url, tab.title));
      navigations = &fallback;
      navigation_index = 0;
    }
    std::optional<tab_groups::TabGroupId> group;
    if (tab.group_key && !tab.pinned && model->SupportsTabGroups()) {
      group = job.group_ids
                  .try_emplace(*tab.group_key,
                               tab_groups::TabGroupId::GenerateNew())
                  .first->second;
    }
    const bool select = job.select_active &&
                        static_cast<int>(i) == job.workspace.active_tab_index;
    content::WebContents* contents = chrome::AddRestoredTab(
        &*browser_, *navigations, model->count(), navigation_index,
        /*extension_app_id=*/std::string(), group, select, tab.pinned,
        base::TimeTicks(), tab.last_active, /*storage_namespace=*/nullptr,
        sessions::SerializedUserAgentOverride(),
        std::map<std::string, std::string>(), /*from_session_restore=*/false,
        /*is_active_browser=*/std::nullopt);
    if (!contents) {
      continue;
    }
    if (tabs::TabInterface* tab_interface =
            tabs::TabInterface::MaybeGetFromContents(contents)) {
      job.inserted.push_back(tab_interface->GetHandle());
    }
  }
  return job.next >= all.size();
}

void WorkspaceWindowController::ApplyGroupVisuals(const InsertJob& job) {
  TabStripModel* model = browser_->GetTabStripModel();
  TabGroupModel* group_model = model->group_model();
  if (!group_model) {
    return;
  }
  std::optional<tab_groups::TabGroupId> active_group;
  if (model->active_index() != TabStripModel::kNoTab) {
    active_group = model->GetTabGroupForTab(model->active_index());
  }
  for (const WorkspaceGroup& group : job.workspace.groups) {
    auto it = job.group_ids.find(group.key);
    if (it == job.group_ids.end() ||
        !group_model->ContainsTabGroup(it->second)) {
      continue;
    }
    // Never collapse the group that holds the active tab.
    const bool collapsed = group.collapsed && active_group != it->second;
    model->ChangeTabGroupVisuals(
        it->second,
        tab_groups::TabGroupVisualData(group.title, group.color, collapsed));
  }
}

void WorkspaceWindowController::StartBackgroundLoading(
    std::vector<tabs::TabHandle> tabs) {
  pending_loads_ = std::move(tabs);
  load_timer_.Start(FROM_HERE, kLoadInterval, this,
                    &WorkspaceWindowController::LoadNextTabs);
}

void WorkspaceWindowController::LoadNextTabs() {
  int started = 0;
  while (!pending_loads_.empty() && started < kTabsPerLoadStep) {
    tabs::TabHandle handle = pending_loads_.front();
    pending_loads_.erase(pending_loads_.begin());
    tabs::TabInterface* tab = handle.Get();
    if (tab && tab->GetContents()) {
      tab->GetContents()->GetController().LoadIfNecessary();
      ++started;
    }
  }
  if (pending_loads_.empty()) {
    load_timer_.Stop();
  }
}

void WorkspaceWindowController::Announce(const std::u16string& text) {
  AnnounceWorkspaceText(&*browser_, text);
}

void WorkspaceWindowController::OnTabStripModelChanged(
    TabStripModel* tab_strip_model,
    const TabStripModelChange& change,
    const TabStripSelectionChange& selection) {
  if (switch_) {
    if (change.type() == TabStripModelChange::kRemoved) {
      base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
          FROM_HERE,
          base::BindOnce(&WorkspaceWindowController::CheckSwitchProgress,
                         weak_factory_.GetWeakPtr()));
    }
    return;
  }
  ScheduleSnapshot();
}

void WorkspaceWindowController::OnTabChangedAt(tabs::TabInterface* tab,
                                               TabChangeType change_type) {
  ScheduleSnapshot();
}

void WorkspaceWindowController::OnTabPinnedStateChanged(tabs::TabInterface* tab,
                                                        int index) {
  ScheduleSnapshot();
}

void WorkspaceWindowController::OnTabGroupChanged(
    const TabGroupChange& change) {
  ScheduleSnapshot();
}

void WorkspaceWindowController::WillCloseAllTabs(
    TabStripModel* tab_strip_model) {
  if (switch_) {
    // The window closes mid-switch: stop inserting and closing tabs and keep
    // the journal for the next start (plan 10.8). No snapshot: the window
    // may hold a mix of both workspaces.
    AbandonSwitch();
    closing_ = true;
    return;
  }
  if (load_job_) {
    // Closing while a big workspace is still going in: the workspace on disk
    // is complete, the window is not, so nothing is saved. The batches pause
    // (ContinueLoadIntoEmptyWindow() stops while `closing_`) and go on if a
    // page keeps the window open (CloseAllTabsStopped()).
    closing_ = true;
    return;
  }
  // Last chance to save what the window holds (window close, shutdown).
  SnapshotNow();
  closing_ = true;
}

void WorkspaceWindowController::CloseAllTabsStopped(
    TabStripModel* tab_strip_model,
    CloseAllStoppedReason reason) {
  if (reason == kCloseAllCanceled) {
    closing_ = false;
    if (load_job_) {
      base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
          FROM_HERE,
          base::BindOnce(
              &WorkspaceWindowController::ContinueLoadIntoEmptyWindow,
              weak_factory_.GetWeakPtr()));
      return;
    }
    if (switch_abandoned_) {
      // A page kept the window open: it stays in its old workspace with
      // whatever tabs it has now; nothing was lost.
      switch_abandoned_ = false;
      service_->SetPendingSwitch(std::nullopt);
      AnimateWorkspaceSwitch(&*browser_, SwitchAnimationStep::kFadeIn, true,
                             base::DoNothing());
      ScheduleSnapshot();
    }
  }
}

void WorkspaceWindowController::OnTabStripModelDestroyed(
    TabStripModel* tab_strip_model) {
  tab_strip_destroyed_ = true;
  snapshot_timer_.Stop();
  load_timer_.Stop();
  switch_.reset();
  load_job_.reset();
}

void WorkspaceWindowController::OnWorkspaceDeleted(const base::Uuid& id) {
  if (switch_ && switch_->to == id && !switch_->swapped) {
    // DoSwap() sees the workspace is gone and stays.
    return;
  }
  if (bound_id_ == id) {
    // Deleting never closes tabs (plan 10.2, 10.3): the window keeps them and
    // becomes unsaved. Undo rebinds it.
    snapshot_timer_.Stop();
    Bind(std::nullopt);
    unbound_by_delete_ = id;
  }
}

void WorkspaceWindowController::OnWorkspaceRestored(const base::Uuid& id) {
  if (!bound_id_ && unbound_by_delete_ == id && !switch_ &&
      !FindWindowShowing(browser_->GetProfile(), id)) {
    Bind(id);
    SnapshotNow();
  }
}

}  // namespace orbverse::workspaces
