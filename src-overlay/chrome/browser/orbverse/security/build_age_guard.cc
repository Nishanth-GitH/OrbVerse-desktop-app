// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/security/build_age_guard.h"

#include <memory>
#include <string>

#include "base/build_time.h"
#include "base/functional/bind.h"
#include "base/location.h"
#include "base/time/time.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/orbverse/security/orbverse_security_prefs.h"
#include "chrome/browser/ui/browser_element_identifiers.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface_iterator.h"
#include "chrome/browser/ui/dialogs/browser_dialogs.h"
#include "chrome/browser/ui/interaction/browser_elements.h"
#include "chrome/grit/generated_resources.h"
#include "components/prefs/pref_service.h"
#include "content/public/browser/browser_task_traits.h"
#include "content/public/browser/browser_thread.h"
#include "content/public/browser/page_navigator.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/models/dialog_model.h"
#include "ui/base/mojom/window_open_disposition.mojom.h"
#include "ui/base/page_transition_types.h"
#include "url/gurl.h"

namespace orbverse::security {

namespace {

constexpr base::TimeDelta kFirstCheckDelay = base::Minutes(1);
constexpr base::TimeDelta kCheckPeriod = base::Days(1);
// No normal window was open: try again soon.
constexpr base::TimeDelta kNoWindowRetryDelay = base::Minutes(10);
constexpr base::TimeDelta kMinTimeBetweenWarnings = base::Days(1);

bool g_bubble_showing = false;

void ScheduleCheck(base::TimeDelta delay);

BrowserWindowInterface* GetLastActiveNormalWindow() {
  BrowserWindowInterface* browser =
      GetLastActiveBrowserWindowInterfaceWithAnyProfile();
  if (!browser || browser->GetType() != BrowserWindowInterface::TYPE_NORMAL) {
    return nullptr;
  }
  return browser;
}

void OnGetUpdate() {
  BrowserWindowInterface* browser = GetLastActiveNormalWindow();
  if (!browser) {
    return;
  }
  browser->OpenURL(content::OpenURLParams::CreateBrowserInitiated(
                       GURL(kBuildAgeUpdateUrl),
                       ui::mojom::WindowOpenDisposition::kNewForegroundTab,
                       ui::PAGE_TRANSITION_LINK),
                   /*navigation_handle_callback=*/{});
}

void OnBubbleClosing() {
  g_bubble_showing = false;
}

void ShowBuildAgeBubble(BrowserWindowInterface* browser, bool stale) {
  g_bubble_showing = true;
  auto dialog_model =
      ui::DialogModel::Builder()
          .SetTitle(l10n_util::GetStringUTF16(IDS_ORBVERSE_BUILD_AGE_TITLE))
          .AddOkButton(base::BindOnce(&OnGetUpdate),
                       ui::DialogModel::Button::Params().SetLabel(
                           l10n_util::GetStringUTF16(
                               IDS_ORBVERSE_BUILD_AGE_BUTTON)))
          .AddParagraph(ui::DialogModelLabel(stale
                                                 ? IDS_ORBVERSE_BUILD_AGE_STALE_TEXT
                                                 : IDS_ORBVERSE_BUILD_AGE_TEXT)
                            .set_is_secondary())
          .SetDialogDestroyingCallback(base::BindOnce(&OnBubbleClosing))
          .Build();
  chrome::ShowBubble(BrowserElements::From(browser)->GetContext(),
                     kToolbarAppMenuButtonElementId, std::move(dialog_model));
}

void CheckBuildAge() {
  DCHECK_CURRENTLY_ON(content::BrowserThread::UI);
  const base::Time now = base::Time::Now();
  const base::Time build_time = base::GetBuildTime();
  // A clock set before the build date: nothing sensible to say.
  if (build_time.is_null() || now < build_time) {
    ScheduleCheck(kCheckPeriod);
    return;
  }
  const base::TimeDelta age = now - build_time;
  if (age < kBuildAgeWarnAfter) {
    ScheduleCheck(kCheckPeriod);
    return;
  }

  PrefService* local_state = g_browser_process->local_state();
  if (!local_state) {
    ScheduleCheck(kCheckPeriod);
    return;
  }
  const base::Time last_shown =
      local_state->GetTime(prefs::kBuildAgeWarningLastShown);
  if (!last_shown.is_null() && last_shown <= now &&
      now - last_shown < kMinTimeBetweenWarnings) {
    ScheduleCheck(kCheckPeriod);
    return;
  }
  if (g_bubble_showing) {
    ScheduleCheck(kCheckPeriod);
    return;
  }

  BrowserWindowInterface* browser = GetLastActiveNormalWindow();
  if (!browser) {
    ScheduleCheck(kNoWindowRetryDelay);
    return;
  }
  local_state->SetTime(prefs::kBuildAgeWarningLastShown, now);
  ShowBuildAgeBubble(browser, /*stale=*/age >= kBuildAgeStaleAfter);
  ScheduleCheck(kCheckPeriod);
}

void ScheduleCheck(base::TimeDelta delay) {
  content::GetUIThreadTaskRunner({base::TaskPriority::BEST_EFFORT})
      ->PostDelayedTask(FROM_HERE, base::BindOnce(&CheckBuildAge), delay);
}

}  // namespace

void StartBuildAgeGuard() {
  static bool started = false;
  if (started) {
    return;
  }
  started = true;
  ScheduleCheck(kFirstCheckDelay);
}

}  // namespace orbverse::security
