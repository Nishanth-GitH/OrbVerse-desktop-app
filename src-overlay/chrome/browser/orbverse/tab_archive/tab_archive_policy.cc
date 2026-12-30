// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/tab_archive/tab_archive_policy.h"

#include "url/url_constants.h"

namespace orbverse::tab_archive {

namespace {

// Internal page hosts of the new tab page (chrome://newtab and the WebUI
// new tab page that replaces it). Literal so this target needs no
// //chrome/common dependency.
constexpr const char* kNewTabHosts[] = {
    "newtab",
    "new-tab-page",
    "new-tab-page-third-party",
};

}  // namespace

UrlKind ClassifyUrl(const GURL& url) {
  if (url.is_empty() || !url.is_valid() || url.IsAboutBlank()) {
    return UrlKind::kNewTabLike;
  }
  if (url.SchemeIs(url::kAboutScheme) && url.path() == "newtab") {
    return UrlKind::kNewTabLike;
  }
  if (url.SchemeIs("chrome") || url.SchemeIs("chrome-search")) {
    for (const char* host : kNewTabHosts) {
      if (url.host() == host) {
        return UrlKind::kNewTabLike;
      }
    }
    if (url.SchemeIs("chrome-search")) {
      return UrlKind::kNewTabLike;
    }
    return UrlKind::kArchivable;
  }
  if (url.SchemeIsHTTPOrHTTPS() || url.SchemeIsFile() ||
      url.SchemeIs("chrome-extension")) {
    return UrlKind::kArchivable;
  }
  return UrlKind::kOther;
}

Decision Decide(const TabFacts& tab,
                const PolicySettings& settings,
                base::Time now) {
  if (!settings.idle_after.is_positive()) {
    return Decision::kKeep;
  }
  if (tab.active || tab.pinned || tab.loading || tab.in_use) {
    return Decision::kKeep;
  }
  if (tab.in_group && !settings.include_groups) {
    return Decision::kKeep;
  }
  // Unknown or future times (clock changes) never count as idle.
  if (tab.last_active.is_null() || tab.last_active > now ||
      now - tab.last_active < settings.idle_after) {
    return Decision::kKeep;
  }
  switch (ClassifyUrl(tab.url)) {
    case UrlKind::kArchivable:
      return Decision::kArchive;
    case UrlKind::kNewTabLike:
      return Decision::kDrop;
    case UrlKind::kOther:
      return Decision::kKeep;
  }
  return Decision::kKeep;
}

}  // namespace orbverse::tab_archive
