// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/orbverse_adblock/core/filter_list_catalog.h"

#include <array>
#include <string_view>

namespace orbverse_adblock {

namespace {

#define UBO "https://raw.githubusercontent.com/uBlockOrigin/uAssets/master/filters/"
#define UBO_CDN "https://cdn.jsdelivr.net/gh/uBlockOrigin/uAssets@master/filters/"

// docs/ADBLOCK-PLAN.md 3.1. Licences per 8: only CC BY-SA / permissive lists
// are bundled; GPL lists (uBlock Origin, AdGuard) are downloaded at runtime.
constexpr auto kCatalog = std::to_array<CatalogEntry>({
    {"easylist", "EasyList", ListGroup::kAds,
     "https://easylist.to/easylist/easylist.txt",
     "https://easylist-downloads.adblockplus.org/easylist.txt", true, true,
     false, false, true, 10000, 12, 96, "", "GPL-3.0 or CC BY-SA 3.0",
     "https://easylist.to/"},
    {"ubo-filters", "uBlock filters", ListGroup::kAds, UBO "filters.txt",
     UBO_CDN "filters.txt", true, true, true, false, false, 1000, 12, 96, "",
     "GPL-3.0", "https://github.com/uBlockOrigin/uAssets"},
    {"ubo-filters-2024", "uBlock filters 2024", ListGroup::kAds,
     UBO "filters-2024.txt", UBO_CDN "filters-2024.txt", true, true, true,
     false, false, 100, 12, 96, "", "GPL-3.0",
     "https://github.com/uBlockOrigin/uAssets"},
    {"ubo-filters-2025", "uBlock filters 2025", ListGroup::kAds,
     UBO "filters-2025.txt", UBO_CDN "filters-2025.txt", true, true, true,
     false, false, 100, 12, 96, "", "GPL-3.0",
     "https://github.com/uBlockOrigin/uAssets"},
    // uBO's filters.txt pulls these in with `!#include` (filters-general,
    // filters-2020 ... filters-2027, ubo-link-shorteners; filters-mobile only
    // under `!#if env_mobile`). adblock-rust ignores `!#include`, so each is
    // its own list; without them most of "uBlock filters" (including many
    // YouTube and anti-adblock rules) was missing. filters-2027.txt is still
    // a header only (it fills from 1 Jan 2027), hence no rule floor.
    {"ubo-filters-general", "uBlock filters - General", ListGroup::kAds,
     UBO "filters-general.txt", UBO_CDN "filters-general.txt", true, true,
     true, false, false, 100, 12, 96, "", "GPL-3.0",
     "https://github.com/uBlockOrigin/uAssets"},
    {"ubo-filters-2020", "uBlock filters 2020", ListGroup::kAds,
     UBO "filters-2020.txt", UBO_CDN "filters-2020.txt", true, true,
     true, false, false, 100, 12, 96, "", "GPL-3.0",
     "https://github.com/uBlockOrigin/uAssets"},
    {"ubo-filters-2021", "uBlock filters 2021", ListGroup::kAds,
     UBO "filters-2021.txt", UBO_CDN "filters-2021.txt", true, true,
     true, false, false, 100, 12, 96, "", "GPL-3.0",
     "https://github.com/uBlockOrigin/uAssets"},
    {"ubo-filters-2022", "uBlock filters 2022", ListGroup::kAds,
     UBO "filters-2022.txt", UBO_CDN "filters-2022.txt", true, true,
     true, false, false, 100, 12, 96, "", "GPL-3.0",
     "https://github.com/uBlockOrigin/uAssets"},
    {"ubo-filters-2023", "uBlock filters 2023", ListGroup::kAds,
     UBO "filters-2023.txt", UBO_CDN "filters-2023.txt", true, true,
     true, false, false, 100, 12, 96, "", "GPL-3.0",
     "https://github.com/uBlockOrigin/uAssets"},
    {"ubo-filters-2026", "uBlock filters 2026", ListGroup::kAds,
     UBO "filters-2026.txt", UBO_CDN "filters-2026.txt", true, true,
     true, false, false, 100, 12, 96, "", "GPL-3.0",
     "https://github.com/uBlockOrigin/uAssets"},
    {"ubo-filters-2027", "uBlock filters 2027", ListGroup::kAds,
     UBO "filters-2027.txt", UBO_CDN "filters-2027.txt", true, true,
     true, false, false, 0, 12, 96, "", "GPL-3.0",
     "https://github.com/uBlockOrigin/uAssets"},
    {"ubo-link-shorteners", "uBlock filters - Link shorteners",
     ListGroup::kAds, UBO "ubo-link-shorteners.txt",
     UBO_CDN "ubo-link-shorteners.txt", true, true, true, false, false, 100,
     12, 96, "", "GPL-3.0", "https://github.com/uBlockOrigin/uAssets"},
    {"ubo-quick-fixes", "uBlock filters - Quick fixes", ListGroup::kAds,
     UBO "quick-fixes.txt", UBO_CDN "quick-fixes.txt", true, true, true, false,
     false, 10, 4, 6, "", "GPL-3.0", "https://github.com/uBlockOrigin/uAssets"},
    {"ubo-unbreak", "uBlock filters - Unbreak", ListGroup::kAds,
     UBO "unbreak.txt", UBO_CDN "unbreak.txt", true, true, true, false, false,
     100, 4, 6, "", "GPL-3.0", "https://github.com/uBlockOrigin/uAssets"},
    {"easyprivacy", "EasyPrivacy", ListGroup::kTrackers,
     "https://easylist.to/easylist/easyprivacy.txt",
     "https://easylist-downloads.adblockplus.org/easyprivacy.txt", true, true,
     false, false, true, 10000, 12, 96, "", "GPL-3.0 or CC BY-SA 3.0",
     "https://easylist.to/"},
    {"ubo-privacy", "uBlock filters - Privacy", ListGroup::kTrackers,
     UBO "privacy.txt", UBO_CDN "privacy.txt", true, true, true, false, false,
     100, 12, 96, "", "GPL-3.0", "https://github.com/uBlockOrigin/uAssets"},
    {"ubo-badware", "uBlock filters - Badware risks", ListGroup::kHarmful,
     UBO "badware.txt", UBO_CDN "badware.txt", true, true, true, true, false,
     100, 4, 24, "", "GPL-3.0", "https://github.com/uBlockOrigin/uAssets"},
    {"ubo-resource-abuse", "uBlock filters - Resource abuse",
     ListGroup::kHarmful, UBO "resource-abuse.txt",
     UBO_CDN "resource-abuse.txt", true, true, true, true, false, 10, 12, 96,
     "", "GPL-3.0", "https://github.com/uBlockOrigin/uAssets"},
    {"urlhaus", "Online Malicious URL Blocklist", ListGroup::kHarmful,
     "https://malware-filter.gitlab.io/malware-filter/"
     "urlhaus-filter-agh-online.txt",
     "https://curbengh.github.io/malware-filter/urlhaus-filter-agh-online.txt",
     true, true, false, true, false, 10, 4, 24, "",
     // docs/SECURITY-SPEED-PLAN.md 23 (L2a/L2f), checked 2026-12-28 in the
     // list's README (gitlab.com/malware-filter/urlhaus-filter, "License"):
     // list CC0 + MIT, URLhaus data CC0. abuse.ch's own terms page was not
     // reachable from the build machine: re-check before each release.
     "CC0 (URLhaus data) + MIT",
     "https://gitlab.com/malware-filter/urlhaus-filter"},
    {"easylist-cookie", "EasyList Cookie", ListGroup::kCookieNotices,
     "https://secure.fanboy.co.nz/fanboy-cookiemonster_ubo.txt",
     "https://easylist-downloads.adblockplus.org/fanboy-cookiemonster.txt",
     // Bundled under CC BY-SA 3.0 (list header: "Licence:
     // https://easylist.to/pages/licence.html", the same dual licence as
     // EasyList); built-in copy assembled from github.com/easylist/easylist.
     true, true, false, false, true, 1000, 12, 96, "",
     "GPL-3.0 or CC BY-SA 3.0", "https://easylist.to/"},
    {"ubo-cookies", "uBlock filters - Cookie notices",
     ListGroup::kCookieNotices, UBO "annoyances-cookies.txt",
     UBO_CDN "annoyances-cookies.txt", true, true,
     true, false, false, 100, 12, 96, "", "GPL-3.0",
     "https://github.com/uBlockOrigin/uAssets"},
    {"fanboy-annoyance", "Fanboy's Annoyance", ListGroup::kAnnoyances,
     "https://secure.fanboy.co.nz/fanboy-annoyance_ubo.txt",
     "https://easylist-downloads.adblockplus.org/fanboy-annoyance.txt", false,
     true, false, false, false, 1000, 12, 96, "", "GPL-3.0 or CC BY-SA 3.0",
     "https://easylist.to/"},
    {"ubo-annoyances", "uBlock filters - Annoyances", ListGroup::kAnnoyances,
     UBO "annoyances-others.txt", UBO_CDN "annoyances-others.txt", false,
     true, true, false, false, 10, 12, 96, "", "GPL-3.0",
     "https://github.com/uBlockOrigin/uAssets"},
    {"adguard-url-tracking", "AdGuard URL Tracking Protection",
     ListGroup::kUrlTracking,
     "https://raw.githubusercontent.com/AdguardTeam/FiltersRegistry/master/"
     "filters/filter_17_TrackParam/filter.txt",
     "", false, true, false, false, false, 100, 12, 96, "", "GPL-3.0",
     "https://github.com/AdguardTeam/AdguardFilters"},
    {"easylist-germany", "EasyList Germany", ListGroup::kRegional,
     "https://easylist.to/easylistgermany/easylistgermany.txt",
     "https://easylist-downloads.adblockplus.org/easylistgermany.txt", false,
     false, false, false, false, 1000, 12, 96, "de", "GPL-3.0 or CC BY-SA 3.0",
     "https://easylist.to/"},
    {"liste-fr", "Liste FR", ListGroup::kRegional,
     "https://easylist-downloads.adblockplus.org/liste_fr.txt", "", false,
     false, false, false, false, 1000, 12, 96, "fr", "GPL-3.0 or CC BY-SA 3.0",
     "https://forums.lanik.us/viewforum.php?f=91"},
    {"easylist-italy", "EasyList Italy", ListGroup::kRegional,
     "https://easylist-downloads.adblockplus.org/easylistitaly.txt", "", false,
     false, false, false, false, 500, 12, 96, "it", "GPL-3.0 or CC BY-SA 3.0",
     "https://easylist.to/"},
    {"easylist-dutch", "EasyList Dutch", ListGroup::kRegional,
     "https://easylist-downloads.adblockplus.org/easylistdutch.txt", "", false,
     false, false, false, false, 100, 12, 96, "nl", "GPL-3.0 or CC BY-SA 3.0",
     "https://easylist.to/"},
    {"easylist-spanish", "EasyList Spanish", ListGroup::kRegional,
     "https://easylist-downloads.adblockplus.org/easylistspanish.txt", "",
     false, false, false, false, false, 100, 12, 96, "es",
     "GPL-3.0 or CC BY-SA 3.0", "https://easylist.to/"},
    // Bundled; the download address is set once the companion repo exists
    // (docs/ADBLOCK-PLAN.md 3.4). An empty URL means "bundled copy only".
    {"orbverse-unbreak", "Orbverse fixes", ListGroup::kOrbverse, "", "", true, true, true, false, true, 0, 6, 24, "", "Orbverse",
     "https://github.com/Nishanth-GitH/orbverse-adblock-resources"},
    // Appended last so existing lists keep their engine index (cached DATs).
    // Phishing (security list, OFF by default). The list itself is
    // CC BY-SA 4.0, but its sources are OpenPhish and PhishTank, whose terms
    // ("available free of charge") could not be read from the build machine.
    // TODO(orbverse): read openphish.com/terms.html and
    // phishtank.org/faq.php#isitoktousetheapifor; if commercial use is
    // allowed, set on_in_standard/on_in_aggressive to true.
    {"phishing-filter", "Phishing URL Blocklist", ListGroup::kHarmful,
     "https://malware-filter.gitlab.io/malware-filter/phishing-filter-agh.txt",
     "https://curbengh.github.io/malware-filter/phishing-filter-agh.txt",
     false, false, false, true, false, 10, 4, 24, "",
     "CC BY-SA 4.0 (sources' terms unverified)",
     "https://gitlab.com/malware-filter/phishing-filter"},
});

#undef UBO
#undef UBO_CDN

}  // namespace

base::span<const CatalogEntry> GetCatalog() {
  return kCatalog;
}

const CatalogEntry* FindCatalogEntry(std::string_view id) {
  for (const CatalogEntry& entry : kCatalog) {
    if (id == entry.id) {
      return &entry;
    }
  }
  return nullptr;
}

bool IsOnByDefault(const CatalogEntry& entry, Mode mode,
                   std::string_view ui_language) {
  if (entry.group == ListGroup::kRegional) {
    // docs/ADBLOCK-PLAN.md 3.1: the list for the UI language is on (open
    // question 4 in 11; return false here to keep all regional lists off).
    const std::string_view language(entry.language);
    return !language.empty() && ui_language.substr(0, 2) == language;
  }
  return mode == Mode::kAggressive ? entry.on_in_aggressive
                                   : entry.on_in_standard;
}

Category CategoryForGroup(ListGroup group) {
  switch (group) {
    case ListGroup::kTrackers:
    case ListGroup::kUrlTracking:
      return Category::kTracker;
    case ListGroup::kCookieNotices:
      return Category::kCookieNotice;
    case ListGroup::kHarmful:
      return Category::kHarmful;
    case ListGroup::kAds:
    case ListGroup::kAnnoyances:
    case ListGroup::kRegional:
    case ListGroup::kOrbverse:
      return Category::kAd;
  }
  return Category::kAd;
}

}  // namespace orbverse_adblock
