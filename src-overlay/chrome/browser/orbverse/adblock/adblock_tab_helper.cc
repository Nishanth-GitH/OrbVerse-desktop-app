// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/orbverse/adblock/adblock_tab_helper.h"

#include <algorithm>

#include "chrome/browser/orbverse/adblock/adblock_service.h"
#include "chrome/browser/orbverse/adblock/adblock_stats.h"
#include "chrome/browser/profiles/profile.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/web_contents.h"

namespace orbverse_adblock {

namespace {
constexpr size_t kMaxHosts = 500;
}  // namespace

AdblockTabHelper::AdblockTabHelper(content::WebContents* web_contents)
    : content::WebContentsObserver(web_contents),
      content::WebContentsUserData<AdblockTabHelper>(*web_contents) {}

AdblockTabHelper::~AdblockTabHelper() = default;

uint32_t AdblockTabHelper::total() const {
  return ads_ + trackers_ + cookie_notices_ + hidden_;
}

void AdblockTabHelper::OnRequestBlocked(const std::string& host,
                                        Category category) {
  switch (category) {
    case Category::kAd:
    case Category::kHarmful:
      ++ads_;
      break;
    case Category::kTracker:
      ++trackers_;
      break;
    case Category::kCookieNotice:
      ++cookie_notices_;
      break;
  }
  if (hosts_.size() < kMaxHosts || hosts_.contains(host)) {
    HostCount& entry = hosts_[host];
    ++entry.count;
    entry.category = category;
  }
  // Nothing from private windows is counted (AdblockStats::Get() returns
  // nullptr for off-the-record profiles).
  if (AdblockStats* stats = AdblockStats::Get(
          Profile::FromBrowserContext(web_contents()->GetBrowserContext()))) {
    stats->Record(category, host);
  }
  Notify();
}

void AdblockTabHelper::OnElementsHidden(uint32_t total, uint32_t cookie) {
  const uint32_t cookie_part = std::min(cookie, total);
  hidden_ += total - cookie_part;
  cookie_notices_ += cookie_part;
  Notify();
}

void AdblockTabHelper::AddObserver(Observer* observer) {
  observers_.AddObserver(observer);
}

void AdblockTabHelper::RemoveObserver(Observer* observer) {
  observers_.RemoveObserver(observer);
}

void AdblockTabHelper::DidFinishNavigation(
    content::NavigationHandle* navigation_handle) {
  if (!navigation_handle->IsInPrimaryMainFrame() ||
      !navigation_handle->HasCommitted() ||
      navigation_handle->IsSameDocument()) {
    return;
  }
  ads_ = trackers_ = cookie_notices_ = hidden_ = 0;
  hosts_.clear();
  Notify();
}

void AdblockTabHelper::PrimaryMainFrameRenderProcessGone(
    base::TerminationStatus status) {
  if (status != base::TERMINATION_STATUS_PROCESS_CRASHED &&
      status != base::TERMINATION_STATUS_ABNORMAL_TERMINATION) {
    return;
  }
  if (AdblockService* service = AdblockService::Get()) {
    service->RecordCosmeticFailure(web_contents()->GetLastCommittedURL());
  }
}

void AdblockTabHelper::Notify() {
  for (Observer& observer : observers_) {
    observer.OnAdblockCountsChanged(this);
  }
}

WEB_CONTENTS_USER_DATA_KEY_IMPL(AdblockTabHelper);

}  // namespace orbverse_adblock
