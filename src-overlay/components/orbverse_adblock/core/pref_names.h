// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COMPONENTS_ORBVERSE_ADBLOCK_CORE_PREF_NAMES_H_
#define COMPONENTS_ORBVERSE_ADBLOCK_CORE_PREF_NAMES_H_

// Preferences of the built-in ad blocker (docs/ADBLOCK-PLAN.md 4.5). All of
// them start with "orbverse.adblock.". Defaults live in
// chrome/browser/orbverse/adblock/adblock_prefs.cc.
namespace orbverse_adblock::prefs {

// Local state (shared by all profiles).

// bool, default true: the ad blocker is on.
inline constexpr char kEnabled[] = "orbverse.adblock.enabled";
// int (Mode), default kStandard.
inline constexpr char kMode[] = "orbverse.adblock.mode";
// dict list-id -> bool: user overrides of the catalog defaults.
inline constexpr char kListsEnabled[] = "orbverse.adblock.lists.enabled";
// bool, default true: download list updates automatically.
inline constexpr char kListsAutoUpdate[] = "orbverse.adblock.lists.auto_update";
// dict list-id -> {fetched: time, etag, last_modified, expires_hours,
//                  failures, next_try: time, rules, sha256, error}.
inline constexpr char kListsState[] = "orbverse.adblock.lists.state";
// string: the user's own rules, one per line (ABP / uBO syntax).
inline constexpr char kCustomRules[] = "orbverse.adblock.custom_rules";
// list of strings: HTTPS URLs of lists the user added.
inline constexpr char kCustomLists[] = "orbverse.adblock.custom_lists";
// bool, default true: the blocker also runs in private windows.
inline constexpr char kEnabledInPrivate[] = "orbverse.adblock.enabled_in_private";
// int: number of requests that were let through because the engine was not
// ready yet (cold start); shown on the internals page.
inline constexpr char kColdStartPassThrough[] =
    "orbverse.adblock.cold_start_pass_through";

// Profile prefs.

// dict site (eTLD+1) -> {off: bool, mode: int, scripts: bool}.
inline constexpr char kSites[] = "orbverse.adblock.sites";
// dict: "Blocked so far" statistics (daily buckets, top hosts, since).
inline constexpr char kStats[] = "orbverse.adblock.stats";
// bool: the "another blocker is installed" notice was dismissed.
inline constexpr char kExtNoticeShown[] = "orbverse.adblock.ext_notice_shown";

}  // namespace orbverse_adblock::prefs

#endif  // COMPONENTS_ORBVERSE_ADBLOCK_CORE_PREF_NAMES_H_
