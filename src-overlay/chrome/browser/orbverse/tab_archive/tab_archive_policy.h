// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_POLICY_H_
#define CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_POLICY_H_

#include "base/time/time.h"
#include "url/gurl.h"

// Which idle tabs move to the archive (docs/TAB-ARCHIVE.md "Rules"). Pure
// functions on facts the window controller collects, so the rules are unit
// tested without a browser.
namespace orbverse::tab_archive {

enum class UrlKind {
  // Web pages, files and Orbverse pages: archived when idle.
  kArchivable,
  // New tab page and blank tabs: closed when idle, never archived (there is
  // nothing to come back to).
  kNewTabLike,
  // Everything else (data:, blob:, view-source:, javascript:...): left alone.
  kOther,
};

UrlKind ClassifyUrl(const GURL& url);

// What the window controller knows about one tab.
struct TabFacts {
  GURL url;
  // From tabs::TabInterface::GetLastActiveTime(). Null = unknown, never idle.
  base::Time last_active;
  bool active = false;
  bool pinned = false;
  bool in_group = false;
  // Still loading (also a page that is starting a download).
  bool loading = false;
  // Playing or recently played sound, picture in picture, camera,
  // microphone, screen or window capture, Bluetooth/USB/serial devices,
  // DevTools open, a site on Memory Saver's "Always keep these sites
  // active" list, an extension that keeps the tab, typed form input or a
  // beforeunload handler: the "cannot discard" reasons Memory Saver uses
  // (DiscardEligibilityPolicy) that mean closing the tab would lose
  // something.
  bool in_use = false;
};

struct PolicySettings {
  // Zero = "Never".
  base::TimeDelta idle_after;
  // "Include tabs in groups" (off by default).
  bool include_groups = false;
};

enum class Decision {
  kKeep,
  // Close the tab and add it to the archive.
  kArchive,
  // Close the tab without adding it to the archive.
  kDrop,
};

Decision Decide(const TabFacts& tab,
                const PolicySettings& settings,
                base::Time now);

}  // namespace orbverse::tab_archive

#endif  // CHROME_BROWSER_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_POLICY_H_
