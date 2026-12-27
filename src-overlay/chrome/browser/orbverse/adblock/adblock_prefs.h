// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_PREFS_H_
#define CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_PREFS_H_

class PrefRegistrySimple;

namespace user_prefs {
class PrefRegistrySyncable;
}

// Registration of the ad blocker's prefs (orbverse.adblock.*, listed in
// components/orbverse_adblock/core/pref_names.h). Called from
// chrome/browser/prefs/browser_prefs.cc (patch adblock/0004). Kept in its
// own small target so //chrome/browser/prefs can depend on it without a
// dependency cycle.
namespace orbverse_adblock {

void RegisterLocalStatePrefs(PrefRegistrySimple* registry);
void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry);

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_PREFS_H_
