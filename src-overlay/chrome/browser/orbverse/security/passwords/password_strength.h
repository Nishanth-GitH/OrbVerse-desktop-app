// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SECURITY_PASSWORDS_PASSWORD_STRENGTH_H_
#define CHROME_BROWSER_ORBVERSE_SECURITY_PASSWORDS_PASSWORD_STRENGTH_H_

namespace password_manager {
class PasswordString;
}

namespace orbverse::passwords {

// Password strength with Chromium's zxcvbn-cpp (docs/SECURITY-SPEED-PLAN.md
// SEC-P4). Chrome feeds zxcvbn its word lists through Google's component
// updater, which this build never contacts; without them zxcvbn only sees
// patterns ("qwerty", "1234", dates) and rates "password1" or "jennifer" as
// strong. Orbverse bundles a subset of the lists (MIT, see
// resources/README.orbverse) in browser_resources.pak.

// Loads the bundled dictionaries into zxcvbn once per process, on a
// BEST_EFFORT background task (about 45k words, a few ms, ~0.5 MB). Cheap
// no-op after the first call. Called when Safety Hub's password service
// starts and when the "Save password?" bubble opens. UI thread.
void PreloadZxcvbnDictionaries();

// Whether `password` should get the "easy to guess" warning in the
// "Save password?" bubble: Chromium's password_manager::IsWeak() (zxcvbn
// score <= 2, the same rule as Password Checkup's weak passwords). Empty
// passwords (federated credentials) are never weak. Runs zxcvbn on at most 40
// characters (Chromium's cap), well under a millisecond.
bool ShouldWarnWeakPassword(const password_manager::PasswordString& password);

}  // namespace orbverse::passwords

#endif  // CHROME_BROWSER_ORBVERSE_SECURITY_PASSWORDS_PASSWORD_STRENGTH_H_
