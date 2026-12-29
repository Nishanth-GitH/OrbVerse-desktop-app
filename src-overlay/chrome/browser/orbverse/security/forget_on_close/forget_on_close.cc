// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/security/forget_on_close/forget_on_close.h"

#include <map>
#include <memory>
#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "base/location.h"
#include "base/memory/weak_ptr.h"
#include "base/supports_user_data.h"
#include "base/task/single_thread_task_runner.h"
#include "base/time/time.h"
#include "base/values.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "components/prefs/pref_service.h"
#include "components/prefs/scoped_user_pref_update.h"
#include "components/user_prefs/user_prefs.h"
#include "content/public/browser/browser_context.h"
#include "content/public/browser/browsing_data_filter_builder.h"
#include "content/public/browser/browsing_data_remover.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/page.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_contents_observer.h"
#include "content/public/browser/web_contents_user_data.h"
#include "url/gurl.h"

namespace orbverse::security::forget_on_close {

namespace {

// Wait a little before deleting, so moving between pages of a site in a new
// tab (open link, close old tab) doesn't delete the site's sign-in.
constexpr base::TimeDelta kDeleteDelay = base::Seconds(3);

constexpr char kCountsKey[] = "orbverse_forget_on_close_counts";

// Number of tabs per site in one BrowserContext (attached to it, so it goes
// away with the profile).
class SiteCounts : public base::SupportsUserData::Data {
 public:
  static SiteCounts& Get(content::BrowserContext* context) {
    auto* counts = static_cast<SiteCounts*>(context->GetUserData(kCountsKey));
    if (!counts) {
      auto owned = std::make_unique<SiteCounts>();
      counts = owned.get();
      context->SetUserData(kCountsKey, std::move(owned));
    }
    return *counts;
  }

  void Add(const std::string& site) { ++counts_[site]; }

  // Returns true when this was the last tab of `site`.
  bool Remove(const std::string& site) {
    auto it = counts_.find(site);
    if (it == counts_.end()) {
      return false;
    }
    if (--it->second > 0) {
      return false;
    }
    counts_.erase(it);
    return true;
  }

  bool Has(const std::string& site) const { return counts_.contains(site); }

 private:
  std::map<std::string, int> counts_;
};

bool ListContains(const PrefService& pref_service, const std::string& site) {
  for (const base::Value& value :
       pref_service.GetList(prefs::kForgetOnCloseSites)) {
    if (value.is_string() && value.GetString() == site) {
      return true;
    }
  }
  return false;
}

void DeleteSiteDataIfStillClosed(base::WeakPtr<content::BrowserContext> weak,
                                 std::string site) {
  content::BrowserContext* context = weak.get();
  if (!context || context->ShutdownStarted() ||
      SiteCounts::Get(context).Has(site) ||
      !ListContains(*user_prefs::UserPrefs::Get(context), site)) {
    return;
  }
  auto filter = content::BrowsingDataFilterBuilder::Create(
      content::BrowsingDataFilterBuilder::Mode::kDelete);
  filter->AddRegisterableDomain(site);
  context->GetBrowsingDataRemover()->RemoveWithFilter(
      base::Time(), base::Time::Max(),
      content::BrowsingDataRemover::DATA_TYPE_COOKIES |
          content::BrowsingDataRemover::DATA_TYPE_DOM_STORAGE |
          content::BrowsingDataRemover::DATA_TYPE_CACHE,
      content::BrowsingDataRemover::ORIGIN_TYPE_UNPROTECTED_WEB |
          content::BrowsingDataRemover::ORIGIN_TYPE_PROTECTED_WEB,
      std::move(filter));
}

void OnSiteReleased(content::BrowserContext* context, const std::string& site) {
  if (site.empty() || !SiteCounts::Get(context).Remove(site) ||
      context->ShutdownStarted() ||
      !ListContains(*user_prefs::UserPrefs::Get(context), site)) {
    return;
  }
  base::SingleThreadTaskRunner::GetCurrentDefault()->PostDelayedTask(
      FROM_HERE,
      base::BindOnce(&DeleteSiteDataIfStillClosed, context->GetWeakPtr(), site),
      kDeleteDelay);
}

// Keeps the site of the tab's current page counted.
class ForgetOnCloseTabHelper
    : public content::WebContentsObserver,
      public content::WebContentsUserData<ForgetOnCloseTabHelper> {
 public:
  ForgetOnCloseTabHelper(const ForgetOnCloseTabHelper&) = delete;
  ForgetOnCloseTabHelper& operator=(const ForgetOnCloseTabHelper&) = delete;
  ~ForgetOnCloseTabHelper() override = default;

  // content::WebContentsObserver:
  void PrimaryPageChanged(content::Page& page) override {
    SetSite(orbverse::protections::GetSiteKey(
        page.GetMainDocument().GetLastCommittedURL()));
  }
  void WebContentsDestroyed() override { SetSite(std::string()); }

 private:
  friend class content::WebContentsUserData<ForgetOnCloseTabHelper>;

  explicit ForgetOnCloseTabHelper(content::WebContents* web_contents)
      : content::WebContentsObserver(web_contents),
        content::WebContentsUserData<ForgetOnCloseTabHelper>(*web_contents) {}

  void SetSite(std::string site) {
    if (site == site_) {
      return;
    }
    content::BrowserContext* context = GetWebContents().GetBrowserContext();
    // Count the new site first, so a same-site hop never reaches zero.
    if (!site.empty()) {
      SiteCounts::Get(context).Add(site);
    }
    std::string old_site = std::exchange(site_, std::move(site));
    OnSiteReleased(context, old_site);
  }

  std::string site_;

  WEB_CONTENTS_USER_DATA_KEY_DECL();
};

WEB_CONTENTS_USER_DATA_KEY_IMPL(ForgetOnCloseTabHelper);

}  // namespace

bool IsEnabledForSite(const PrefService& pref_service, const GURL& url) {
  const std::string site = orbverse::protections::GetSiteKey(url);
  return !site.empty() && ListContains(pref_service, site);
}

bool IsEnabledForSite(content::BrowserContext* context, const GURL& url) {
  return context &&
         IsEnabledForSite(*user_prefs::UserPrefs::Get(context), url);
}

void SetEnabledForSite(content::BrowserContext* context,
                       const GURL& url,
                       bool enabled) {
  const std::string site = orbverse::protections::GetSiteKey(url);
  if (!context || context->IsOffTheRecord() || site.empty()) {
    return;
  }
  ScopedListPrefUpdate update(user_prefs::UserPrefs::Get(context),
                              prefs::kForgetOnCloseSites);
  base::ListValue& list = update.Get();
  list.EraseValue(base::Value(site));
  if (enabled) {
    list.Append(site);
  }
}

void MaybeTrackNavigation(content::NavigationHandle& handle) {
  if (!handle.IsInPrimaryMainFrame()) {
    return;
  }
  content::WebContents* web_contents = handle.GetWebContents();
  if (!web_contents || web_contents->GetBrowserContext()->IsOffTheRecord()) {
    return;
  }
  ForgetOnCloseTabHelper::CreateForWebContents(web_contents);
}

}  // namespace orbverse::security::forget_on_close
