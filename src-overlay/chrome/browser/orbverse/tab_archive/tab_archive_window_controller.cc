// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/tab_archive/tab_archive_window_controller.h"

#include <algorithm>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/location.h"
#include "base/memory/ref_counted_memory.h"
#include "base/task/sequenced_task_runner.h"
#include "base/uuid.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_commands.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_policy.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_prefs.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_service.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_service_factory.h"
#include "chrome/browser/orbverse/workspaces/workspace.h"
#include "chrome/browser/orbverse/workspaces/workspace_window_controller.h"
#include "chrome/browser/performance_manager/policies/cannot_discard_reason.h"
#include "chrome/browser/performance_manager/policies/discard_eligibility_policy.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_tabrestore.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_group_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "components/favicon/content/content_favicon_driver.h"
#include "components/performance_manager/public/graph/page_node.h"
#include "components/performance_manager/public/performance_manager.h"
#include "components/prefs/pref_service.h"
#include "components/sessions/core/serialized_navigation_entry.h"
#include "components/sessions/core/serialized_user_agent_override.h"
#include "components/tab_groups/tab_group_id.h"
#include "components/tab_groups/tab_group_visual_data.h"
#include "components/tabs/public/tab_group.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/navigation_entry.h"
#include "content/public/browser/web_contents.h"
#include "ui/gfx/image/image.h"

namespace orbverse::tab_archive {

namespace {

using performance_manager::PageNode;
using performance_manager::PerformanceManager;
using performance_manager::policies::CannotDiscardReason;
using performance_manager::policies::DiscardEligibilityPolicy;

// The teaching card waits until the strip has laid out the button.
constexpr base::TimeDelta kTeachingDelay = base::Milliseconds(600);

// Memory Saver's "cannot discard" reasons that also mean "do not archive":
// closing the tab would stop something the user is using or lose input.
// Reasons that are only about discarding (already discarded, a PDF,
// notifications allowed, recently visible...) do not keep a tab.
bool KeepsTabOpen(CannotDiscardReason reason) {
  switch (reason) {
    case CannotDiscardReason::kAudible:
    case CannotDiscardReason::kRecentlyAudible:
    case CannotDiscardReason::kPictureInPicture:
    case CannotDiscardReason::kOptedOut:
    case CannotDiscardReason::kExtensionProtected:
    case CannotDiscardReason::kCapturingVideo:
    case CannotDiscardReason::kCapturingAudio:
    case CannotDiscardReason::kBeingMirrored:
    case CannotDiscardReason::kCapturingWindow:
    case CannotDiscardReason::kCapturingDisplay:
    case CannotDiscardReason::kConnectedToBluetooth:
    case CannotDiscardReason::kConnectedToUSB:
    case CannotDiscardReason::kDevToolsOpen:
    case CannotDiscardReason::kBackgroundActivity:
    case CannotDiscardReason::kFormInteractions:
    case CannotDiscardReason::kUserEdits:
    case CannotDiscardReason::kGlicShared:
    case CannotDiscardReason::kWebApp:
    case CannotDiscardReason::kNotATab:
      return true;
    default:
      return false;
  }
}

// True when closing the tab would stop playback or capture or lose typed
// input (docs/TAB-ARCHIVE.md "Rules").
bool IsTabInUse(content::WebContents* contents) {
  if (contents->IsBeingCaptured() || contents->IsCurrentlyAudible() ||
      contents->HasPictureInPictureVideo()) {
    return true;
  }
  // A page that would ask "Leave site?" (unsaved changes).
  if (!contents->WasDiscarded() && contents->NeedToFireBeforeUnload()) {
    return true;
  }
  if (!PerformanceManager::IsAvailable()) {
    return false;
  }
  base::WeakPtr<PageNode> page_node =
      PerformanceManager::GetPrimaryPageNodeForWebContents(contents);
  DiscardEligibilityPolicy* policy =
      DiscardEligibilityPolicy::GetFromGraph(PerformanceManager::GetGraph());
  if (!page_node || !policy) {
    return false;
  }
  std::vector<CannotDiscardReason> reasons;
  policy->CanDiscardWithCustomRecentVisibilityWindow(
      page_node.get(), DiscardEligibilityPolicy::DiscardReason::PROACTIVE,
      base::TimeDelta(), &reasons);
  return std::any_of(reasons.begin(), reasons.end(), KeepsTabOpen);
}

GURL GetTabUrl(content::WebContents* contents) {
  if (content::NavigationEntry* entry =
          contents->GetController().GetLastCommittedEntry()) {
    if (!entry->GetVirtualURL().is_empty()) {
      return entry->GetVirtualURL();
    }
  }
  return contents->GetVisibleURL();
}

std::string GetFaviconPng(content::WebContents* contents) {
  favicon::ContentFaviconDriver* driver =
      favicon::ContentFaviconDriver::FromWebContents(contents);
  if (!driver || !driver->FaviconIsValid()) {
    return std::string();
  }
  const gfx::Image image = driver->GetFavicon();
  if (image.IsEmpty()) {
    return std::string();
  }
  scoped_refptr<base::RefCountedMemory> png = image.As1xPNGBytes();
  if (!png || png->size() == 0 || png->size() > kMaxFaviconBytes) {
    return std::string();
  }
  return std::string(png->begin(), png->end());
}

}  // namespace

DEFINE_USER_DATA(TabArchiveWindowController);

// static
std::unique_ptr<TabArchiveWindowController>
TabArchiveWindowController::MaybeCreate(BrowserWindowInterface* browser) {
  if (!browser ||
      browser->GetType() != BrowserWindowInterface::Type::TYPE_NORMAL) {
    return nullptr;
  }
  Profile* profile = browser->GetProfile();
  // Private windows never archive (their profile is off the record).
  if (!profile || !profile->IsRegularProfile()) {
    return nullptr;
  }
  TabArchiveService* service = TabArchiveServiceFactory::GetForProfile(profile);
  if (!service) {
    return nullptr;
  }
  return std::make_unique<TabArchiveWindowController>(*browser, *service);
}

// static
TabArchiveWindowController* TabArchiveWindowController::From(
    BrowserWindowInterface* browser) {
  return browser ? Get(browser->GetUnownedUserDataHost()) : nullptr;
}

TabArchiveWindowController::TabArchiveWindowController(
    BrowserWindowInterface& browser,
    TabArchiveService& service)
    : browser_(browser),
      service_(service),
      scoped_data_(browser.GetUnownedUserDataHost(), *this) {
  // base::Unretained: the timers and the subscription are members.
  first_check_timer_.Start(
      FROM_HERE, kFirstCheckDelay,
      base::BindOnce(&TabArchiveWindowController::OnTimer,
                     base::Unretained(this)));
  check_timer_.Start(FROM_HERE, kCheckInterval,
                     base::BindRepeating(&TabArchiveWindowController::OnTimer,
                                         base::Unretained(this)));
  did_become_active_subscription_ = browser.RegisterDidBecomeActive(
      base::BindRepeating(&TabArchiveWindowController::OnBecameActive,
                          base::Unretained(this)));
}

TabArchiveWindowController::~TabArchiveWindowController() = default;

// static
std::string TabArchiveWindowController::GetWorkspaceKeyFor(
    const BrowserWindowInterface* browser) {
  const workspaces::WorkspaceWindowController* workspace =
      workspaces::WorkspaceWindowController::From(browser);
  if (!workspace || !workspace->bound_id()) {
    return std::string();
  }
  return workspace->bound_id()->AsLowercaseString();
}

std::string TabArchiveWindowController::GetWorkspaceKey() const {
  return GetWorkspaceKeyFor(&*browser_);
}

void TabArchiveWindowController::OnTimer() {
  CheckNow();
}

void TabArchiveWindowController::OnBecameActive(
    BrowserWindowInterface* browser) {
  if (!last_check_.is_null() &&
      base::TimeTicks::Now() - last_check_ < kMinActivationInterval) {
    MaybeShowTeachingBubble();
    return;
  }
  // After the activation has been handled (the active tab is updated).
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(
                     [](base::WeakPtr<TabArchiveWindowController> self) {
                       if (self) {
                         self->CheckNow();
                         self->MaybeShowTeachingBubble();
                       }
                     },
                     weak_factory_.GetWeakPtr()));
}

size_t TabArchiveWindowController::CheckNow() {
  last_check_ = base::TimeTicks::Now();
  Profile* profile = browser_->GetProfile();
  PolicySettings settings;
  settings.idle_after = prefs::GetIdleThreshold(profile->GetPrefs());
  settings.include_groups = prefs::IncludeGroups(profile->GetPrefs());
  if (!settings.idle_after.is_positive() || !service_->loaded() ||
      browser_->IsDeleteScheduled()) {
    return 0;
  }
  // Never while the window switches workspaces: its tabs are in motion.
  if (const workspaces::WorkspaceWindowController* workspace =
          workspaces::WorkspaceWindowController::From(
              const_cast<const BrowserWindowInterface*>(&*browser_));
      workspace && workspace->is_switching()) {
    return 0;
  }
  TabStripModel* model = browser_->GetTabStripModel();
  if (!model || model->empty()) {
    return 0;
  }

  const base::Time now = base::Time::Now();
  std::vector<tabs::TabHandle> to_close;
  std::vector<ArchivedTab> archived;
  std::map<int32_t, base::Time> arrived;
  for (int i = 0; i < model->count(); ++i) {
    tabs::TabInterface* tab = model->GetTabAtIndex(i);
    content::WebContents* contents = tab ? tab->GetContents() : nullptr;
    if (!contents) {
      continue;
    }
    const int32_t key = tab->GetHandle().raw_value();
    base::Time arrived_at;
    if (auto it = arrived_.find(key); it != arrived_.end()) {
      arrived_at = it->second;
    } else if (first_check_done_) {
      arrived_at = now;
    }
    if (!arrived_at.is_null()) {
      arrived[key] = arrived_at;
    }
    if (to_close.size() >= kMaxTabsPerCheck) {
      continue;
    }
    TabFacts facts;
    facts.url = GetTabUrl(contents);
    facts.last_active = std::max(tab->GetLastActiveTime(), arrived_at);
    // The active tab, and both sides of a split view.
    facts.active = i == model->active_index() || tab->IsActivated() ||
                   tab->IsVisible();
    facts.pinned = tab->IsPinned();
    facts.in_group = tab->GetGroup().has_value();
    facts.loading = contents->IsLoading();
    const Decision decision = Decide(facts, settings, now);
    if (decision == Decision::kKeep) {
      continue;
    }
    // Only now the more expensive checks (page state).
    if (IsTabInUse(contents)) {
      continue;
    }
    if (decision == Decision::kArchive) {
      archived.push_back(MakeEntry(tab, contents, now));
    }
    to_close.push_back(tab->GetHandle());
  }
  // Forget tabs that are gone.
  arrived_ = std::move(arrived);
  first_check_done_ = true;
  if (to_close.empty()) {
    return 0;
  }

  // Newest-used first, as the panel lists them.
  std::stable_sort(archived.begin(), archived.end(),
                   [](const ArchivedTab& a, const ArchivedTab& b) {
                     return a.last_active > b.last_active;
                   });
  service_->Add(std::move(archived));

  // Close without "Recently closed" entries (the archive is where they
  // went). The strip never becomes empty: the active tab always stays.
  size_t closed = 0;
  for (const tabs::TabHandle& handle : to_close) {
    tabs::TabInterface* tab = handle.Get();
    if (!tab || model->count() <= 1 ||
        model->GetIndexOfTab(tab) == TabStripModel::kNoTab) {
      continue;
    }
    if (content::WebContents* contents = tab->GetContents()) {
      model->CloseWebContents(contents, TabCloseTypes::CLOSE_NONE);
      ++closed;
    }
  }
  MaybeShowTeachingBubble();
  return closed;
}

ArchivedTab TabArchiveWindowController::MakeEntry(
    tabs::TabInterface* tab,
    content::WebContents* contents,
    base::Time now) const {
  ArchivedTab entry;
  entry.id = base::Uuid::GenerateRandomV4().AsLowercaseString();
  entry.url = GetTabUrl(contents);
  entry.title = contents->GetTitle();
  if (entry.title.size() > kMaxTitleLength) {
    entry.title.resize(kMaxTitleLength);
  }
  entry.favicon_png = GetFaviconPng(contents);
  entry.last_active = tab->GetLastActiveTime();
  entry.archived = now;
  entry.workspace_id = GetWorkspaceKey();
  if (const std::optional<tab_groups::TabGroupId> group_id = tab->GetGroup()) {
    TabGroupModel* groups = browser_->GetTabStripModel()->group_model();
    if (groups && groups->ContainsTabGroup(*group_id)) {
      if (const tab_groups::TabGroupVisualData* visuals =
              groups->GetTabGroup(*group_id)->visual_data()) {
        entry.group_title = visuals->title();
        entry.group_color = visuals->color();
      }
    }
  }
  return entry;
}

void TabArchiveWindowController::OpenEntry(const ArchivedTab& entry,
                                           bool select) {
  TabStripModel* model = browser_->GetTabStripModel();
  const std::vector<sessions::SerializedNavigationEntry> navigations = {
      workspaces::MakeNavigationEntry(entry.url, entry.title)};
  content::WebContents* contents = chrome::AddRestoredTab(
      &*browser_, navigations, model->count(), /*selected_navigation=*/0,
      /*extension_app_id=*/std::string(), /*group=*/std::nullopt, select,
      /*pin=*/false, base::TimeTicks::Now(), base::Time::Now(),
      /*storage_namespace=*/nullptr, sessions::SerializedUserAgentOverride(),
      std::map<std::string, std::string>(), /*from_session_restore=*/false,
      std::nullopt);
  if (!contents || !entry.group_color || !model->SupportsTabGroups()) {
    return;
  }
  const int index = model->GetIndexOfWebContents(contents);
  if (index == TabStripModel::kNoTab) {
    return;
  }
  // Back into its group: the window's group with the same name and colour,
  // or a new one like it.
  TabGroupModel* groups = model->group_model();
  for (const tab_groups::TabGroupId& group_id : groups->ListTabGroups()) {
    const tab_groups::TabGroupVisualData* visuals =
        groups->GetTabGroup(group_id)->visual_data();
    if (visuals && visuals->title() == entry.group_title &&
        visuals->color() == *entry.group_color) {
      model->AddToExistingGroup({index}, group_id, /*add_to_end=*/true);
      return;
    }
  }
  const tab_groups::TabGroupId group_id = model->AddToNewGroup({index});
  model->ChangeTabGroupVisuals(
      group_id, tab_groups::TabGroupVisualData(
                    entry.group_title,
                    tab_groups::TabGroupColorId(*entry.group_color)));
}

bool TabArchiveWindowController::Reopen(const std::string& id, bool select) {
  std::optional<ArchivedTab> entry = service_->Take(id);
  if (!entry) {
    return false;
  }
  OpenEntry(*entry, select);
  return true;
}

void TabArchiveWindowController::ReopenAll() {
  std::vector<ArchivedTab> entries =
      service_->TakeAllForWorkspace(GetWorkspaceKey());
  // Newest first in the archive; open oldest first so the strip reads in
  // the same order and the newest ends up active.
  for (size_t i = entries.size(); i > 0; --i) {
    OpenEntry(entries[i - 1], /*select=*/i == 1);
  }
}

void TabArchiveWindowController::Delete(const std::string& id) {
  service_->Remove(id);
}

void TabArchiveWindowController::ClearArchive() {
  service_->ClearWorkspace(GetWorkspaceKey());
}

void TabArchiveWindowController::MarkSeen() {
  service_->MarkSeen(GetWorkspaceKey());
}

void TabArchiveWindowController::MaybeShowTeachingBubble() {
  PrefService* pref_service = browser_->GetProfile()->GetPrefs();
  if (pref_service->GetBoolean(prefs::kTeachingShown) ||
      !browser_->IsActive() ||
      service_->CountForWorkspace(GetWorkspaceKey()) == 0 ||
      teaching_timer_.IsRunning()) {
    return;
  }
  teaching_timer_.Start(
      FROM_HERE, kTeachingDelay,
      base::BindOnce(
          [](TabArchiveWindowController* self) {
            PrefService* pref_service =
                self->browser_->GetProfile()->GetPrefs();
            if (pref_service->GetBoolean(prefs::kTeachingShown)) {
              return;
            }
            if (ShowTabArchiveTeachingBubble(&*self->browser_)) {
              pref_service->SetBoolean(prefs::kTeachingShown, true);
            }
          },
          base::Unretained(this)));
}

}  // namespace orbverse::tab_archive
