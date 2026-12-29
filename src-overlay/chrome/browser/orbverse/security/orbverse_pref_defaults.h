// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SECURITY_ORBVERSE_PREF_DEFAULTS_H_
#define CHROME_BROWSER_ORBVERSE_SECURITY_ORBVERSE_PREF_DEFAULTS_H_

class PrefRegistrySimple;

namespace user_prefs {
class PrefRegistrySyncable;
}

namespace orbverse::security {

// Registers Orbverse's own security/privacy profile prefs
// (orbverse_security_prefs.h). Called from RegisterProfilePrefs() in
// chrome/browser/prefs/browser_prefs.cc.
void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry);

// Registers Orbverse's own local-state prefs. Called from RegisterLocalState().
void RegisterLocalStatePrefs(PrefRegistrySimple* registry);

// Changes the DEFAULT value of Chromium/ungoogled profile prefs to Orbverse's
// safe defaults. Must run after every pref is registered (it is called last in
// RegisterProfilePrefs()). Only defaults change: a value the user chose, and
// enterprise policy, still win. One table, easy to change: see the .cc file.
void OverrideProfilePrefDefaults(user_prefs::PrefRegistrySyncable* registry);

}  // namespace orbverse::security

#endif  // CHROME_BROWSER_ORBVERSE_SECURITY_ORBVERSE_PREF_DEFAULTS_H_
