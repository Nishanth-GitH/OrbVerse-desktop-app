// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COMPONENTS_ORBVERSE_ADBLOCK_CORE_FILTER_LIST_CATALOG_H_
#define COMPONENTS_ORBVERSE_ADBLOCK_CORE_FILTER_LIST_CATALOG_H_

#include <string_view>

#include "base/containers/span.h"
#include "components/orbverse_adblock/core/adblock_types.h"

namespace orbverse_adblock {

// Groups shown in Settings (docs/ADBLOCK-PLAN.md 3.1, 4.5).
enum class ListGroup : int {
  kAds = 0,
  kTrackers,
  kHarmful,
  kCookieNotices,
  kAnnoyances,
  kUrlTracking,
  kRegional,
  kOrbverse,
};

// One list in the built-in catalog. The catalog order is the engine order,
// and the category of a match is the category of its list.
struct CatalogEntry {
  // Stable id, used in prefs and on disk ("easylist").
  const char* id;
  const char* title;
  ListGroup group;
  // HTTPS download address, and an optional mirror ("" if none).
  const char* url;
  const char* mirror_url;
  bool on_in_standard;
  bool on_in_aggressive;
  // May use trusted scriptlets (uBO's own lists, the Orbverse list).
  bool trusted;
  // Security list: still applies when ads are allowed on a site
  // (docs/SECURITY-SPEED-PLAN.md 12.3), and is refreshed more often.
  bool security;
  // A copy ships in the package (only CC BY-SA / permissive lists, 8).
  bool bundled;
  // Sanity floor for downloads; smaller downloads are rejected.
  int min_rule_lines;
  // Fastest and slowest refresh (hours); the list's `! Expires:` header is
  // clamped to this range.
  int min_refresh_hours;
  int max_refresh_hours;
  // Two-letter UI language for regional lists, else "".
  const char* language;
  const char* license;
  const char* homepage;
};

// The built-in catalog, in engine order.
base::span<const CatalogEntry> GetCatalog();

// Catalog entry by id, or nullptr.
const CatalogEntry* FindCatalogEntry(std::string_view id);

// Whether a list is on by default in the given mode, for a UI language
// ("en", "de", ...; regional lists switch on for their language).
bool IsOnByDefault(const CatalogEntry& entry, Mode mode,
                   std::string_view ui_language);

// Panel category of a list group.
Category CategoryForGroup(ListGroup group);

}  // namespace orbverse_adblock

#endif  // COMPONENTS_ORBVERSE_ADBLOCK_CORE_FILTER_LIST_CATALOG_H_
