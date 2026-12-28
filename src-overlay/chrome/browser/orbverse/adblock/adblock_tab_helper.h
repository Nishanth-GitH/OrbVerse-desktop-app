// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_TAB_HELPER_H_
#define CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_TAB_HELPER_H_

#include <cstdint>
#include <map>
#include <string>

#include "base/observer_list.h"
#include "base/process/kill.h"
#include "base/observer_list_types.h"
#include "components/orbverse_adblock/core/adblock_types.h"
#include "content/public/browser/web_contents_observer.h"
#include "content/public/browser/web_contents_user_data.h"

namespace orbverse_adblock {

// Per-tab counts for the address-bar shield and the panel
// (docs/ADBLOCK-PLAN.md 4.2, 4.3). Created on the first block in a tab;
// counts reset on every cross-document navigation of the primary page.
class AdblockTabHelper
    : public content::WebContentsObserver,
      public content::WebContentsUserData<AdblockTabHelper> {
 public:
  class Observer : public base::CheckedObserver {
   public:
    virtual void OnAdblockCountsChanged(AdblockTabHelper* helper) = 0;
  };

  struct HostCount {
    uint32_t count = 0;
    Category category = Category::kAd;
  };

  AdblockTabHelper(const AdblockTabHelper&) = delete;
  AdblockTabHelper& operator=(const AdblockTabHelper&) = delete;
  ~AdblockTabHelper() override;

  // A network request of this tab was blocked.
  void OnRequestBlocked(const std::string& host, Category category);
  // The content script hid elements (`cookie` of them from cookie lists).
  void OnElementsHidden(uint32_t total, uint32_t cookie);

  uint32_t ads() const { return ads_; }
  uint32_t trackers() const { return trackers_; }
  uint32_t cookie_notices() const { return cookie_notices_; }
  uint32_t total() const;
  const std::map<std::string, HostCount>& hosts() const { return hosts_; }

  void AddObserver(Observer* observer);
  void RemoveObserver(Observer* observer);

  // content::WebContentsObserver:
  void DidFinishNavigation(
      content::NavigationHandle* navigation_handle) override;
  // Crash-loop guard (docs/ADBLOCK-PLAN.md 3.6): a renderer crash on a page
  // the blocker injected into counts as a cosmetic failure for the site.
  void PrimaryMainFrameRenderProcessGone(
      base::TerminationStatus status) override;

 private:
  friend class content::WebContentsUserData<AdblockTabHelper>;
  explicit AdblockTabHelper(content::WebContents* web_contents);

  void Notify();

  uint32_t ads_ = 0;
  uint32_t trackers_ = 0;
  uint32_t cookie_notices_ = 0;
  uint32_t hidden_ = 0;
  std::map<std::string, HostCount> hosts_;
  base::ObserverList<Observer> observers_;

  WEB_CONTENTS_USER_DATA_KEY_DECL();
};

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_TAB_HELPER_H_
