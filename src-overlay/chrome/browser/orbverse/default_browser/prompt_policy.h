// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_DEFAULT_BROWSER_PROMPT_POLICY_H_
#define CHROME_BROWSER_ORBVERSE_DEFAULT_BROWSER_PROMPT_POLICY_H_

#include "base/time/time.h"

class PrefRegistrySimple;
class PrefService;

// When Orbverse offers to become the default browser.
//
// Policy (owner-approved: "offer it on first run and later as a gentle
// one-time bar, never repeated or nagging"):
//   1. First run: the Welcome page (chrome://welcome) has a "Default browser"
//      row with a "Make default" button. Nothing pops up on first run.
//   2. Later: at most ONE startup bubble ("Open links in Orbverse?", Not now /
//      Make default), and only if all of these hold:
//        * Orbverse is not the default browser at that startup;
//        * at least kMinDelay has passed since Orbverse first ran the check
//          (so it never follows the Welcome page on the same day);
//        * the user did not already act on the offer: did not press "Make
//          default" on the Welcome page, and Orbverse was never seen as the
//          default (someone who chose another browser after using Orbverse
//          as default made a real choice; we do not ask again);
//        * the bubble was never shown before.
//      Whatever the user does with the bubble (Not now, Make default, Esc,
//      closing the window), it never comes back. There is no reminder and no
//      "Don't ask again" button, because there is nothing to opt out of.
//   3. Always available, never pushed: Settings > Default browser.
// Chromium's own nudges stay off: no app-menu item, no taskbar-pin step, no
// "Chromium is no longer your default browser" OS notification (patch
// defaultbrowser/0002).
//
// All state is in local state (per install, like Chromium's own
// browser.default_browser_infobar_* prefs), not per profile.
namespace orbverse::default_browser {

// bool: the offer is used up (bubble shown, Welcome "Make default" pressed,
// or Orbverse was seen as the default browser). Never reset by Orbverse.
inline constexpr char kPromptDonePref[] =
    "orbverse.default_browser.prompt_done";
// base::Time: when Orbverse first checked whether it is the default browser
// (first Welcome page or first startup check, whichever comes first).
inline constexpr char kFirstCheckTimePref[] =
    "orbverse.default_browser.first_check_time";

// The bubble waits at least this long after the first check.
inline constexpr base::TimeDelta kMinDelay = base::Days(2);

// Registers the prefs above in local state. Called from
// RegisterDefaultBrowserPromptPrefs() (patch defaultbrowser/0002).
void RegisterLocalStatePrefs(PrefRegistrySimple* registry);

// Records the time of the first check if there is none yet.
void RecordFirstCheck(PrefService* local_state, base::Time now);

// Marks the offer as used up (see kPromptDonePref).
void MarkPromptDone(PrefService* local_state);

// Startup: call once Chromium's check says Orbverse is the default browser.
// Uses up the offer so the bubble never appears after a deliberate switch.
void OnSeenAsDefault(PrefService* local_state, base::Time now);

// Startup: call when Chromium's check says another browser is the default
// and Orbverse may be set as default. Returns true if the one-time bubble
// should show now; it then also marks the offer used up (shown counts as
// used, whatever the answer). Records the first-check time when missing (and
// returns false in that case).
bool ShouldShowStartupPromptAndConsume(PrefService* local_state,
                                       base::Time now);

}  // namespace orbverse::default_browser

#endif  // CHROME_BROWSER_ORBVERSE_DEFAULT_BROWSER_PROMPT_POLICY_H_
