// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_WINDOW_CONTROLLER_H_
#define CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_WINDOW_CONTROLLER_H_

#include <cstdint>
#include <map>
#include <memory>
#include <string>

#include "base/callback_list.h"
#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_entry.h"
#include "ui/base/unowned_user_data/scoped_unowned_user_data.h"

class BrowserWindowInterface;

namespace content {
class WebContents;
}

namespace tabs {
class TabInterface;
}

namespace orbverse::tab_archive {

class TabArchiveService;

// Archives the idle tabs of one normal window of a regular profile and
// reopens archived tabs in it (docs/TAB-ARCHIVE.md). Owned by
// BrowserWindowFeatures (patch archive/0002); reachable with From().
//
// Checks run 30 s after the window opens, every 10 minutes, and when the
// window becomes active (at most once a minute). A check looks at each tab
// once (a few field reads per tab, no page work) and closes the tabs the
// rules in tab_archive_policy.h pick, without "Recently closed" entries;
// archivable ones are added to the archive of the window's workspace.
class TabArchiveWindowController {
 public:
  DECLARE_USER_DATA(TabArchiveWindowController);

  static constexpr base::TimeDelta kCheckInterval = base::Minutes(10);
  static constexpr base::TimeDelta kFirstCheckDelay = base::Seconds(30);
  static constexpr base::TimeDelta kMinActivationInterval = base::Minutes(1);
  // At most this many tabs move per check, so one check stays short.
  static constexpr size_t kMaxTabsPerCheck = 50;

  // Null for windows that do not take part (not TYPE_NORMAL, Incognito,
  // Guest, no service).
  static std::unique_ptr<TabArchiveWindowController> MaybeCreate(
      BrowserWindowInterface* browser);
  static TabArchiveWindowController* From(BrowserWindowInterface* browser);
  // Workspace id of `browser` ("" when it is not saved to a workspace).
  static std::string GetWorkspaceKeyFor(const BrowserWindowInterface* browser);

  TabArchiveWindowController(BrowserWindowInterface& browser,
                             TabArchiveService& service);
  TabArchiveWindowController(const TabArchiveWindowController&) = delete;
  TabArchiveWindowController& operator=(const TabArchiveWindowController&) =
      delete;
  ~TabArchiveWindowController();

  BrowserWindowInterface* browser() { return &*browser_; }
  TabArchiveService* service() { return &*service_; }

  // Workspace id of the window ("" when it is not saved to a workspace).
  // Archived tabs belong to it and the panel shows only its entries.
  std::string GetWorkspaceKey() const;

  // Runs a check now. Returns how many tabs were closed.
  size_t CheckNow();

  // Opens archived tab `id` at the end of the strip and removes it from
  // the archive. `select` = make it the active tab. Returns false when the
  // entry is gone.
  bool Reopen(const std::string& id, bool select);
  // Opens every archived tab of the window's workspace (oldest first, the
  // newest ends up active) and empties that archive.
  void ReopenAll();
  void Delete(const std::string& id);
  // "Clear archive": the window's workspace only.
  void ClearArchive();
  // The panel was opened: the dot goes away.
  void MarkSeen();

 private:
  void OnTimer();
  void OnBecameActive(BrowserWindowInterface* browser);
  // The one-time teaching card, once something was archived.
  void MaybeShowTeachingBubble();
  ArchivedTab MakeEntry(tabs::TabInterface* tab,
                        content::WebContents* contents,
                        base::Time now) const;
  void OpenEntry(const ArchivedTab& entry, bool select);

  const raw_ref<BrowserWindowInterface> browser_;
  const raw_ref<TabArchiveService> service_;
  base::OneShotTimer first_check_timer_;
  base::RepeatingTimer check_timer_;
  base::OneShotTimer teaching_timer_;
  base::TimeTicks last_check_;
  // Tabs that came into the window after its first check (a workspace
  // switch, a tab moved from another window, a reopened tab) count as used
  // when they arrived: a workspace that was closed for days does not lose
  // its tabs to the archive right after it is opened. Keyed by
  // TabHandle::raw_value().
  std::map<int32_t, base::Time> arrived_;
  bool first_check_done_ = false;
  base::CallbackListSubscription did_become_active_subscription_;
  ui::ScopedUnownedUserData<TabArchiveWindowController> scoped_data_;
  base::WeakPtrFactory<TabArchiveWindowController> weak_factory_{this};
};

}  // namespace orbverse::tab_archive

#endif  // CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_WINDOW_CONTROLLER_H_
